#include "akl_board.h"
#include "board_pins.h"
#include "lcd_display.h"
#include "quickjs.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "bootloader_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "mbedtls/pkcs5.h"
#include "mbedtls/ecp.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/platform_util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const char engine_start[] asm("_binary_engine_js_start");
static JSContext *js;
static nvs_handle_t kv;
static bool legacy, lcd_ok;
static QueueHandle_t inbox;
static SemaphoreHandle_t screen_lock;
static char registration_code[9], ble_digits[7];
static uint64_t window_until;
static portMUX_TYPE window_lock=portMUX_INITIALIZER_UNLOCKED;
typedef struct { uint32_t lease; uint16_t len; uint8_t data[180]; } frame_t;
uint64_t akl_ms(void){return esp_timer_get_time()/1000;}

static bool render(void) {
    lcd_view_t v={0};
    snprintf(v.lines[0],sizeof(v.lines[0]),"AUTOKEY R2");
    if (registration_code[0]) snprintf(v.lines[2],sizeof(v.lines[2]),"OWNER: %s",registration_code);
    if (ble_digits[0]) snprintf(v.lines[3],sizeof(v.lines[3]),"BLE: %s",ble_digits);
    if (!registration_code[0] && !ble_digits[0]) snprintf(v.lines[2],sizeof(v.lines[2]),"HOLD %us TO PAIR",legacy?8u:3u);
    bool ok=lcd_ok && lcd_display_render(&v);
    mbedtls_platform_zeroize(&v,sizeof(v)); return ok;
}
bool board_show_ble(uint32_t key) {
    if (key>999999 || !screen_lock || !xSemaphoreTake(screen_lock,pdMS_TO_TICKS(350))) return false;
    snprintf(ble_digits,sizeof(ble_digits),"%06lu",(unsigned long)key);
    bool ok=render(); xSemaphoreGive(screen_lock);return ok;
}
void board_clear_ble(void) {
    if(screen_lock && xSemaphoreTake(screen_lock,pdMS_TO_TICKS(350))) {
        memset(ble_digits,0,sizeof(ble_digits));render();xSemaphoreGive(screen_lock);
    }
}
bool radio_pairing_open(void) {
    portENTER_CRITICAL(&window_lock);uint64_t end=window_until;portEXIT_CRITICAL(&window_lock);
    return akl_ms()<end;
}
static int ec_random(void *opaque,unsigned char *out,size_t n){
    (void)opaque;esp_fill_random(out,n);return 0;
}
static int ec_load_point(const mbedtls_ecp_group *g,mbedtls_ecp_point *pt,JSContext *c,JSValueConst arg){
    size_t n=0;uint8_t *raw=JS_GetArrayBuffer(c,&n,arg);
    if(!raw || n!=65 || raw[0]!=4)return MBEDTLS_ERR_ECP_BAD_INPUT_DATA;
    int rc=mbedtls_ecp_point_read_binary(g,pt,raw,n);
    if(!rc)rc=mbedtls_ecp_check_pubkey(g,pt);
    return rc;
}
static JSValue ec_mul(JSContext *c,JSValueConst s_arg,JSValueConst p_arg){
    size_t n=0,written=0;uint8_t out[65];
    uint8_t *key=JS_GetArrayBuffer(c,&n,s_arg);
    if(!key || n!=32)return JS_ThrowRangeError(c,"EC scalar length");
    bool has_pt=!JS_IsNull(p_arg) && !JS_IsUndefined(p_arg);
    mbedtls_ecp_group group;mbedtls_ecp_point base,point;mbedtls_mpi scalar;
    mbedtls_ecp_group_init(&group);mbedtls_ecp_point_init(&base);mbedtls_ecp_point_init(&point);mbedtls_mpi_init(&scalar);
    int rc=mbedtls_ecp_group_load(&group,MBEDTLS_ECP_DP_SECP256R1);
    if(!rc)rc=mbedtls_mpi_read_binary(&scalar,key,n);
    if(!rc)rc=mbedtls_ecp_check_privkey(&group,&scalar);
    if(!rc && has_pt)rc=ec_load_point(&group,&base,c,p_arg);
    if(!rc)rc=mbedtls_ecp_mul(&group,&point,&scalar,has_pt?&base:&group.G,ec_random,NULL);
    if(!rc)rc=mbedtls_ecp_point_write_binary(&group,&point,MBEDTLS_ECP_PF_UNCOMPRESSED,&written,out,sizeof(out));
    mbedtls_mpi_free(&scalar);mbedtls_ecp_point_free(&point);mbedtls_ecp_point_free(&base);mbedtls_ecp_group_free(&group);
    if(rc || written!=sizeof(out)){mbedtls_platform_zeroize(out,sizeof(out));return JS_ThrowInternalError(c,"EC mul %d",rc);}
    JSValue res=JS_NewArrayBufferCopy(c,out,written);
    mbedtls_platform_zeroize(out,sizeof(out));return res;
}
static JSValue ec_mul_add(JSContext *c,JSValueConst s1_arg,JSValueConst p1_arg,JSValueConst s2_arg,JSValueConst p2_arg,JSValueConst sub_arg){
    size_t n1=0,n2=0,written=0;uint8_t out[65];
    uint8_t *k1=JS_GetArrayBuffer(c,&n1,s1_arg),*k2=JS_GetArrayBuffer(c,&n2,s2_arg);
    if(!k1 || n1!=32 || !k2 || n2!=32)return JS_ThrowRangeError(c,"EC scalar length");
    bool has_p1=!JS_IsNull(p1_arg) && !JS_IsUndefined(p1_arg);
    bool sub=JS_ToBool(c,sub_arg)>0;
    mbedtls_ecp_group group;mbedtls_ecp_point p1,p2,a,b,r;mbedtls_mpi s1,s2,one;
    mbedtls_ecp_group_init(&group);mbedtls_ecp_point_init(&p1);mbedtls_ecp_point_init(&p2);
    mbedtls_ecp_point_init(&a);mbedtls_ecp_point_init(&b);mbedtls_ecp_point_init(&r);
    mbedtls_mpi_init(&s1);mbedtls_mpi_init(&s2);mbedtls_mpi_init(&one);
    int rc=mbedtls_ecp_group_load(&group,MBEDTLS_ECP_DP_SECP256R1);
    if(!rc)rc=mbedtls_mpi_read_binary(&s1,k1,n1);
    if(!rc)rc=mbedtls_mpi_read_binary(&s2,k2,n2);
    if(!rc)rc=mbedtls_ecp_check_privkey(&group,&s1);
    if(!rc)rc=mbedtls_ecp_check_privkey(&group,&s2);
    if(!rc && sub)rc=mbedtls_mpi_sub_mpi(&s2,&group.N,&s2);
    if(!rc && has_p1)rc=ec_load_point(&group,&p1,c,p1_arg);
    if(!rc)rc=ec_load_point(&group,&p2,c,p2_arg);
    if(!rc){
        const mbedtls_ecp_point *src=has_p1?&p1:&group.G;
        rc=mbedtls_mpi_cmp_int(&s1,1)==0?mbedtls_ecp_copy(&a,src):mbedtls_ecp_mul(&group,&a,&s1,src,ec_random,NULL);
    }
    if(!rc)rc=mbedtls_ecp_mul(&group,&b,&s2,&p2,ec_random,NULL);
    if(!rc)rc=mbedtls_mpi_lset(&one,1);
    if(!rc)rc=mbedtls_ecp_muladd(&group,&r,&one,&a,&one,&b);
    bool zero=!rc && mbedtls_ecp_is_zero(&r);
    if(!rc && !zero)rc=mbedtls_ecp_point_write_binary(&group,&r,MBEDTLS_ECP_PF_UNCOMPRESSED,&written,out,sizeof(out));
    mbedtls_mpi_free(&one);mbedtls_mpi_free(&s2);mbedtls_mpi_free(&s1);
    mbedtls_ecp_point_free(&r);mbedtls_ecp_point_free(&b);mbedtls_ecp_point_free(&a);
    mbedtls_ecp_point_free(&p2);mbedtls_ecp_point_free(&p1);mbedtls_ecp_group_free(&group);
    if(zero){mbedtls_platform_zeroize(out,sizeof(out));return JS_NULL;}
    if(rc || written!=sizeof(out)){mbedtls_platform_zeroize(out,sizeof(out));return JS_ThrowInternalError(c,"EC mulAdd %d",rc);}
    JSValue res=JS_NewArrayBufferCopy(c,out,written);
    mbedtls_platform_zeroize(out,sizeof(out));return res;
}
static JSValue ec_sign(JSContext *c,JSValueConst d_arg,JSValueConst h_arg){
    size_t nd=0,nh=0;uint8_t out[64];
    uint8_t *dk=JS_GetArrayBuffer(c,&nd,d_arg),*hash=JS_GetArrayBuffer(c,&nh,h_arg);
    if(!dk || nd!=32 || !hash || nh!=32)return JS_ThrowRangeError(c,"EC sign input");
    mbedtls_ecp_group group;mbedtls_mpi d,r,s,half;
    mbedtls_ecp_group_init(&group);mbedtls_mpi_init(&d);mbedtls_mpi_init(&r);mbedtls_mpi_init(&s);mbedtls_mpi_init(&half);
    int rc=mbedtls_ecp_group_load(&group,MBEDTLS_ECP_DP_SECP256R1);
    if(!rc)rc=mbedtls_mpi_read_binary(&d,dk,nd);
    if(!rc)rc=mbedtls_ecp_check_privkey(&group,&d);
    if(!rc)rc=mbedtls_ecdsa_sign_det_ext(&group,&r,&s,&d,hash,nh,MBEDTLS_MD_SHA256,ec_random,NULL);
    if(!rc)rc=mbedtls_mpi_copy(&half,&group.N);
    if(!rc)rc=mbedtls_mpi_shift_r(&half,1);
    if(!rc && mbedtls_mpi_cmp_mpi(&s,&half)>0)rc=mbedtls_mpi_sub_mpi(&s,&group.N,&s);
    if(!rc)rc=mbedtls_mpi_write_binary(&r,out,32);
    if(!rc)rc=mbedtls_mpi_write_binary(&s,out+32,32);
    mbedtls_mpi_free(&half);mbedtls_mpi_free(&s);mbedtls_mpi_free(&r);mbedtls_mpi_free(&d);mbedtls_ecp_group_free(&group);
    if(rc){mbedtls_platform_zeroize(out,sizeof(out));return JS_ThrowInternalError(c,"EC sign %d",rc);}
    JSValue res=JS_NewArrayBufferCopy(c,out,sizeof(out));
    mbedtls_platform_zeroize(out,sizeof(out));return res;
}
static JSValue ec_verify(JSContext *c,JSValueConst q_arg,JSValueConst h_arg,JSValueConst sig_arg){
    size_t nh=0,ns=0;
    uint8_t *hash=JS_GetArrayBuffer(c,&nh,h_arg),*sig=JS_GetArrayBuffer(c,&ns,sig_arg);
    if(!hash || nh!=32 || !sig || ns!=64)return JS_FALSE;
    mbedtls_ecp_group group;mbedtls_ecp_point q;mbedtls_mpi r,s;
    mbedtls_ecp_group_init(&group);mbedtls_ecp_point_init(&q);mbedtls_mpi_init(&r);mbedtls_mpi_init(&s);
    int rc=mbedtls_ecp_group_load(&group,MBEDTLS_ECP_DP_SECP256R1);
    if(!rc)rc=ec_load_point(&group,&q,c,q_arg);
    if(!rc)rc=mbedtls_mpi_read_binary(&r,sig,32);
    if(!rc)rc=mbedtls_mpi_read_binary(&s,sig+32,32);
    if(!rc)rc=mbedtls_ecdsa_verify(&group,hash,nh,&q,&r,&s);
    mbedtls_mpi_free(&s);mbedtls_mpi_free(&r);mbedtls_ecp_point_free(&q);mbedtls_ecp_group_free(&group);
    return JS_NewBool(c,rc==0);
}
static JSValue native(JSContext *c,JSValueConst self,int ac,JSValueConst *av,int op) {
    if(op==9)return ec_mul(c,av[0],JS_NULL);
    if(op==10)return ec_mul(c,av[0],ac>1?av[1]:JS_NULL);
    if(op==11)return ac>=4?ec_mul_add(c,av[0],av[1],av[2],av[3],ac>4?av[4]:JS_FALSE):JS_ThrowRangeError(c,"EC args");
    if(op==12)return ac>=2?ec_sign(c,av[0],av[1]):JS_ThrowRangeError(c,"EC args");
    if(op==13)return ac>=3?ec_verify(c,av[0],av[1],av[2]):JS_FALSE;
    (void)self;
    if(op==8) {
        nvs_handle_t factory;
        if(nvs_flash_init_partition("akl_oem")!=ESP_OK ||
           nvs_open_from_partition("akl_oem","factory",NVS_READONLY,&factory)!=ESP_OK)return JS_NULL;
        char record[768];size_t n=sizeof(record);
        esp_err_t err=nvs_get_str(factory,"ticket",record,&n);nvs_close(factory);
        return err==ESP_OK?JS_NewString(c,record):JS_NULL;
    }
    if(op==0) return JS_NewFloat64(c,(double)akl_ms());
    if(op==1) return JS_NewBool(c,legacy);
    if(op==2) {
        uint32_t n=0;uint8_t buf[128];
        if(JS_ToUint32(c,&n,av[0])<0 || n>sizeof(buf))return JS_ThrowRangeError(c,"random length");
        esp_fill_random(buf,n);JSValue out=JS_NewArrayBufferCopy(c,buf,n);
        mbedtls_platform_zeroize(buf,sizeof(buf));return out;
    }
    if(op==3) {
        size_t n=0;esp_err_t e=nvs_get_blob(kv,"state3",NULL,&n);
        bool blob=e!=ESP_ERR_NVS_NOT_FOUND;
        if(!blob)e=nvs_get_str(kv,"state",NULL,&n);
        if(e==ESP_ERR_NVS_NOT_FOUND)return JS_NULL;
        char *s=NULL;
        if(e!=ESP_OK || n>8192 || !(s=malloc(n)))return JS_ThrowInternalError(c,"storage");
        e=blob?nvs_get_blob(kv,"state3",s,&n):nvs_get_str(kv,"state",s,&n);
        JSValue out=(e==ESP_OK && n>0 && s[n-1]==0)?JS_NewString(c,s):JS_ThrowInternalError(c,"storage");
        mbedtls_platform_zeroize(s,n);free(s);return out;
    }
    if(op==4) {
        const char *s=JS_ToCString(c,av[0]);if(!s)return JS_EXCEPTION;
        size_t n=strlen(s)+1;
        esp_err_t e=n<=8192?nvs_set_blob(kv,"state3",s,n):ESP_ERR_INVALID_SIZE;JS_FreeCString(c,s);
        if(e!=ESP_OK || nvs_commit(kv)!=ESP_OK)return JS_ThrowInternalError(c,"storage");
        return JS_UNDEFINED;
    }
    if(op==5) {
        size_t a=0,b=0;uint8_t out[80];
        uint8_t *pw=JS_GetArrayBuffer(c,&a,av[0]),*salt=JS_GetArrayBuffer(c,&b,av[1]);
        if(!pw || !salt || b!=16 || mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256,pw,a,salt,b,100000,sizeof(out),out))
            return JS_ThrowInternalError(c,"registration KDF");
        JSValue value=JS_NewArrayBufferCopy(c,out,sizeof(out));mbedtls_platform_zeroize(out,sizeof(out));return value;
    }
    if(op==7){
        uint32_t lease=0;if(JS_ToUint32(c,&lease,av[0])<0)return JS_EXCEPTION;
        return JS_NewBool(c,JS_ToBool(c,av[1])?radio_current(lease):reader_current(lease));
    }
    const char *t=JS_ToCString(c,av[0]);uint32_t action=0,role=0;
    bool ok=t && JS_ToUint32(c,&action,av[1])==0 && JS_ToUint32(c,&role,av[2])==0 && bus_submit(t,action,role);
    if(t)JS_FreeCString(c,t);
    return JS_NewBool(c,ok);
}
static int event(const char *kind,uint32_t lease,const char *value,const char *extra,char *out,size_t cap) {
    JSValue g=JS_GetGlobalObject(js),fn=JS_GetPropertyStr(js,g,"aklEvent");
    char name[16];snprintf(name,sizeof(name),"%lu",(unsigned long)lease);
    JSValue a[]={JS_NewString(js,kind),JS_NewString(js,name),JS_NewString(js,value),JS_NewString(js,extra)};
    JSValue ret=JS_Call(js,fn,g,4,a);int n=-1;
    if(!JS_IsException(ret)) {
        size_t len=0;const char *s=JS_ToCStringLen(js,&len,ret);
        if(s && len<cap) {memcpy(out,s,len+1);n=(int)len;}
        if(s)JS_FreeCString(js,s);
    } else {
        JSValue e=JS_GetException(js);const char *why=JS_ToCString(js,e);
        ESP_LOGW("AKL2","event %s: %s",kind,why?why:"exception");
        if(why)JS_FreeCString(js,why);
        JS_FreeValue(js,e);
    }
    for(int i=0;i<4;i++)JS_FreeValue(js,a[i]);
    JS_FreeValue(js,ret);JS_FreeValue(js,fn);JS_FreeValue(js,g);return n;
}
int board_exchange(const char *channel,uint32_t lease,const uint8_t *in,size_t n,uint8_t *out,size_t cap) {
    char hex[513],reply[513];
    if(!in || !n || n>255)return -1;
    for(size_t i=0;i<n;i++)snprintf(hex+2*i,3,"%02x",in[i]);
    int len=event(channel,lease,hex,"",reply,sizeof(reply));
    if(len<4 || (len%2) || (size_t)len/2>cap)return -1;
    for(int i=0;i<len/2;i++) {char s[3]={reply[2*i],reply[2*i+1],0};out[i]=strtoul(s,NULL,16);}
    return len/2;
}
void board_disconnect(uint32_t lease) {char out[2];event("close",lease,"","",out,sizeof(out));}
void board_body_result(const char *token,unsigned code,unsigned state,uint64_t received) {
    char result[48],out[2];snprintf(result,sizeof(result),"%u,%u,%llu",code,state,(unsigned long long)received);event("body",0,token,result,out,sizeof(out));
}
bool board_queue(uint32_t lease,const uint8_t *data,size_t size) {
    if(!inbox || size>180 || size<2)return false;
    frame_t f={.lease=lease,.len=size};memcpy(f.data,data,size);
    return xQueueSend(inbox,&f,0)==pdTRUE;
}
static int allow_idle(JSRuntime *rt,void *opaque){
    (void)rt;uint64_t *last=opaque,now=akl_ms();
    if(now-*last>=50){vTaskDelay(1);*last=akl_ms();}
    return 0;
}
static void worker(void *arg) {
    (void)arg;
    JSRuntime *rt=JS_NewRuntime();
    if(!rt || !(js=JS_NewContext(rt)))goto failed;
    JS_SetMaxStackSize(rt,48*1024);
    uint64_t last_yield=akl_ms();
    JS_SetInterruptHandler(rt,allow_idle,&last_yield);
    JSValue g=JS_GetGlobalObject(js),h=JS_NewObject(js);
    const char *names[]={"now","legacy","random","load","save","derive","submit","active","factory","publicKey","ecMul","ecMulAdd","ecSign","ecVerify"};
    const unsigned nargs[]={0,0,1,0,1,2,3,2,0,1,2,5,2,3};
    for(size_t i=0;i<sizeof(names)/sizeof(names[0]);i++) JS_SetPropertyStr(js,h,names[i],JS_NewCFunctionMagic(js,native,names[i],nargs[i],JS_CFUNC_generic_magic,i));
    JS_SetPropertyStr(js,g,"AKL",h);JS_FreeValue(js,g);
    JSValue result=JS_Eval(js,engine_start,strlen(engine_start),"access",JS_EVAL_TYPE_GLOBAL);
    if(JS_IsException(result)){
        JSValue e=JS_GetException(js);const char *why=JS_ToCString(js,e);
        ESP_LOGE("AKL2","Engine init: %s",why?why:"exception");
        if(why)JS_FreeCString(js,why);
        JS_FreeValue(js,e);goto failed;
    }
    JS_FreeValue(js,result);
    char public_id[96];
    if(event("identity",0,"","",public_id,sizeof(public_id))>0)ESP_LOGI("AKL2","ECU public key %s",public_id);
    pn532_start();
    uint64_t down=0;bool handled=false;uint32_t last=0;char out[16];
    while(true) {
        uint64_t now=akl_ms();frame_t f;
        bus_poll();
        if(last && !radio_current(last)){board_disconnect(last);last=0;}
        if(xQueueReceive(inbox,&f,pdMS_TO_TICKS(10)) && radio_current(f.lease)) {
            last=f.lease;uint8_t reply[180];
            bus_poll();
            int n=board_exchange("BLE",f.lease,f.data,f.len,reply,sizeof(reply));
            if(n>=2 && reply[0]==0xa2 && reply[1]==0x84){
                portENTER_CRITICAL(&window_lock);window_until=0;portEXIT_CRITICAL(&window_lock);
            }
            if(n<0){board_disconnect(f.lease);radio_close(f.lease);}
            else if(radio_current(f.lease))radio_send(f.lease,reply,(size_t)n);
            else board_disconnect(f.lease);
        }
        bus_poll();reader_poll();pn532_poll();bus_poll();event("tick",0,"","",out,sizeof(out));
        bool pressed=!gpio_get_level(AK_BUTTON_GPIO);
        if(!pressed){down=0;handled=false;}
        else if(!down)down=now;
        else if(!handled && now-down>=(legacy?8000u:3000u) && lcd_ok) {
            handled=true;
            int len=event("window",0,legacy?"migrate":"","",out,sizeof(out));
            xSemaphoreTake(screen_lock,portMAX_DELAY);
            memset(registration_code,0,sizeof(registration_code));
            if(len==3 && !strcmp(out,"OEM"))memcpy(registration_code,"OEM",4);
            bool displayed=(len==3 || (len==4 && !strcmp(out,"BOND"))) && render();xSemaphoreGive(screen_lock);
            if(!displayed)event("closeWindow",0,"","",out,sizeof(out));
            portENTER_CRITICAL(&window_lock);window_until=displayed?akl_ms()+60000:0;portEXIT_CRITICAL(&window_lock);
            memset(out,0,sizeof(out));
        }
        if(!radio_pairing_open() && registration_code[0]) {
            xSemaphoreTake(screen_lock,portMAX_DELAY);memset(registration_code,0,sizeof(registration_code));render();xSemaphoreGive(screen_lock);
        }
    }
failed:
    if(js){JS_FreeContext(js);js=NULL;}
    if(rt)JS_FreeRuntime(rt);
    ESP_LOGE("AKL2","Access runtime unavailable");vTaskDelete(NULL);
}
void app_main(void) {
    if(nvs_flash_init()!=ESP_OK || nvs_flash_init_partition("akl_r2")!=ESP_OK ||
       nvs_open_from_partition("akl_r2","access",NVS_READWRITE,&kv)!=ESP_OK)return;
    nvs_handle_t old;
    esp_err_t e=nvs_flash_init_partition("akl_keys");
    if(e!=ESP_OK)return;
    e=nvs_open_from_partition("akl_keys","akl",NVS_READONLY,&old);
    if(e==ESP_OK){
        size_t n=0;e=nvs_get_blob(old,"snapshot",NULL,&n);nvs_close(old);
        if(e!=ESP_OK && e!=ESP_ERR_NVS_NOT_FOUND)return;
        legacy=e==ESP_OK;
    }else if(e!=ESP_ERR_NVS_NOT_FOUND)return;
    screen_lock=xSemaphoreCreateMutex();inbox=xQueueCreate(4,sizeof(frame_t));
    if(!screen_lock || !inbox)return;
    gpio_config_t b={.pin_bit_mask=1ULL<<AK_BUTTON_GPIO,.mode=GPIO_MODE_INPUT,.pull_up_en=1};
    gpio_config(&b);lcd_ok=lcd_display_init();render();
    bus_start();
    if(!radio_start()) {bootloader_random_enable();ESP_LOGW("AKL2","BLE unavailable");}
    if(xTaskCreate(worker,"akl2",64*1024,NULL,3,NULL)!=pdPASS)ESP_LOGE("AKL2","Access stack allocation failed");
}
