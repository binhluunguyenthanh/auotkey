#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

uint64_t akl_ms(void);
bool radio_start(void);
bool radio_current(uint32_t lease);
void radio_send(uint32_t lease,const uint8_t *reply,size_t size);
void radio_close(uint32_t lease);
bool radio_pairing_open(void);
bool board_queue(uint32_t lease,const uint8_t *data,size_t size);
bool board_show_ble(uint32_t passkey);
void board_clear_ble(void);
bool bus_start(void);
bool bus_submit(const char *token,unsigned action,unsigned role);
void bus_poll(void);
void board_body_result(const char *token,unsigned code,unsigned state,uint64_t received);
int board_exchange(const char *channel,uint32_t lease,const uint8_t *in,size_t n,uint8_t *out,size_t cap);
void board_disconnect(uint32_t lease);
typedef int (*akl_apdu_io)(const uint8_t*,size_t,uint8_t*,size_t);
void reader_present(akl_apdu_io transceive);
void reader_removed(void);
void reader_poll(void);
bool reader_current(uint32_t lease);

void pn532_start(void);
void pn532_poll(void);
