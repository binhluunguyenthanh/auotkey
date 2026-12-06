#ifndef AUTOKEY_PROTOCOL_H
#define AUTOKEY_PROTOCOL_H

#include "access_types.h"

/* R1 mục 4: decode từng byte, không ép kiểu buffer sang struct. */
uint16_t protocol_read_u16(const uint8_t *bytes);
uint32_t protocol_read_u32(const uint8_t *bytes);
uint64_t protocol_read_u64(const uint8_t *bytes);
void protocol_write_u16(uint8_t *bytes, uint16_t value);
void protocol_write_u32(uint8_t *bytes, uint32_t value);
void protocol_write_u64(uint8_t *bytes, uint64_t value);
ak_result_t protocol_decode(const uint8_t *bytes, size_t len, ak_message_t *out);
bool protocol_encode(uint8_t type, uint16_t request_id, const uint8_t *payload,
                     uint16_t payload_len, ak_frame_t *out);
bool protocol_result_data_valid(uint8_t opcode, ak_result_t result,
                                const uint8_t *data, uint8_t len);
void protocol_encode_status(const ak_vehicle_snapshot_t *vehicle, uint64_t now_ms,
                            uint8_t out[AK_STATUS_LEN]);
void protocol_zeroize(void *memory, size_t len);

/* CAN service Task 3 sở hữu driver; codec này chỉ mô tả wire contract R1. */
#define AK_CAN_COMMAND_ID 0x100u
#define AK_CAN_RESPONSE_ID 0x101u
#define AK_CAN_BODY_HEARTBEAT_ID 0x180u
#define AK_CAN_ACCESS_HEARTBEAT_ID 0x181u
#define AK_CAN_BITRATE 500000u
typedef struct {
    uint16_t id;
    uint8_t dlc;
    bool extended;
    bool rtr;
    bool fd;
    uint8_t bytes[8];
} ak_can_frame_t;
bool protocol_can_command(const ak_can_dispatch_t *dispatch, ak_can_frame_t *out);
bool protocol_can_access_heartbeat(bool ready, uint16_t alive, uint32_t boot_id,
                                   ak_can_frame_t *out);
bool protocol_can_decode(const ak_can_frame_t *frame, uint64_t received_at_ms,
                         ak_can_event_t *out);

#endif
