#ifndef ACCESS_TYPES_H
#define ACCESS_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Kích thước và deadline lấy từ R1 mục 4–5, không phải kích thước tùy chọn. */
#define AK_FRAME_MAX 180u
#define AK_HEADER_LEN 6u
#define AK_ARGS_MAX 132u
#define AK_PROTOCOL_INFO_LEN 11u
#define AK_STATUS_LEN 6u
#define AK_REQUIRED_MTU 185u
#define AK_BLE_QUEUE_DEPTH 8u
#define AK_CAN_TIMEOUT_MS 300u
#define AK_HEARTBEAT_MS 200u
#define AK_HEARTBEAT_LOST_MS 600u
#define AK_DUPLICATE_CACHE_MS 5000u
#define AK_CHALLENGE_MS 10000u
#define AK_SESSION_IDLE_MS 60000u
#define AK_SESSION_ABSOLUTE_MS 600000u
#define AK_NO_CONNECTION UINT16_MAX

typedef enum {
    AK_OK = 0x00, AK_OK_ALREADY = 0x01, AK_PENDING = 0x02,
    AK_BAD_FRAME = 0x10, AK_VERSION_UNSUPPORTED = 0x11, AK_MTU_TOO_SMALL = 0x12,
    AK_AUTH_REQUIRED = 0x20, AK_AUTH_FAILED = 0x21, AK_SESSION_EXPIRED = 0x22,
    AK_REPLAY_DETECTED = 0x23, AK_RATE_LIMITED = 0x24,
    AK_PERMISSION_DENIED = 0x30, AK_KEY_EXPIRED = 0x31, AK_KEY_NOT_YET_VALID = 0x32,
    AK_KEY_REVOKED = 0x33, AK_TIME_UNTRUSTED = 0x34, AK_WRONG_BOND = 0x35,
    AK_KEY_TABLE_FULL = 0x36, AK_KEY_ID_CONFLICT = 0x37,
    AK_CAN_NOT_READY = 0x40, AK_CAN_TIMEOUT = 0x41, AK_ACTUATOR_FAULT = 0x42,
    AK_CONDITIONS_NOT_CORRECT = 0x43, AK_BUSY = 0x44,
    AK_STORAGE_ERROR = 0x50, AK_RECOVERY_REQUIRED = 0x51
} ak_result_t;

typedef enum {
    AK_AUTH_BEGIN = 0x01, AK_AUTH_PROOF = 0x02, AK_COMMAND = 0x03,
    AK_ENROLL_OWNER = 0x04, AK_AUTH_CHALLENGE = 0x81,
    AK_AUTH_RESULT = 0x82, AK_COMMAND_RESULT = 0x83, AK_ENROLL_RESULT = 0x84
} ak_message_type_t;

typedef enum {
    AK_LOCK = 0x01, AK_UNLOCK = 0x02, AK_TRUNK_OPEN = 0x03,
    AK_START_AUTH = 0x04, AK_GET_STATUS = 0x10, AK_GET_SYSTEM_INFO = 0x11,
    AK_CREATE_KEY = 0x20, AK_REVOKE_KEY = 0x21, AK_LIST_KEYS = 0x22,
    AK_SET_TIME = 0x23, AK_GET_LOG_PAGE = 0x24
} ak_opcode_t;

typedef struct { uint16_t len; uint8_t bytes[AK_FRAME_MAX]; } ak_frame_t;

/* Các con trỏ chỉ hợp lệ trong lần gọi decode hiện tại, không đưa qua queue. */
typedef struct {
    uint8_t type;
    uint16_t request_id;
    uint16_t payload_len;
    const uint8_t *payload;
    uint32_t sid;
    uint32_t seq;
    uint8_t opcode;
    uint8_t args_len;
    const uint8_t *args;
    uint8_t key_id;
} ak_message_t;

typedef struct {
    uint16_t conn_handle;
    uint32_t epoch;
    uint16_t mtu;
    bool connected;
    bool encrypted;
    bool authenticated;
    bool bonded;
    bool secure_connections;
    bool result_subscribed;
    bool status_subscribed;
    uint8_t peer_identity[7]; /* type + địa chỉ identity 6 byte do stack cấp. */
} ak_link_t;

