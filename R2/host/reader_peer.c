#include "../access/main/akl_board.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint64_t now;
static int bridge(const char *who,uint32_t lease,const uint8_t *data,size_t len,uint8_t *out,size_t cap){
    printf("%s %u ",who,(unsigned)lease);for(size_t i=0;i<len;i++)printf("%02x",data[i]);puts("");fflush(stdout);
    char s[512];if(!fgets(s,sizeof(s),stdin))return -1;s[strcspn(s,"\r\n")]=0;
    if(!strcmp(s,"LOST"))return -1;
    size_t n=strlen(s);if(n%2 || n/2>cap)return -1;
    for(size_t i=0;i<n;i+=2){char h[3]={s[i],s[i+1],0};out[i/2]=(uint8_t)strtoul(h,NULL,16);}return (int)n/2;
}
static int transceive(const uint8_t *d,size_t n,uint8_t *o,size_t cap){return bridge("APDU",0,d,n,o,cap);}
int board_exchange(const char *ch,uint32_t lease,const uint8_t *d,size_t n,uint8_t *o,size_t cap){return bridge(ch,lease,d,n,o,cap);}
void board_disconnect(uint32_t lease){printf("CLOSE %u\n",(unsigned)lease);}
uint64_t akl_ms(void){return now;}
int main(void){
    char line[64];while(fgets(line,sizeof(line),stdin)){
        if(!strncmp(line,"tap",3))reader_present(transceive);
        if(!strncmp(line,"remove",6))reader_removed();
        if(!strncmp(line,"poll",4)){now+=80;reader_poll();}
        puts("DONE");fflush(stdout);
    }return 0;
}
