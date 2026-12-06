#include "akl_board.h"
#include <string.h>
// Reader driver calls these on the Access task, once per presence/removal.
// Transceive returns response bytes including the ISO 7816-4 status word.
static akl_apdu_io card;
static bool held,pending;
static uint32_t lease=0x80000000u;
static bool commissioning,confirming;
static uint64_t poll_at;
bool reader_current(uint32_t id){return held && lease==id;}
static const uint8_t select_aid[]={0,0xa4,4,0,7,0xf0,0x41,0x4b,0x4c,0x32,0x01,0x01,0};
static int apdu(const uint8_t *cmd,size_t len,uint8_t *out,size_t cap) {
    int n=card?card(cmd,len,out,cap):-1;
    return n>=2 && (size_t)n<=cap && out[n-2]==0x90 && out[n-1]==0 ? n-2:-1;
}
static int send_card(uint8_t ins,const uint8_t *data,size_t len,uint8_t *out,size_t cap) {
    uint8_t cmd[261]={0x80,ins,0,0};if(len>255)return -1;
    cmd[4]=len;if(len)memcpy(cmd+5,data,len);cmd[5+len]=0;return apdu(cmd,len+6,out,cap);
}
void reader_removed(void) {
    if(held)board_disconnect(lease);
    held=false;pending=false;commissioning=false;confirming=false;card=NULL;
}
/* A3 is an internal call into the shared Access policy engine. APDU INS values are private. */
static int engine(uint8_t step,const uint8_t *p,size_t n,uint8_t *r) {
    uint8_t in[255]={0xa3,step};if(n>253)return -1;
    if(n)memcpy(in+2,p,n);
    int k=board_exchange("NFC",lease,in,n+2,r,255);
    return k>=2 && r[0]==0xa3 && r[1]==step?k:-1;
}
static void final(const uint8_t *r,int n){
    uint8_t ack[4];
    pending=n==3 && r[2]==0;
    if(pending)poll_at=akl_ms()+30;
    else if(n>3 && r[2]==1){
        int delivered=send_card(0x72,r+3,n-3,ack,sizeof(ack));
        if(confirming && delivered==0){confirming=false;commissioning=true;poll_at=akl_ms()+25;}
    }
}
static void pair_step(void){
    uint8_t p[255],r[180],ack[4];poll_at=akl_ms()+25;
    int n=send_card(0x75,NULL,0,p,sizeof(p));
    if(n==1 && p[0]==0)return;
    if(n<3 || p[0]!=1 || p[1]!=0xa2)goto stop;
    uint8_t op=p[2];
    if(!(op==1 || op==2 || op==3 || op==4 || op==10 || op==11 || op==13))goto stop;
    n=board_exchange("NFC",lease,p+1,n-1,r,sizeof(r));
    if(n<2 || send_card(0x76,r,n,ack,sizeof(ack))!=0)goto stop;
    return;
stop:
    commissioning=false;board_disconnect(lease);
}
void reader_present(akl_apdu_io io) {
    if(held || !io)return;
    held=true;card=io;lease=(lease+1)|0x80000000u;
    uint8_t p[255],r[255];int n=apdu(select_aid,sizeof(select_aid),p,sizeof(p));
    if(n!=1)return;
    if(p[0]==80){commissioning=true;pair_step();return;}
    confirming=p[0]==83;
    const uint8_t purpose=7;
    if((!confirming && p[0]!=68) || (n=engine(1,&purpose,confirming?1:0,r))!=84)return;
    n=send_card(0x70,r+2,n-2,p,sizeof(p));if(n!=98 || engine(2,p,n,r)!=67)return;
    if(r[2]){
        n=send_card(0x74,r+3,64,p,sizeof(p));if(n!=200 || engine(3,p,n,r)<0)return;
    }
    n=engine(4,NULL,0,r);if(n<2)return;
    n=send_card(0x71,r+2,n-2,p,sizeof(p));if(n<0)return;
    n=engine(5,p,n,r);if(n>=3)final(r,n);
}
void reader_poll(void) {
    if(!held || akl_ms()<poll_at)return;
    if(commissioning){pair_step();return;}
    if(pending){uint8_t r[255];int n=engine(6,NULL,0,r);if(n>=3)final(r,n);else pending=false;}
}
