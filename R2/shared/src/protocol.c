#include "protocol.h"
#include <string.h>

uint16_t protocol_read_u16(const uint8_t *b)
{
    return (uint16_t)b[0] | ((uint16_t)b[1] << 8);
}

uint32_t protocol_read_u32(const uint8_t *b)
{
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
           ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

uint64_t protocol_read_u64(const uint8_t *b)
{
    return (uint64_t)protocol_read_u32(b) | ((uint64_t)protocol_read_u32(b + 4) << 32);
}

void protocol_write_u16(uint8_t *b, uint16_t v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
}

void protocol_write_u32(uint8_t *b, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) b[i] = (uint8_t)(v >> (8 * i));
}

void protocol_write_u64(uint8_t *b, uint64_t v)
{
    for (unsigned i = 0; i < 8; ++i) b[i] = (uint8_t)(v >> (8 * i));
}

/* Volatile giữ việc xóa dữ liệu ngay cả khi compiler tối ưu buffer hết dùng. */
void protocol_zeroize(void *memory, size_t len)
{
    volatile uint8_t *bytes = (volatile uint8_t *)memory;
    if (!bytes) return;
    while (len--) *bytes++ = 0;
}

static bool command_args_valid(uint8_t opcode, const uint8_t *args, uint8_t len)
{
    switch (opcode) {
    case AK_LOCK:
    case AK_UNLOCK:
    case AK_TRUNK_OPEN:
    case AK_START_AUTH:
    case AK_GET_STATUS:
    case AK_GET_SYSTEM_INFO:
    case AK_LIST_KEYS:
        return len == 0;
    case AK_CREATE_KEY:
        /* id + mask + not_before + expires_at + K = 1+1+8+8+32. */
        return len == 50 && args[0] >= 2 && args[0] <= 4 && (args[1] & 0xe0) == 0;
    case AK_REVOKE_KEY:
        return len == 1 && args[0] >= 2 && args[0] <= 4;
    case AK_SET_TIME:
        return len == 8;
    case AK_GET_LOG_PAGE:
        return len == 3 && args[2] >= 1 && args[2] <= 4;
    default:
        return false;
    }
}

ak_result_t protocol_decode(const uint8_t *bytes, size_t len, ak_message_t *out)
{
    if (!out) return AK_BAD_FRAME;
    memset(out, 0, sizeof(*out));
    if (!bytes || len < AK_HEADER_LEN || len > AK_FRAME_MAX) return AK_BAD_FRAME;
    if (bytes[0] != 1) return AK_VERSION_UNSUPPORTED;
    uint16_t declared = protocol_read_u16(bytes + 4);
    if (declared != len - AK_HEADER_LEN || protocol_read_u16(bytes + 2) == 0)
        return AK_BAD_FRAME;

    out->type = bytes[1];
    out->request_id = protocol_read_u16(bytes + 2);
    out->payload_len = declared;
    out->payload = bytes + AK_HEADER_LEN;
    const uint8_t *p = out->payload;
    switch (out->type) {
    case AK_AUTH_BEGIN:
        if (declared != 17 || p[0] < 1 || p[0] > 4) return AK_BAD_FRAME;
        out->key_id = p[0];
        break;
    case AK_AUTH_PROOF:
        if (declared != 37 || p[0] < 1 || p[0] > 4) return AK_BAD_FRAME;
        out->key_id = p[0];
        out->sid = protocol_read_u32(p + 1);
        break;
    case AK_ENROLL_OWNER:
        if (declared != 40) return AK_BAD_FRAME;
        break;
    case AK_COMMAND:
        /* 4 SID + 4 seq + opcode + args_len + tag32 = 42 byte cố định. */
        if (declared < 42 || p[9] > AK_ARGS_MAX || declared != 42u + p[9])
            return AK_BAD_FRAME;
        out->sid = protocol_read_u32(p);
        out->seq = protocol_read_u32(p + 4);
        out->opcode = p[8];
        out->args_len = p[9];
        out->args = p + 10;
        if (!command_args_valid(out->opcode, out->args, out->args_len)) return AK_BAD_FRAME;
        break;
    case AK_AUTH_CHALLENGE:
        if (declared != 37 || p[0] != AK_OK) return AK_BAD_FRAME;
        out->sid = protocol_read_u32(p + 1);
        break;
    case AK_AUTH_RESULT:
        if (declared != 5 && declared != 37) return AK_BAD_FRAME;
        if ((p[0] == AK_OK) != (declared == 37)) return AK_BAD_FRAME;
        out->sid = protocol_read_u32(p + 1);
        break;
    case AK_COMMAND_RESULT:
        if (declared < 42 || p[9] > AK_ARGS_MAX || declared != 42u + p[9])
            return AK_BAD_FRAME;
        if (p[8] != AK_OK && p[8] != AK_OK_ALREADY && p[9] != 0) return AK_BAD_FRAME;
        out->sid = protocol_read_u32(p);
        out->seq = protocol_read_u32(p + 4);
        out->args_len = p[9];
        out->args = p + 10;
        break;
    case AK_ENROLL_RESULT:
        if (declared != 1) return AK_BAD_FRAME;
        break;
    default:
        return AK_BAD_FRAME;
    }
    return AK_OK;
}

