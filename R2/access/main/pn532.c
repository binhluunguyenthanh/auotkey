#include "akl_board.h"
#include "board_pins.h"
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "AKL2";

enum {
    PORT = UART_NUM_1,
    TX = 15,
    RX = 16,
    PN532_INIT_WAKE_RETRIES = 4,
    PN532_INIT_CMD_RETRIES = 3,
    PN532_INIT_TIMEOUT_MS = 300,
    PN532_PROBE_TIMEOUT_MS = 200,
};

static const uint8_t ack_frame[] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00};

static const uint8_t wake_preamble[] = {
    0x55, 0x55,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

typedef enum {
    PN532_OK = 0,
    PN532_ERR_ARG,
    PN532_ERR_TX,
    PN532_ERR_ACK_TIMEOUT,
    PN532_ERR_ACK_NACK,
    PN532_ERR_ACK_INVALID,
    PN532_ERR_RESP_TIMEOUT,
    PN532_ERR_RESP_HEADER,
    PN532_ERR_RESP_PN532_ERR,
    PN532_ERR_RESP_FRAME,
    PN532_ERR_RESP_CHECKSUM,
    PN532_ERR_RESP_OVERFLOW,
} pn532_status_t;

static bool online, present;
static uint64_t next_probe, next_poll_err_log;

static const char *status_name(pn532_status_t st)
{
    switch (st) {
    case PN532_OK: return "OK";
    case PN532_ERR_ARG: return "BAD_ARG";
    case PN532_ERR_TX: return "TX_FAIL";
    case PN532_ERR_ACK_TIMEOUT: return "ACK_TIMEOUT";
    case PN532_ERR_ACK_NACK: return "ACK_NACK";
    case PN532_ERR_ACK_INVALID: return "ACK_INVALID";
    case PN532_ERR_RESP_TIMEOUT: return "RESP_TIMEOUT";
    case PN532_ERR_RESP_HEADER: return "RESP_BAD_HEADER";
    case PN532_ERR_RESP_PN532_ERR: return "PN532_ERROR_FRAME";
    case PN532_ERR_RESP_FRAME: return "RESP_BAD_FRAME";
    case PN532_ERR_RESP_CHECKSUM: return "RESP_BAD_CHECKSUM";
    case PN532_ERR_RESP_OVERFLOW: return "RESP_OVERFLOW";
    default: return "UNKNOWN";
    }
}

static void format_hex(const uint8_t *data, size_t len, char *out, size_t out_size)
{
    if (!out || out_size == 0) return;
    if (!data || len == 0) {
        snprintf(out, out_size, "<none>");
        return;
    }
    size_t limit = len > 64 ? 64 : len;
    size_t pos = 0;
    for (size_t i = 0; i < limit; i++) {
        int n = snprintf(out + pos, out_size - pos, i ? " %02X" : "%02X", data[i]);
        if (n < 0 || (size_t)n >= out_size - pos) {
            pos = out_size - 1;
            break;
        }
        pos += (size_t)n;
    }
    if (len > limit && pos + 5 < out_size) {
        snprintf(out + pos, out_size - pos, " ...");
    }
}

static size_t drain_rx(uint8_t *sample, size_t sample_cap, size_t *sample_len)
{
    size_t total = 0;
    size_t saved = 0;
    uint8_t tmp[32];
    for (;;) {
        int n = uart_read_bytes(PORT, tmp, sizeof(tmp), 0);
        if (n <= 0) break;
        if (sample && saved < sample_cap) {
            size_t copy = (size_t)n;
            if (copy > sample_cap - saved) copy = sample_cap - saved;
            memcpy(sample + saved, tmp, copy);
            saved += copy;
        }
        total += (size_t)n;
        if (total >= 1024) {
            uart_flush_input(PORT);
            break;
        }
    }
    if (sample_len) *sample_len = saved;
    return total;
}

static bool read_byte(uint8_t *out, uint64_t until)
{
    for (;;) {
        uint64_t now = akl_ms();
        if (now >= until) return false;
        TickType_t ticks = pdMS_TO_TICKS(until - now);
        if (ticks == 0) ticks = 1;
        int n = uart_read_bytes(PORT, out, 1, ticks);
        if (n == 1) return true;
        if (n < 0) return false;
    }
}

static bool read_exact_buf(uint8_t *p, size_t len, uint64_t until, size_t *got)
{
    size_t received = 0;
    while (received < len) {
        uint64_t now = akl_ms();
        if (now >= until) break;
        TickType_t ticks = pdMS_TO_TICKS(until - now);
        if (ticks == 0) ticks = 1;
        int n = uart_read_bytes(PORT, p + received, len - received, ticks);
        if (n > 0) {
            received += (size_t)n;
        } else if (n < 0) {
            break;
        }
    }
    if (got) *got = received;
    return received == len;
}

static bool sync_start_code(uint8_t *raw, size_t cap, size_t *raw_len,
                            uint64_t until, size_t *unexpected_bytes, bool *timed_out)
{
    bool prev_zero = false;
    size_t bad = 0;
    *timed_out = false;

    while (*raw_len < cap) {
        uint8_t b = 0;
        if (!read_byte(&b, until)) {
            *timed_out = true;
            if (unexpected_bytes) *unexpected_bytes = bad;
            return false;
        }
        raw[(*raw_len)++] = b;
        if (prev_zero && b == 0xFF) {
            if (unexpected_bytes) *unexpected_bytes = bad;
            return true;
        }
        if (b == 0x00) {
            prev_zero = true;
        } else {
            prev_zero = false;
            bad++;
        }
    }
    if (unexpected_bytes) *unexpected_bytes = bad;
    return false;
}

static void abort_and_flush(const char *step, bool verbose)
{
    uint8_t leftover[32];
    size_t leftover_saved = 0;
    (void)uart_write_bytes(PORT, ack_frame, sizeof(ack_frame));
    (void)uart_wait_tx_done(PORT, pdMS_TO_TICKS(20));
    vTaskDelay(pdMS_TO_TICKS(10));
    size_t dropped = drain_rx(leftover, sizeof(leftover), &leftover_saved);
    if (verbose && dropped > 0) {
        char hex[128];
        format_hex(leftover, leftover_saved, hex, sizeof(hex));
        ESP_LOGW(TAG, "PN532 [%s] cleanup drained %u RX byte(s): %s",
                 step, (unsigned)dropped, hex);
    }
}

static bool send_wakeup(unsigned attempt, unsigned max_attempts, unsigned settle_ms,
                        bool *saw_echo)
{
    uint8_t stale[32], rx_after[32];
    size_t stale_saved = 0, rx_saved = 0;
    char hex[220];

    if (saw_echo) *saw_echo = false;

    size_t stale_total = drain_rx(stale, sizeof(stale), &stale_saved);
    if (stale_total > 0) {
        format_hex(stale, stale_saved, hex, sizeof(hex));
        ESP_LOGW(TAG, "PN532 [wake-up] attempt %u/%u drained %u stale RX byte(s): %s",
                 attempt, max_attempts, (unsigned)stale_total, hex);
    }

    format_hex(wake_preamble, sizeof(wake_preamble), hex, sizeof(hex));
    ESP_LOGI(TAG, "PN532 [wake-up] attempt %u/%u TX (%uB): %s",
             attempt, max_attempts, (unsigned)sizeof(wake_preamble), hex);

    int written = uart_write_bytes(PORT, wake_preamble, sizeof(wake_preamble));
    esp_err_t tx_err = uart_wait_tx_done(PORT, pdMS_TO_TICKS(50));
    if (written != (int)sizeof(wake_preamble) || tx_err != ESP_OK) {
        ESP_LOGE(TAG, "PN532 [wake-up] attempt %u/%u FAIL: written=%d/%u tx_done=%s",
                 attempt, max_attempts, written, (unsigned)sizeof(wake_preamble),
                 esp_err_to_name(tx_err));
        return false;
    }

    vTaskDelay(pdMS_TO_TICKS(settle_ms));

    size_t rx_total = drain_rx(rx_after, sizeof(rx_after), &rx_saved);
    if (rx_total > 0) {
        format_hex(rx_after, rx_saved, hex, sizeof(hex));
        bool echoed = (rx_saved >= 2 && rx_after[0] == 0x55 && rx_after[1] == 0x55);
        if (saw_echo) *saw_echo = echoed;
        ESP_LOGW(TAG, "PN532 [wake-up] attempt %u/%u RX during %ums settle (%uB): %s%s",
                 attempt, max_attempts, settle_ms, (unsigned)rx_total, hex,
                 echoed ? " (TX->RX echo/loopback suspected!)" : "");
    } else {
        ESP_LOGI(TAG, "PN532 [wake-up] attempt %u/%u sent OK, settled %ums, RX=0B (expected)",
                 attempt, max_attempts, settle_ms);
    }
    return true;
}

static int command_ex(const char *step, uint8_t op, const uint8_t *data, size_t len,
                      uint8_t *out, size_t cap, unsigned timeout_ms,
                      bool prepend_wake, bool verbose, pn532_status_t *out_status)
{
    uint8_t tx_buf[sizeof(wake_preamble) + 262];
    uint8_t ack_raw[32];
    uint8_t resp_raw[272];
    char hex[220];
    pn532_status_t st = PN532_ERR_ARG;

    if (len > 251 || (!out && cap > 0)) {
        if (out_status) *out_status = PN532_ERR_ARG;
        return -1;
    }

    uint8_t stale[32];
    size_t stale_saved = 0;
    size_t stale_total = drain_rx(stale, sizeof(stale), &stale_saved);
    if (verbose && stale_total > 0) {
        format_hex(stale, stale_saved, hex, sizeof(hex));
        ESP_LOGW(TAG, "PN532 [%s] drained %u stale RX byte(s) before TX: %s",
                 step, (unsigned)stale_total, hex);
    }

    size_t tx_off = 0;
    if (prepend_wake) {
        memcpy(tx_buf, wake_preamble, sizeof(wake_preamble));
        tx_off = sizeof(wake_preamble);
    }

    uint8_t *f = tx_buf + tx_off;
    f[0] = 0x00;
    f[1] = 0x00;
    f[2] = 0xFF;
    f[3] = (uint8_t)(len + 2);
    f[4] = (uint8_t)(-f[3]);
    f[5] = 0xD4;
    f[6] = op;
    if (len > 0) memcpy(f + 7, data, len);
    uint8_t sum = (uint8_t)(f[5] + f[6]);
    for (size_t i = 0; i < len; i++) sum = (uint8_t)(sum + data[i]);
    f[7 + len] = (uint8_t)(-sum);
    f[8 + len] = 0x00;
    size_t tx_len = tx_off + len + 9;

    if (verbose) {
        format_hex(tx_buf, tx_len, hex, sizeof(hex));
        ESP_LOGI(TAG, "PN532 [%s] TX (%uB%s): %s",
                 step, (unsigned)tx_len, prepend_wake ? ", with wake preamble" : "", hex);
    }

    uint64_t t0 = akl_ms();
    int written = uart_write_bytes(PORT, tx_buf, tx_len);
    if (written != (int)tx_len) {
        st = PN532_ERR_TX;
        if (verbose) {
            ESP_LOGE(TAG, "PN532 [%s] TX FAIL: written=%d/%u", step, written, (unsigned)tx_len);
        }
        if (out_status) *out_status = st;
        return -1;
    }

    uint64_t end = t0 + timeout_ms;

    size_t ack_len = 0;
    size_t ack_bad = 0;
    bool ack_to = false;
    if (!sync_start_code(ack_raw, sizeof(ack_raw) - 3, &ack_len, end, &ack_bad, &ack_to)) {
        st = ack_to ? PN532_ERR_ACK_TIMEOUT : PN532_ERR_ACK_INVALID;
        if (verbose) {
            format_hex(ack_raw, ack_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] ACK %s after %llums (timeout=%ums), RX (%uB): %s",
                     step, status_name(st), (unsigned long long)(akl_ms() - t0),
                     timeout_ms, (unsigned)ack_len, hex);
        }
        goto invalid;
    }

    size_t got = 0;
    if (!read_exact_buf(ack_raw + ack_len, 2, end, &got)) {
        ack_len += got;
        st = PN532_ERR_ACK_TIMEOUT;
        if (verbose) {
            format_hex(ack_raw, ack_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] ACK code TIMEOUT after %llums (timeout=%ums), RX (%uB): %s",
                     step, (unsigned long long)(akl_ms() - t0), timeout_ms,
                     (unsigned)ack_len, hex);
        }
        goto invalid;
    }
    uint8_t ack_c0 = ack_raw[ack_len];
    uint8_t ack_c1 = ack_raw[ack_len + 1];
    ack_len += 2;

    if (ack_c0 == 0x00 && ack_c1 == 0xFF) {
        uint8_t post = 0;
        if (!read_byte(&post, end)) {
            st = PN532_ERR_ACK_TIMEOUT;
            if (verbose) {
                format_hex(ack_raw, ack_len, hex, sizeof(hex));
                ESP_LOGW(TAG, "PN532 [%s] ACK postamble TIMEOUT after %llums, RX (%uB): %s",
                         step, (unsigned long long)(akl_ms() - t0), (unsigned)ack_len, hex);
            }
            goto invalid;
        }
        ack_raw[ack_len++] = post;
        if (post != 0x00) {
            st = PN532_ERR_ACK_INVALID;
            if (verbose) {
                format_hex(ack_raw, ack_len, hex, sizeof(hex));
                ESP_LOGW(TAG, "PN532 [%s] ACK bad postamble (0x%02X, %llums), RX (%uB): %s",
                         step, post, (unsigned long long)(akl_ms() - t0),
                         (unsigned)ack_len, hex);
            }
            goto invalid;
        }
        if (verbose) {
            format_hex(ack_raw, ack_len, hex, sizeof(hex));
            ESP_LOGI(TAG, "PN532 [%s] ACK OK (%llums, skipped_noise=%u), RX (%uB): %s",
                     step, (unsigned long long)(akl_ms() - t0), (unsigned)ack_bad,
                     (unsigned)ack_len, hex);
        }
    } else if (ack_c0 == 0xFF && ack_c1 == 0x00) {
        uint8_t post = 0;
        if (read_byte(&post, akl_ms() + 10)) ack_raw[ack_len++] = post;
        st = PN532_ERR_ACK_NACK;
        if (verbose) {
            format_hex(ack_raw, ack_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] NACK received (%llums), RX (%uB): %s",
                     step, (unsigned long long)(akl_ms() - t0), (unsigned)ack_len, hex);
        }
        goto invalid;
    } else {
        size_t extra_cap = sizeof(ack_raw) - ack_len;
        if (extra_cap > 0) {
            size_t extra_got = 0;
            (void)read_exact_buf(ack_raw + ack_len, extra_cap, akl_ms() + 15, &extra_got);
            ack_len += extra_got;
        }
        bool echoed_tx = (ack_c0 == f[3] && ack_c1 == f[4]);
        st = PN532_ERR_ACK_INVALID;
        if (verbose) {
            format_hex(ack_raw, ack_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] ACK INVALID (%02X %02X, %llums), RX (%uB): %s%s",
                     step, ack_c0, ack_c1, (unsigned long long)(akl_ms() - t0),
                     (unsigned)ack_len, hex,
                     echoed_tx ? " (looks like TX->RX echo/loopback!)" : "");
        }
        goto invalid;
    }

    size_t resp_len = 0;
    size_t resp_bad = 0;
    bool resp_to = false;
    if (!sync_start_code(resp_raw, 16, &resp_len, end, &resp_bad, &resp_to)) {
        st = resp_to ? PN532_ERR_RESP_TIMEOUT : PN532_ERR_RESP_HEADER;
        if (verbose) {
            format_hex(resp_raw, resp_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] RESP %s after %llums (timeout=%ums), RX (%uB): %s",
                     step, status_name(st), (unsigned long long)(akl_ms() - t0),
                     timeout_ms, (unsigned)resp_len, hex);
        }
        goto invalid;
    }

    got = 0;
    if (!read_exact_buf(resp_raw + resp_len, 2, end, &got)) {
        resp_len += got;
        st = PN532_ERR_RESP_TIMEOUT;
        if (verbose) {
            format_hex(resp_raw, resp_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] RESP len/lcs TIMEOUT after %llums, RX (%uB): %s",
                     step, (unsigned long long)(akl_ms() - t0), (unsigned)resp_len, hex);
        }
        goto invalid;
    }
    uint8_t frame_len = resp_raw[resp_len];
    uint8_t frame_lcs = resp_raw[resp_len + 1];
    resp_len += 2;

    if (frame_len == 0x01 && frame_lcs == 0xFF) {
        got = 0;
        (void)read_exact_buf(resp_raw + resp_len, 3, end, &got);
        uint8_t err_code = got >= 1 ? resp_raw[resp_len] : 0;
        resp_len += got;
        st = PN532_ERR_RESP_PN532_ERR;
        if (verbose) {
            format_hex(resp_raw, resp_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] PN532 ERROR FRAME (code=0x%02X, %llums), RX (%uB): %s",
                     step, err_code, (unsigned long long)(akl_ms() - t0),
                     (unsigned)resp_len, hex);
        }
        goto invalid;
    }

    if ((uint8_t)(frame_len + frame_lcs) != 0 || frame_len < 2 ||
        resp_len + (size_t)frame_len + 2 > sizeof(resp_raw)) {
        st = PN532_ERR_RESP_HEADER;
        if (verbose) {
            format_hex(resp_raw, resp_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] RESP BAD HEADER (LEN=0x%02X LCS=0x%02X), RX (%uB): %s",
                     step, frame_len, frame_lcs, (unsigned)resp_len, hex);
        }
        goto invalid;
    }

    size_t body_off = resp_len;
    size_t body_need = (size_t)frame_len + 2;
    got = 0;
    if (!read_exact_buf(resp_raw + body_off, body_need, end, &got)) {
        resp_len += got;
        st = PN532_ERR_RESP_TIMEOUT;
        if (verbose) {
            format_hex(resp_raw, resp_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] RESP body TIMEOUT (%u/%uB after %llums), RX (%uB): %s",
                     step, (unsigned)got, (unsigned)body_need,
                     (unsigned long long)(akl_ms() - t0), (unsigned)resp_len, hex);
        }
        goto invalid;
    }
    resp_len += got;

    const uint8_t *body = resp_raw + body_off;
    uint8_t dcs_sum = 0;
    for (size_t i = 0; i <= frame_len; i++) dcs_sum = (uint8_t)(dcs_sum + body[i]);

    if (dcs_sum != 0) {
        st = PN532_ERR_RESP_CHECKSUM;
        if (verbose) {
            format_hex(resp_raw, resp_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] RESP BAD CHECKSUM (sum=0x%02X), RX (%uB): %s",
                     step, dcs_sum, (unsigned)resp_len, hex);
        }
        goto invalid;
    }

    if (body[0] != 0xD5 || body[1] != (uint8_t)(op + 1) || body[frame_len + 1] != 0x00) {
        st = PN532_ERR_RESP_FRAME;
        if (verbose) {
            format_hex(resp_raw, resp_len, hex, sizeof(hex));
            ESP_LOGW(TAG, "PN532 [%s] RESP MISMATCH (TFI=0x%02X CMD=0x%02X expect 0xD5/0x%02X POST=0x%02X), RX (%uB): %s",
                     step, body[0], body[1], (unsigned)(uint8_t)(op + 1),
                     body[frame_len + 1], (unsigned)resp_len, hex);
        }
        goto invalid;
    }

    size_t payload_len = (size_t)frame_len - 2;
    if (payload_len > cap) {
        st = PN532_ERR_RESP_OVERFLOW;
        if (verbose) {
            ESP_LOGW(TAG, "PN532 [%s] RESP OVERFLOW (payload=%uB > cap=%uB)",
                     step, (unsigned)payload_len, (unsigned)cap);
        }
        goto invalid;
    }

    if (payload_len > 0) memcpy(out, body + 2, payload_len);
    if (verbose) {
        format_hex(resp_raw, resp_len, hex, sizeof(hex));
        ESP_LOGI(TAG, "PN532 [%s] RESP OK (%llums, payload=%uB), RX (%uB): %s",
                 step, (unsigned long long)(akl_ms() - t0), (unsigned)payload_len,
                 (unsigned)resp_len, hex);
    }
    if (out_status) *out_status = PN532_OK;
    return (int)payload_len;

