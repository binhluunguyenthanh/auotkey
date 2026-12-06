#include "logic.h"
#include <string.h>
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
enum { UNLOCKED=1u,START_AUTH=4u };
void body_tick(body_t *b,uint32_t now){
    if(now-b->heartbeat>=600)b->ready=false;
    if(!b->ready || now-b->start_at>=10000)b->state&=(uint8_t)~START_AUTH;
}
bool body_receive(body_t *b,uint16_t id,const uint8_t data[8],uint32_t now,uint8_t reply[8]){
    uint32_t gen=le32(data+4);uint16_t tx=(uint16_t)data[2]|((uint16_t)data[3]<<8);
    body_tick(b,now);
    if(id==0x181){
        if(!gen || data[0]>1 || data[1] || gen<b->generation)return false;
        if(gen!=b->generation){b->generation=gen;b->transaction=0;b->has_alive=false;}
        uint16_t step=(uint16_t)(tx-b->alive);
        if(b->has_alive && (step==0 || step>=0x8000))return false;
        b->has_alive=true;b->alive=tx;b->ready=data[0]!=0;b->heartbeat=now;return false;
    }
    if(id!=0x100 || !b->ready || !tx || gen!=b->generation || data[1]<1 || data[1]>4)return false;
    if(tx<=b->transaction){
        if(tx==b->transaction && !memcmp(b->previous,data,8)){memcpy(reply,b->response,8);return true;}
        return false;
    }
    uint8_t result=0;
    switch(data[0]){
    case 1:result=(b->state&UNLOCKED)?0:1;b->state&=(uint8_t)~(UNLOCKED|START_AUTH);break;
    case 2:result=(b->state&UNLOCKED)?1:0;b->state|=UNLOCKED;break;
    case 4:
        if(!(b->state&UNLOCKED))result=2;
        else if(b->state&START_AUTH)result=1;
        else {b->state|=START_AUTH;b->start_at=now;}
        break;
    default:result=5;break;
    }
    memcpy(reply,data,8);reply[0]=result;reply[1]=b->state;
    b->transaction=tx;memcpy(b->previous,data,8);memcpy(b->response,reply,8);return true;
}
