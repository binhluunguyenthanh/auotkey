#include "../body/logic.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    body_t b={0};uint8_t reply[8],hb[8]={1,0,1,0,3,0,0,0},cmd[8]={2,1,1,0,3,0,0,0};
    assert(!body_receive(&b,0x100,cmd,0,reply));
    assert(!body_receive(&b,0x181,hb,1,reply));
    assert(body_receive(&b,0x100,cmd,2,reply) && reply[0]==0 && reply[1]==1);
    assert(body_receive(&b,0x100,cmd,3,reply) && reply[0]==0 && b.transaction==1);
    cmd[0]=1;assert(!body_receive(&b,0x100,cmd,4,reply));cmd[2]=2;
    assert(body_receive(&b,0x100,cmd,5,reply) && reply[1]==0);
    cmd[0]=4;cmd[2]=3;assert(body_receive(&b,0x100,cmd,6,reply) && reply[0]==2);
    cmd[2]=4;assert(!body_receive(&b,0x100,cmd,601,reply));assert(!b.ready);
    hb[2]++;assert(!body_receive(&b,0x181,hb,602,reply) && b.ready);
    cmd[4]=2;assert(!body_receive(&b,0x100,cmd,603,reply));
    cmd[4]=3;cmd[0]=2;assert(body_receive(&b,0x100,cmd,604,reply));
    cmd[2]++;cmd[0]=4;assert(body_receive(&b,0x100,cmd,605,reply) && reply[1]==5);
    body_tick(&b,1204);assert(b.state==1);
    puts("PASS Blue Pill logic: heartbeat, boot ID, duplicate transaction, interlock and LED");return 0;
}