invalid:
    abort_and_flush(step, verbose);
    if (out_status) *out_status = st;
    return -1;
}

static int exchange(const uint8_t *apdu, size_t len, uint8_t *out, size_t cap)
{
    uint8_t request[251] = {1}, result[253];
    char hex[220];
    pn532_status_t st = PN532_OK;
    if (len > 250) return -1;
    format_hex(apdu, len, hex, sizeof(hex));
    ESP_LOGI(TAG, "PN532 APDU TX (%uB, CLA=%02X INS=%02X): %s",
             (unsigned)len, len > 0 ? apdu[0] : 0u, len > 1 ? apdu[1] : 0u, hex);
    memcpy(request + 1, apdu, len);
    int n = command_ex("InDataExchange", 0x40, request, len + 1, result, sizeof(result),
                       900, false, false, &st);
    if (n < 1) {
        ESP_LOGW(TAG, "PN532 APDU RX FAIL (hsu=%s, n=%d)", status_name(st), n);
        return -1;
    }
    if (result[0] != 0) {
        ESP_LOGW(TAG, "PN532 APDU RX PN532_ERR (rf_status=0x%02X, n=%d)", result[0], n);
        return -1;
    }
    size_t apdu_len = (size_t)(n - 1);
    if (apdu_len > cap) {
        ESP_LOGW(TAG, "PN532 APDU RX OVERFLOW (%uB > cap=%uB)", (unsigned)apdu_len, (unsigned)cap);
        return -1;
    }
    format_hex(result + 1, apdu_len, hex, sizeof(hex));
    if (apdu_len >= 2) {
        ESP_LOGI(TAG, "PN532 APDU RX OK (%uB, SW=%02X%02X): %s",
                 (unsigned)apdu_len, result[apdu_len - 1], result[apdu_len], hex);
    } else {
        ESP_LOGI(TAG, "PN532 APDU RX OK (%uB): %s", (unsigned)apdu_len, hex);
    }
    memcpy(out, result + 1, apdu_len);
    return (int)apdu_len;
}

