#include "../body/logic.h"
#include "protocol.h"
#include <stdio.h>

/* Feed the same CAN bytes emitted by Access to the Blue Pill's state machine. */
int main(void){
    body_t body={0};
    unsigned gen,tx,action,role;
    while(scanf("%u %u %u %u",&gen,&tx,&action,&role)==4){
        ak_can_dispatch_t d={.access_boot_id=gen,.transaction_id=(uint16_t)tx,.opcode=action,.key_id=role};
        ak_can_frame_t heart,cmd,r={.id=AK_CAN_RESPONSE_ID,.dlc=8};
        ak_can_event_t result;
        if(!protocol_can_access_heartbeat(true,(uint16_t)tx,gen,&heart))return 2;
        body_receive(&body,heart.id,heart.bytes,tx,r.bytes);
        if(!protocol_can_command(&d,&cmd) || !body_receive(&body,cmd.id,cmd.bytes,tx,r.bytes)
           || !protocol_can_decode(&r,tx,&result) || result.access_boot_id!=gen || result.transaction_id!=tx)
            return 3;
        printf("%u %u %u %u\n",body.generation,body.transaction,result.result,result.state);
        fflush(stdout);
    }
    return 0;
}
