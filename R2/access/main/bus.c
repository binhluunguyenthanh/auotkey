#include "akl_board.h"
#include "board_pins.h"
#include "protocol.h"
#include "driver/twai.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include <stdio.h>
#include <string.h>

static bool running,ready_sent;
static uint32_t boot,body_boot;
static uint16_t seq,alive,last_alive;
static uint64_t last_body,last_tx,deadline;
static unsigned streak;
static char pending[32];
typedef struct {char token[32];unsigned code,state;uint64_t at;} reply_t;
static QueueHandle_t mailbox;
static SemaphoreHandle_t lock;
static void service(void *arg);
static bool generation(void) {
    nvs_handle_t h;if(nvs_open_from_partition("akl_r2","can",NVS_READWRITE,&h)!=ESP_OK)return false;
    uint32_t old=0;esp_err_t e=nvs_get_u32(h,"boot",&old);
    bool ok=(e==ESP_OK||e==ESP_ERR_NVS_NOT_FOUND) && old!=UINT32_MAX &&
        nvs_set_u32(h,"boot",old+1)==ESP_OK && nvs_commit(h)==ESP_OK;
    nvs_close(h);if(ok){boot=old+1;seq=0;}return ok;
}
static bool transmit(const ak_can_frame_t *frame) {
    twai_message_t m={.identifier=frame->id,.data_length_code=8,.ss=1};memcpy(m.data,frame->bytes,8);
    return twai_transmit(&m,0)==ESP_OK;
}
bool bus_start(void) {
    int tx=CONFIG_AKL2_CAN_TX,rx=CONFIG_AKL2_CAN_RX;
    if(tx<0 || rx<0 || board_pins_conflict(tx,rx,0) || !generation())return false;
    twai_general_config_t g=TWAI_GENERAL_CONFIG_DEFAULT(tx,rx,TWAI_MODE_NORMAL);
    g.tx_queue_len=0;g.alerts_enabled=TWAI_ALERT_TX_SUCCESS|TWAI_ALERT_BUS_OFF|TWAI_ALERT_TX_FAILED;
    twai_timing_config_t t=TWAI_TIMING_CONFIG_500KBITS();twai_filter_config_t f=TWAI_FILTER_CONFIG_ACCEPT_ALL();
    lock=xSemaphoreCreateMutex();mailbox=xQueueCreate(2,sizeof(reply_t));
    running=lock && mailbox && twai_driver_install(&g,&t,&f)==ESP_OK && twai_start()==ESP_OK;
    if(running && xTaskCreate(service,"can-r2",4096,NULL,5,NULL)!=pdPASS)running=false;
    return running;
}
static bool submit_locked(const char *token,unsigned action,unsigned role) {
    if(!running || !ready_sent || streak<3 || akl_ms()-last_body>=600 || pending[0] || strlen(token)>=sizeof(pending))return false;
    if(seq==UINT16_MAX){ready_sent=false;streak=0;running=generation();return false;}
    ak_can_dispatch_t d={.access_boot_id=boot,.transaction_id=++seq,.key_id=role,.opcode=action};
    ak_can_frame_t f;
    if(!protocol_can_command(&d,&f) || !transmit(&f))return false;
    snprintf(pending,sizeof(pending),"%s",token);deadline=akl_ms()+300;
    printf("CAN queued request=%s tx=%u boot=%lu\n",token,seq,(unsigned long)boot);
    return true;
}
bool bus_submit(const char *token,unsigned action,unsigned role) {
    if(!lock || !xSemaphoreTake(lock,pdMS_TO_TICKS(20)))return false;
    bool ok=submit_locked(token,action,role);xSemaphoreGive(lock);return ok;
}
static void poll_driver(void) {
    if(!running)return;
    uint64_t now=akl_ms();uint32_t alerts=0;
    twai_read_alerts(&alerts,0);
    if(alerts&(TWAI_ALERT_BUS_OFF|TWAI_ALERT_TX_FAILED)){streak=0;ready_sent=false;}
    if(alerts&TWAI_ALERT_BUS_OFF){running=false;return;}
    if(now-last_body>=600){streak=0;ready_sent=false;}
    if(pending[0] && now>=deadline)pending[0]=0;
    if(!pending[0] && now-last_tx>=200) {
        ak_can_frame_t f;last_tx=now;
        if(protocol_can_access_heartbeat(streak>=3,++alive,boot,&f) && transmit(&f)) {
            // No queued frames. Wait for this heartbeat's physical TX completion.
            uint32_t ack=0;ready_sent=twai_read_alerts(&ack,pdMS_TO_TICKS(10))==ESP_OK &&
                (ack&TWAI_ALERT_TX_SUCCESS) && streak>=3;
        }
    }
    twai_message_t m;
    for(int i=0;i<16 && twai_receive(&m,0)==ESP_OK;i++) {
        ak_can_frame_t f={.id=m.identifier,.dlc=m.data_length_code,.extended=m.extd,.rtr=m.rtr};
        memcpy(f.bytes,m.data,8);ak_can_event_t e;
        if(!protocol_can_decode(&f,now,&e))continue;
        if(e.kind==AK_CAN_HEARTBEAT) {
            if(body_boot!=e.body_boot_id){streak=0;ready_sent=false;pending[0]=0;}
            if(body_boot==e.body_boot_id && streak && e.alive==last_alive)continue;
            streak=(streak && (uint16_t)(e.alive-last_alive)==1)?(streak<3?streak+1:3):1;
            body_boot=e.body_boot_id;last_alive=e.alive;last_body=now;
        } else if(pending[0] && e.transaction_id==seq && e.access_boot_id==boot && now<deadline) {
            reply_t reply={.code=e.result<=1?e.result:(e.result==2?13u:12u),.state=e.state,.at=now};
            memcpy(reply.token,pending,sizeof(reply.token));(void)xQueueSend(mailbox,&reply,0);pending[0]=0;
        }
    }
}
static void service(void *arg){
    (void)arg;
    for(;;){
        if(xSemaphoreTake(lock,portMAX_DELAY)){poll_driver();xSemaphoreGive(lock);}
        vTaskDelay(1);
    }
}
void bus_poll(void){
    reply_t reply;
    while(mailbox && xQueueReceive(mailbox,&reply,0))board_body_result(reply.token,reply.code,reply.state,reply.at);
}