void pn532_start(void)
{
    online = false;
    present = false;

    if (board_pins_conflict(CONFIG_AKL2_CAN_TX, CONFIG_AKL2_CAN_RX, (1ULL << TX) | (1ULL << RX))) {
        ESP_LOGE(TAG, "PN532 HSU init aborted: pin conflict (UART1 TX=GPIO%d RX=GPIO%d, CAN TX=%d RX=%d)",
                 TX, RX, CONFIG_AKL2_CAN_TX, CONFIG_AKL2_CAN_RX);
        return;
    }

    const uart_config_t cfg = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    esp_err_t err = uart_driver_install(PORT, 512, 0, 0, NULL, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "PN532 uart_driver_install(UART%d) failed: %s", PORT, esp_err_to_name(err));
        return;
    }
    err = uart_param_config(PORT, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "PN532 uart_param_config(UART%d) failed: %s", PORT, esp_err_to_name(err));
        return;
    }
    err = uart_set_pin(PORT, TX, RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "PN532 uart_set_pin(TX=GPIO%d RX=GPIO%d) failed: %s", TX, RX, esp_err_to_name(err));
        return;
    }

    ESP_LOGI(TAG, "PN532 HSU init start (UART%d TX=GPIO%d RX=GPIO%d 115200 8N1)", PORT, TX, RX);

    vTaskDelay(pdMS_TO_TICKS(30));
    uint8_t boot_rx[32];
    size_t boot_rx_saved = 0;
    size_t boot_rx_total = drain_rx(boot_rx, sizeof(boot_rx), &boot_rx_saved);
    if (boot_rx_total > 0) {
        char hex[128];
        format_hex(boot_rx, boot_rx_saved, hex, sizeof(hex));
        ESP_LOGW(TAG, "PN532 startup drained %u RX byte(s) before wake-up: %s",
                 (unsigned)boot_rx_total, hex);
    }

    static const uint8_t sam[] = {0x01, 0x14, 0x00};
    static const uint8_t retries[] = {0x05, 0xFF, 0x01, 0x02};
    uint8_t r[16];
    pn532_status_t st = PN532_OK;

    bool wake_tx_ok = false;
    bool wake_echo = false;
    bool sam_ok = false;
    pn532_status_t sam_last_st = PN532_ERR_ACK_TIMEOUT;

    for (unsigned attempt = 1; attempt <= PN532_INIT_WAKE_RETRIES; attempt++) {
        if (attempt > 1) {
            vTaskDelay(pdMS_TO_TICKS(40));
        }

        bool contiguous_burst = (attempt == PN532_INIT_WAKE_RETRIES);
        if (!contiguous_burst) {
            unsigned settle_ms = (attempt == 1) ? 30u : 50u;
            bool echo_now = false;
            if (!send_wakeup(attempt, PN532_INIT_WAKE_RETRIES, settle_ms, &echo_now)) {
                continue;
            }
            wake_tx_ok = true;
            if (echo_now) wake_echo = true;
        } else {
            ESP_LOGI(TAG, "PN532 [wake-up] attempt %u/%u using contiguous wake-up + SAMConfiguration burst",
                     attempt, (unsigned)PN532_INIT_WAKE_RETRIES);
            wake_tx_ok = true;
        }

        int n = command_ex("SAMConfiguration", 0x14, sam, sizeof(sam), r, sizeof(r),
                           PN532_INIT_TIMEOUT_MS, contiguous_burst, true, &st);
        sam_last_st = (n == 0) ? PN532_OK : (st == PN532_OK ? PN532_ERR_RESP_FRAME : st);
        if (n == 0) {
            sam_ok = true;
            ESP_LOGI(TAG, "PN532 [SAMConfiguration] attempt %u/%u OK",
                     attempt, (unsigned)PN532_INIT_WAKE_RETRIES);
            break;
        }
        ESP_LOGW(TAG, "PN532 [SAMConfiguration] attempt %u/%u FAIL (%s, n=%d)",
                 attempt, (unsigned)PN532_INIT_WAKE_RETRIES, status_name(sam_last_st), n);
    }

    ESP_LOGI(TAG, "PN532 step 1/4 [wake-up]: %s (tx=%s, echo=%s)",
             (wake_tx_ok && sam_ok) ? "PASS" : (wake_tx_ok ? "SENT_NO_CONFIRM" : "FAIL"),
             wake_tx_ok ? "ok" : "err", wake_echo ? "yes" : "no");
    ESP_LOGI(TAG, "PN532 step 2/4 [SAMConfiguration 0x14]: %s (%s)",
             sam_ok ? "PASS" : "FAIL", status_name(sam_last_st));

    bool fw_ok = false;
    pn532_status_t fw_last_st = PN532_ERR_ACK_TIMEOUT;
    uint8_t fw[4] = {0};
    unsigned fw_tries = sam_ok ? PN532_INIT_CMD_RETRIES : 1u;
    unsigned fw_timeout = sam_ok ? PN532_INIT_TIMEOUT_MS : PN532_PROBE_TIMEOUT_MS;

    for (unsigned attempt = 1; attempt <= fw_tries; attempt++) {
        if (attempt > 1) vTaskDelay(pdMS_TO_TICKS(30));
        int n = command_ex("GetFirmwareVersion", 0x02, NULL, 0, r, sizeof(r),
                           fw_timeout, false, true, &st);
        if (n == 4 && r[0] == 0x32) {
            fw_last_st = PN532_OK;
            memcpy(fw, r, 4);
            fw_ok = true;
            ESP_LOGI(TAG, "PN532 [GetFirmwareVersion] attempt %u/%u OK: IC=0x%02X Ver=%u.%u Support=0x%02X",
                     attempt, fw_tries, fw[0], fw[1], fw[2], fw[3]);
            break;
        }
        fw_last_st = (st == PN532_OK) ? PN532_ERR_RESP_FRAME : st;
        ESP_LOGW(TAG, "PN532 [GetFirmwareVersion] attempt %u/%u FAIL (%s, n=%d, ic=0x%02X)",
                 attempt, fw_tries, status_name(fw_last_st), n, n > 0 ? r[0] : 0u);
    }
    if (fw_ok) {
        ESP_LOGI(TAG, "PN532 step 3/4 [GetFirmwareVersion 0x02]: PASS (IC=0x%02X Ver=%u.%u Support=0x%02X)",
                 fw[0], fw[1], fw[2], fw[3]);
    } else {
        ESP_LOGI(TAG, "PN532 step 3/4 [GetFirmwareVersion 0x02]: FAIL (%s)", status_name(fw_last_st));
    }

    bool rf_ok = false;
    pn532_status_t rf_last_st = PN532_ERR_ACK_TIMEOUT;
    unsigned rf_tries = (sam_ok && fw_ok) ? PN532_INIT_CMD_RETRIES : 1u;
    unsigned rf_timeout = (sam_ok && fw_ok) ? PN532_INIT_TIMEOUT_MS : PN532_PROBE_TIMEOUT_MS;

    for (unsigned attempt = 1; attempt <= rf_tries; attempt++) {
        if (attempt > 1) vTaskDelay(pdMS_TO_TICKS(30));
        int n = command_ex("RFConfiguration", 0x32, retries, sizeof(retries), r, sizeof(r),
                           rf_timeout, false, true, &st);
        rf_last_st = (n == 0) ? PN532_OK : (st == PN532_OK ? PN532_ERR_RESP_FRAME : st);
        if (n == 0) {
            rf_ok = true;
            ESP_LOGI(TAG, "PN532 [RFConfiguration] attempt %u/%u OK", attempt, rf_tries);
            break;
        }
        ESP_LOGW(TAG, "PN532 [RFConfiguration] attempt %u/%u FAIL (%s, n=%d)",
                 attempt, rf_tries, status_name(rf_last_st), n);
    }
    ESP_LOGI(TAG, "PN532 step 4/4 [RFConfiguration 0x32]: %s (%s)",
             rf_ok ? "PASS" : "FAIL", status_name(rf_last_st));

    online = wake_tx_ok && sam_ok && fw_ok && rf_ok;
    ESP_LOGI(TAG, "PN532 init summary: wake-up=%s SAMConfiguration=%s GetFirmwareVersion=%s RFConfiguration=%s",
             (wake_tx_ok && sam_ok) ? "PASS" : "FAIL",
             sam_ok ? "PASS" : "FAIL",
             fw_ok ? "PASS" : "FAIL",
             rf_ok ? "PASS" : "FAIL");
    ESP_LOGI(TAG, "PN532 HSU %s", online ? "ready" : "absent");
}

