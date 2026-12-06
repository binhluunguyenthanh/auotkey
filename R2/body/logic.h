#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    uint32_t generation, heartbeat, start_at;
    uint16_t transaction,alive;
    uint8_t previous[8],response[8],state;
    bool ready,has_alive;
} body_t;
void body_tick(body_t *b,uint32_t now);
bool body_receive(body_t *b,uint16_t id,const uint8_t data[8],uint32_t now,uint8_t reply[8]);
