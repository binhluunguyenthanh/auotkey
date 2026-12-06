#include "stm32f1xx.h"
#include "logic.h"
#include <string.h>
static volatile uint32_t ticks;
void _init(void){} /* CMSIS startup calls newlib before main. */
void SysTick_Handler(void){ticks++;}
// Last flash page is outside the linker's application area. One new halfword
// per cold boot, no automatic erase or counter reuse when the page is full.
static uint32_t next_boot(void){
    volatile uint16_t *page=(volatile uint16_t*)0x0800fc00u;
    unsigned i=0;while(i<512 && page[i]!=0xffff)i++;
    if(i==512)return 0;
    FLASH->KEYR=0x45670123;FLASH->KEYR=0xcdef89ab;
    FLASH->SR=FLASH_SR_PGERR|FLASH_SR_WRPRTERR|FLASH_SR_EOP;
    FLASH->CR|=FLASH_CR_PG;page[i]=0;
    while(FLASH->SR&FLASH_SR_BSY){}
    FLASH->CR&=~FLASH_CR_PG;FLASH->CR|=FLASH_CR_LOCK;
    return page[i]==0 && !(FLASH->SR&(FLASH_SR_PGERR|FLASH_SR_WRPRTERR))?i+1:0;
}
static void uart(char c){while(!(USART1->SR&USART_SR_TXE)){}USART1->DR=c;}
static void log_tx(uint32_t gen,uint16_t tx,uint8_t state){
    const char h[]="0123456789abcdef";uart('B');uart(' ');
    for(int i=28;i>=0;i-=4)uart(h[(gen>>i)&15]);
    uart('/');for(int i=12;i>=0;i-=4)uart(h[(tx>>i)&15]);
    uart(' ');uart(h[state&15]);uart('\r');uart('\n');
}
static bool transmit(unsigned id,const uint8_t p[8]){
    unsigned i;for(i=0;i<3;i++)if(CAN1->TSR&(CAN_TSR_TME0<<i))break;
    if(i==3)return false;
    uint32_t lo,hi;memcpy(&lo,p,4);memcpy(&hi,p+4,4);
    CAN1->sTxMailBox[i].TDTR=8;CAN1->sTxMailBox[i].TDLR=lo;CAN1->sTxMailBox[i].TDHR=hi;
    CAN1->sTxMailBox[i].TIR=(id<<21)|CAN_TI0R_TXRQ;return true;
}
int main(void){
    // Blue Pill profile: external 8 MHz crystal, PB8 RX / PB9 TX (CAN remap).
    RCC->CR|=RCC_CR_HSEON;while(!(RCC->CR&RCC_CR_HSERDY)){}
    RCC->CFGR=(RCC->CFGR&~RCC_CFGR_SW)|RCC_CFGR_SW_HSE;
    while((RCC->CFGR&RCC_CFGR_SWS)!=RCC_CFGR_SWS_HSE){}
    SysTick_Config(8000);
    RCC->APB2ENR|=RCC_APB2ENR_AFIOEN|RCC_APB2ENR_IOPAEN|RCC_APB2ENR_IOPBEN|RCC_APB2ENR_IOPCEN|RCC_APB2ENR_USART1EN;
    RCC->APB1ENR|=RCC_APB1ENR_CAN1EN;
    GPIOC->BSRR=1u<<13;GPIOC->CRH=(GPIOC->CRH&~(15u<<20))|(2u<<20);
    GPIOB->CRH=(GPIOB->CRH&~255u)|0xb8u;GPIOB->BSRR=1u<<8;
    GPIOA->CRH=(GPIOA->CRH&~(15u<<4))|(0xbu<<4);USART1->BRR=69;USART1->CR1=USART_CR1_UE|USART_CR1_TE;
    AFIO->MAPR=(AFIO->MAPR&~(3u<<13))|(2u<<13);
    uint32_t boot=next_boot();if(!boot)for(;;)__WFI();
    CAN1->MCR=CAN_MCR_INRQ|CAN_MCR_ABOM|CAN_MCR_NART;while(!(CAN1->MSR&CAN_MSR_INAK)){}
    CAN1->BTR=(12u<<16)|(1u<<20); // 1 + 13 + 2 time quanta, prescaler 1
    CAN1->FMR|=CAN_FMR_FINIT;CAN1->FS1R|=1;CAN1->sFilterRegister[0].FR1=0;CAN1->sFilterRegister[0].FR2=0;
    CAN1->FA1R|=1;CAN1->FMR&=~CAN_FMR_FINIT;CAN1->MCR&=~CAN_MCR_INRQ;
    while(CAN1->MSR&CAN_MSR_INAK){}
    body_t body={0};uint16_t alive=0;uint32_t previous=0;
    for(;;){
        uint32_t now=ticks;body_tick(&body,now);
        if(now-previous>=200){
            uint8_t hb[8]={body.state,0};memcpy(hb+2,&alive,2);memcpy(hb+4,&boot,4);
            if(transmit(0x180,hb)){previous=now;alive++;}
        }
        if(CAN1->RF0R&CAN_RF0R_FMP0){
            uint32_t ident=CAN1->sFIFOMailBox[0].RIR,dlc=CAN1->sFIFOMailBox[0].RDTR&15u;
            uint32_t lo=CAN1->sFIFOMailBox[0].RDLR,hi=CAN1->sFIFOMailBox[0].RDHR;
            CAN1->RF0R=CAN_RF0R_RFOM0;
            uint8_t data[8],res[8];memcpy(data,&lo,4);memcpy(data+4,&hi,4);
            if(!(ident&6u) && dlc==8 && body_receive(&body,ident>>21,data,now,res)){
                GPIOC->BSRR=(body.state&1)?1u<<29:1u<<13;
                transmit(0x101,res);log_tx(body.generation,body.transaction,body.state);
            }
        }
    }
}