void pn532_poll(void)
{
    if (!online || akl_ms() < next_probe) return;
    uint8_t out[64], scan[] = {1, 0}, test = 6;
    pn532_status_t st = PN532_OK;
    if (present) {
        int n = command_ex("Diagnose", 0x00, &test, 1, out, sizeof(out), 180, false, false, &st);
        if (n != 1 || out[0] != 0) {
            ESP_LOGI(TAG, "PN532 RF target removed (Diagnose n=%d hsu=%s rf_st=0x%02X)",
                     n, status_name(st), n >= 1 ? out[0] : 0xFFu);
            reader_removed();
            present = false;
        }
    } else {
        int n = command_ex("InListPassiveTarget", 0x4a, scan, sizeof(scan), out, sizeof(out),
                           250, false, false, &st);
        if (n < 0) {
            uint64_t now = akl_ms();
            if (now >= next_poll_err_log) {
                ESP_LOGW(TAG, "PN532 poll InListPassiveTarget failed (%s)", status_name(st));
                next_poll_err_log = now + 2000;
            }
        } else if (n >= 1 && out[0] > 0) {
            char hex[220];
            format_hex(out, (size_t)n, hex, sizeof(hex));
            if (n >= 6) {
                ESP_LOGI(TAG, "PN532 RF target: NbTg=%u Tg=%u ATQA=%02X%02X SAK=0x%02X (ISO-DEP=%s) raw(%dB): %s",
                         out[0], out[1], out[2], out[3], out[4],
                         (out[4] & 0x20) ? "yes" : "no", n, hex);
            } else {
                ESP_LOGW(TAG, "PN532 RF target short (%dB): %s", n, hex);
            }
            if (n >= 6 && out[0] == 1 && out[1] == 1 && (out[4] & 0x20)) {
                present = true;
                reader_present(exchange);
            } else {
                ESP_LOGW(TAG, "PN532 RF target ignored (expect NbTg=1 Tg=1 SAK&0x20)");
            }
        }
    }
    next_probe = akl_ms() + 180;
}
