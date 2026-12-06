/* NXP UM0701-02, HSU normal information frames. All R2 APDUs fit one frame. */
#include "akl_board.h"
#include "board_pins.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

enum { PORT=UART_NUM_1, TX=15, RX=16 };
static const uint8_t ack[]={0,0,255,0,255,0};
static bool online,present;
static uint64_t next_probe;
static bool read_exact(uint8_t *p,size_t len,uint64_t until){
    while(len){
        uint64_t now=akl_ms();if(now>=until)return false;
        int n=uart_read_bytes(PORT,p,len,pdMS_TO_TICKS(until-now)+1);
        if(n<=0)return false;
        p+=n;len-=n;
    }
    return true;
}
static int command(uint8_t op,const uint8_t *data,size_t len,uint8_t *out,size_t cap,unsigned timeout){
    uint8_t f[262]={0,0,255},response[258],a[6],header[5];
    if(len>251)return -1;
    f[3]=len+2;f[4]=(uint8_t)-f[3];f[5]=0xd4;f[6]=op;if(len)memcpy(f+7,data,len);
    uint8_t sum=f[5]+f[6];for(size_t i=0;i<len;i++)sum+=data[i];f[7+len]=(uint8_t)-sum;
    if(uart_write_bytes(PORT,f,len+9)!=(int)(len+9))return -1;
    uint64_t end=akl_ms()+timeout;
    if(!read_exact(a,6,end) || memcmp(a,ack,6) || !read_exact(header,5,end) ||
       memcmp(header,ack,3) || (uint8_t)(header[3]+header[4])!=0 || header[3]<2)goto invalid;
    size_t size=header[3];
    if(!read_exact(response,size+2,end) || response[0]!=0xd5 || response[1]!=(uint8_t)(op+1) ||
       response[size+1] || size-2>cap)goto invalid;
    sum=0;for(size_t i=0;i<=size;i++)sum+=response[i];if(sum)goto invalid;
    memcpy(out,response+2,size-2);return (int)size-2;
invalid:
    uart_write_bytes(PORT,ack,sizeof(ack));uart_wait_tx_done(PORT,pdMS_TO_TICKS(15));uart_flush_input(PORT);return -1;
}
static int exchange(const uint8_t *apdu,size_t len,uint8_t *out,size_t cap){
    uint8_t request[251]={1},result[253];if(len>250)return -1;
    memcpy(request+1,apdu,len);int n=command(0x40,request,len+1,result,sizeof(result),900);
    if(n<1 || result[0]!=0 || (size_t)(n-1)>cap)return -1;
    memcpy(out,result+1,n-1);return n-1;
}
void pn532_start(void){
    if(board_pins_conflict(CONFIG_AKL2_CAN_TX,CONFIG_AKL2_CAN_RX,(1ULL<<TX)|(1ULL<<RX)))return;
    const uart_config_t cfg={.baud_rate=115200,.data_bits=UART_DATA_8_BITS,.parity=UART_PARITY_DISABLE,
        .stop_bits=UART_STOP_BITS_1,.flow_ctrl=UART_HW_FLOWCTRL_DISABLE,.source_clk=UART_SCLK_DEFAULT};
    if(uart_param_config(PORT,&cfg)!=ESP_OK || uart_set_pin(PORT,TX,RX,-1,-1)!=ESP_OK ||
       uart_driver_install(PORT,512,0,0,NULL,0)!=ESP_OK)return;
    uint8_t wake=0x55,r[16],sam[]={1,0x14,0},retries[]={5,0xff,1,0};
    uart_write_bytes(PORT,&wake,1);vTaskDelay(pdMS_TO_TICKS(20));
    online=command(0x14,sam,sizeof(sam),r,sizeof(r),150)==0 &&
           command(0x02,NULL,0,r,sizeof(r),150)==4 && r[0]==0x32 &&
           command(0x32,retries,sizeof(retries),r,sizeof(r),150)==0;
    ESP_LOGI("AKL2","PN532 HSU %s",online?"ready":"absent");
}
void pn532_poll(void){
    if(!online || akl_ms()<next_probe)return;
    uint8_t out[64],scan[]={1,0},test=6;
    if(present){
        if(command(0,&test,1,out,sizeof(out),180)!=1 || out[0]!=0){reader_removed();present=false;}
    }else{
        int n=command(0x4a,scan,sizeof(scan),out,sizeof(out),150);
        if(n>=6 && out[0]==1 && out[1]==1 && (out[4]&0x20)){present=true;reader_present(exchange);}
    }
    next_probe=akl_ms()+180;
}