typedef struct {
    bool authenticated;
    bool challenge_pending;
    bool read_status;
    bool owner_present;
    bool clock_valid;
    bool recovery_required;
    uint8_t key_id;
    uint32_t sid;
    uint32_t authorization_generation;
    uint64_t challenge_deadline_ms;
    uint64_t idle_deadline_ms;
    uint64_t absolute_deadline_ms;
    uint64_t key_deadline_ms;
    uint64_t ecu_time;
    uint64_t cooldown_deadline_ms;
} ak_session_snapshot_t;

typedef struct {
    uint32_t sid;
    uint32_t seq;
    uint8_t opcode;
    uint8_t key_id;
    uint8_t args_len;
    uint8_t args[AK_ARGS_MAX];
    uint32_t authorization_generation;
    bool duplicate;
} ak_verified_command_t;

typedef struct {
    ak_result_t status;
    ak_frame_t response;
    ak_session_snapshot_t session;
    bool pending;
    uint32_t operation_id;
} ak_security_reply_t;

typedef struct {
    ak_result_t status;
    uint8_t data_len;
    uint8_t data[AK_ARGS_MAX];
    bool pending;
    uint32_t operation_id;
} ak_local_result_t;

typedef struct {
    uint32_t operation_id;
    ak_result_t status;
    uint32_t committed_generation;
} ak_storage_event_t;

typedef struct {
    uint32_t token;
    uint8_t opcode;
    uint8_t key_id;
    uint16_t transaction_id;
    uint32_t access_boot_id;
    uint32_t body_boot_id;
    uint16_t conn_handle;
    uint32_t connection_epoch;
    uint32_t sid;
    uint32_t seq;
    uint16_t request_id;
    uint32_t authorization_generation;
    uint64_t deadline_ms;
} ak_can_dispatch_t;

typedef enum {
    AK_CAN_TX_ACCEPTED, AK_CAN_TX_DONE, AK_CAN_RESPONSE, AK_CAN_HEARTBEAT,
    AK_CAN_HEALTH, AK_CAN_TX_FAILED, AK_CAN_ACCESS_HEARTBEAT_TX
} ak_can_event_kind_t;

typedef struct {
    ak_can_event_kind_t kind;
    uint32_t token;
    uint32_t access_boot_id;
    uint32_t body_boot_id;
    uint16_t transaction_id;
    uint16_t alive;
    uint8_t result;
    uint8_t state;
    uint8_t fault;
    bool ready;
    uint64_t received_at_ms;
} ak_can_event_t;

typedef struct {
    bool known;
    uint8_t state;
    uint8_t fault;
    uint64_t received_at_ms;
    uint32_t body_boot_id;
} ak_vehicle_snapshot_t;

typedef struct {
    uint16_t conn_handle;
    uint32_t epoch;
    bool allowed;
    uint64_t deadline_ms;
    uint64_t captured_at_ms;
    bool session_valid;
    bool challenge_pending;
    uint64_t challenge_deadline_ms;
    uint32_t sid;
    uint64_t session_deadline_ms;
    uint8_t status[AK_STATUS_LEN];
} ak_read_snapshot_t;

typedef enum {
    AK_EVENT_CONNECTED, AK_EVENT_DISCONNECTED, AK_EVENT_LINK_SECURITY,
    AK_EVENT_SUBSCRIPTION, AK_EVENT_BLE_FRAME, AK_EVENT_CAN,
    AK_EVENT_SECURITY_RESULT, AK_EVENT_STORAGE_RESULT,
    AK_EVENT_INDICATION_DONE, AK_EVENT_PAIRING_WINDOW,
    AK_EVENT_OWNER_CONFIRM, AK_EVENT_FACTORY_RESET, AK_EVENT_TIMEOUT
} ak_event_kind_t;

typedef struct {
    ak_event_kind_t kind;
    uint16_t conn_handle;
    uint32_t epoch;
    uint64_t at_ms;
    union {
        ak_link_t link;
        ak_frame_t frame;
        ak_can_event_t can;
        ak_security_reply_t security;
        ak_storage_event_t storage;
        struct { uint32_t operation_id; bool success; } completion;
        struct { uint64_t deadline_ms; } physical;
    } data;
} ak_event_t;

#endif