bool protocol_encode(uint8_t type, uint16_t request_id, const uint8_t *payload,
                     uint16_t payload_len, ak_frame_t *out)
{
    if (!out || !request_id || payload_len > AK_FRAME_MAX - AK_HEADER_LEN ||
        (payload_len && !payload)) return false;
    memset(out, 0, sizeof(*out));
    out->len = AK_HEADER_LEN + payload_len;
    out->bytes[0] = 1;
    out->bytes[1] = type;
    protocol_write_u16(out->bytes + 2, request_id);
    protocol_write_u16(out->bytes + 4, payload_len);
    if (payload_len) memcpy(out->bytes + AK_HEADER_LEN, payload, payload_len);
    ak_message_t check;
    if (protocol_decode(out->bytes, out->len, &check) != AK_OK) {
        protocol_zeroize(out, sizeof(*out));
        return false;
    }
    return true;
}

bool protocol_result_data_valid(uint8_t opcode, ak_result_t result,
                                const uint8_t *data, uint8_t len)
{
    if (len > AK_ARGS_MAX || (len && !data)) return false;
    if (result != AK_OK && result != AK_OK_ALREADY) return len == 0;
    switch (opcode) {
    case AK_LOCK:
    case AK_UNLOCK:
    case AK_TRUNK_OPEN:
    case AK_START_AUTH:
    case AK_GET_STATUS:
        return len == AK_STATUS_LEN;
    case AK_GET_SYSTEM_INFO:
        return len == 11;
    case AK_CREATE_KEY:
    case AK_REVOKE_KEY:
    case AK_SET_TIME:
        return len == 0;
    case AK_LIST_KEYS:
        return len >= 1 && data[0] <= 4 && len == 1u + 20u * data[0];
    case AK_GET_LOG_PAGE:
        return len >= 1 && data[0] <= 4 && len == 1u + 24u * data[0];
    default:
        return false;
    }
}

void protocol_encode_status(const ak_vehicle_snapshot_t *vehicle, uint64_t now_ms,
                            uint8_t out[AK_STATUS_LEN])
{
    memset(out, 0, AK_STATUS_LEN);
    if (!vehicle || !vehicle->known || now_ms < vehicle->received_at_ms) {
        out[1] = 2;
        protocol_write_u32(out + 2, UINT32_MAX);
        return;
    }
    uint64_t age = now_ms - vehicle->received_at_ms;
    out[0] = vehicle->state;
    out[1] = age >= AK_HEARTBEAT_LOST_MS ? 2 : vehicle->fault;
    /* 0xffffffff dành riêng UNKNOWN; tuổi trạng thái đã biết bão hòa thấp hơn. */
    protocol_write_u32(out + 2, age >= UINT32_MAX ? UINT32_MAX - 1u : (uint32_t)age);
}

bool protocol_can_command(const ak_can_dispatch_t *d, ak_can_frame_t *out)
{
    if (!d || !out || d->opcode < AK_LOCK || d->opcode > AK_START_AUTH ||
        d->key_id < 1 || d->key_id > 4 || !d->transaction_id || !d->access_boot_id)
        return false;
    memset(out, 0, sizeof(*out));
    out->id = AK_CAN_COMMAND_ID;
    out->dlc = 8;
    out->bytes[0] = d->opcode;
    out->bytes[1] = d->key_id;
    protocol_write_u16(out->bytes + 2, d->transaction_id);
    protocol_write_u32(out->bytes + 4, d->access_boot_id);
    return true;
}

bool protocol_can_access_heartbeat(bool ready, uint16_t alive, uint32_t boot_id,
                                   ak_can_frame_t *out)
{
    if (!out || !boot_id) return false;
    memset(out, 0, sizeof(*out));
    out->id = AK_CAN_ACCESS_HEARTBEAT_ID;
    out->dlc = 8;
    out->bytes[0] = ready ? 1 : 0;
    protocol_write_u16(out->bytes + 2, alive);
    protocol_write_u32(out->bytes + 4, boot_id);
    return true;
}

bool protocol_can_decode(const ak_can_frame_t *f, uint64_t received_at_ms,
                         ak_can_event_t *out)
{
    if (!f || !out || f->dlc != 8 || f->extended || f->rtr || f->fd ||
        (f->bytes[1] & 0xe0)) return false;
    memset(out, 0, sizeof(*out));
    out->received_at_ms = received_at_ms;
    if (f->id == AK_CAN_RESPONSE_ID) {
        if (f->bytes[0] > 5 || !protocol_read_u16(f->bytes + 2) ||
            !protocol_read_u32(f->bytes + 4)) return false;
        out->kind = AK_CAN_RESPONSE;
        out->result = f->bytes[0];
        out->state = f->bytes[1];
        out->transaction_id = protocol_read_u16(f->bytes + 2);
        out->access_boot_id = protocol_read_u32(f->bytes + 4);
    } else if (f->id == AK_CAN_BODY_HEARTBEAT_ID) {
        if ((f->bytes[0] & 0xe0) || f->bytes[1] > 2 ||
            !protocol_read_u32(f->bytes + 4)) return false;
        out->kind = AK_CAN_HEARTBEAT;
        out->state = f->bytes[0];
        out->fault = f->bytes[1];
        out->alive = protocol_read_u16(f->bytes + 2);
        out->body_boot_id = protocol_read_u32(f->bytes + 4);
    } else {
        return false;
    }
    return true;
}
