#include "lcd_display.h"
#include "board_pins.h"
#include "protocol.h"

#include <stdint.h>
#include <string.h>
#include "sdkconfig.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_attr.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7735.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/* Kconfig chỉ sinh macro cho bool=y. */
#ifndef CONFIG_AUTOKEY_LCD_SWAP_XY
#define CONFIG_AUTOKEY_LCD_SWAP_XY 0
#endif
#ifndef CONFIG_AUTOKEY_LCD_MIRROR_X
#define CONFIG_AUTOKEY_LCD_MIRROR_X 0
#endif
#ifndef CONFIG_AUTOKEY_LCD_MIRROR_Y
#define CONFIG_AUTOKEY_LCD_MIRROR_Y 0
#endif
#ifndef CONFIG_AUTOKEY_LCD_INVERT_COLOR
#define CONFIG_AUTOKEY_LCD_INVERT_COLOR 0
#endif

#if CONFIG_AUTOKEY_LCD_SWAP_XY
#define LCD_WIDTH 160u
#define LCD_HEIGHT 128u
#else
#define LCD_WIDTH 128u
#define LCD_HEIGHT 160u
#endif

/* Một strip 8 hàng RGB565: 128*8*2 = 2048 byte ở chế độ portrait. */
#define LCD_TILE_ROWS 8u
#define LCD_PIXEL_BYTES 2u
#define LCD_TILE_BYTES (LCD_WIDTH * LCD_TILE_ROWS * LCD_PIXEL_BYTES)
#define LCD_TRANSFER_TIMEOUT_MS 250u
#define GLYPH_WIDTH 5u
#define GLYPH_HEIGHT 7u
#define GLYPH_ADVANCE 6u
#define PASSKEY_SCALE 3u
#define PASSKEY_Y (LCD_HEIGHT == 160u ? 96u : 84u)

#define COLOR_BLACK 0x0000u
#define COLOR_WHITE 0xffffu
#define COLOR_CYAN 0x07ffu
#define COLOR_YELLOW 0xffe0u
#define COLOR_RED 0xf800u
#define COLOR_GREEN 0x07e0u
#define COLOR_BLUE 0x001fu

typedef struct {
    char character;
    uint8_t rows[GLYPH_HEIGHT]; /* Bit 4 là pixel bên trái, bit 0 bên phải. */
} glyph_t;

/* Font bitmap nhỏ tự mô tả, không cần LVGL hoặc framebuffer toàn màn hình. */
static const glyph_t glyphs[] = {
    {'A', {14,17,17,31,17,17,17}}, {'B', {30,17,17,30,17,17,30}},
    {'C', {14,17,16,16,16,17,14}}, {'D', {30,17,17,17,17,17,30}},
    {'E', {31,16,16,30,16,16,31}}, {'F', {31,16,16,30,16,16,16}},
    {'G', {14,17,16,23,17,17,14}}, {'H', {17,17,17,31,17,17,17}},
    {'I', {14,4,4,4,4,4,14}},     {'J', {7,2,2,2,2,18,12}},
    {'K', {17,18,20,24,20,18,17}}, {'L', {16,16,16,16,16,16,31}},
    {'M', {17,27,21,21,17,17,17}}, {'N', {17,25,21,19,17,17,17}},
    {'O', {14,17,17,17,17,17,14}}, {'P', {30,17,17,30,16,16,16}},
    {'Q', {14,17,17,17,21,18,13}}, {'R', {30,17,17,30,20,18,17}},
    {'S', {15,16,16,14,1,1,30}},   {'T', {31,4,4,4,4,4,4}},
    {'U', {17,17,17,17,17,17,14}}, {'V', {17,17,17,17,17,10,4}},
    {'W', {17,17,17,21,21,21,10}}, {'X', {17,17,10,4,10,17,17}},
    {'Y', {17,17,10,4,4,4,4}},     {'Z', {31,1,2,4,8,16,31}},
    {'0', {14,17,19,21,25,17,14}}, {'1', {4,12,4,4,4,4,14}},
    {'2', {14,17,1,2,4,8,31}},     {'3', {30,1,1,14,1,1,30}},
    {'4', {2,6,10,18,31,2,2}},     {'5', {31,16,16,30,1,1,30}},
    {'6', {14,16,16,30,17,17,14}}, {'7', {31,1,2,4,8,8,8}},
    {'8', {14,17,17,14,17,17,14}}, {'9', {14,17,17,15,1,1,14}},
    {':', {0,4,4,0,4,4,0}},       {'-', {0,0,0,31,0,0,0}},
    {'_', {0,0,0,0,0,0,31}},      {'.', {0,0,0,0,0,4,4}},
    {'/', {1,2,2,4,8,8,16}},      {'!', {4,4,4,4,4,0,4}},
    {'?', {14,17,1,2,4,0,4}},     {'<', {1,2,4,8,4,2,1}},
    {'>', {16,8,4,2,4,8,16}},     {'%', {17,2,4,4,8,16,17}},
    {'=', {0,0,31,0,31,0,0}},     {'(', {2,4,8,8,8,4,2}},
    {')', {8,4,2,2,2,4,8}},
    {' ', {0,0,0,0,0,0,0}}
};

static const char *TAG = "AKL_LCD";
static esp_lcd_panel_handle_t panel;
static esp_lcd_panel_io_handle_t panel_io;
static SemaphoreHandle_t transfer_done;
static uint8_t *tile;
static bool bus_owned;
static bool initialized;
static bool failed;

static bool IRAM_ATTR color_transfer_done(esp_lcd_panel_io_handle_t io,
                                esp_lcd_panel_io_event_data_t *event, void *context)
{
    (void)io; (void)event;
    BaseType_t higher_priority_woken = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)context, &higher_priority_woken);
    return higher_priority_woken == pdTRUE;
}

static void fail_display(esp_err_t error)
{
    failed = true;
    initialized = false;
    /* Không gọi API chờ SPI khi DMA có thể vẫn đang giữ tile. Giữ LCD trong reset. */
    (void)gpio_set_level(AK_LCD_RST_GPIO, 0);
    ESP_LOGE(TAG, "LCD unavailable, reset asserted, error=%s", esp_err_to_name(error));
}

static bool glyph_pixel(char c, unsigned x, unsigned y)
{
    if (x >= GLYPH_WIDTH || y >= GLYPH_HEIGHT) return false;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    const glyph_t *glyph = NULL;
    for (unsigned i = 0; i < sizeof(glyphs) / sizeof(glyphs[0]); ++i) {
        if (glyphs[i].character == c) { glyph = &glyphs[i]; break; }
    }
    if (!glyph) {
        /* Ký tự ngoài ASCII hiện ?; không đọc vượt bảng font. */
        for (unsigned i = 0; i < sizeof(glyphs) / sizeof(glyphs[0]); ++i)
            if (glyphs[i].character == '?') { glyph = &glyphs[i]; break; }
    }
    return glyph && (glyph->rows[y] & (1u << (GLYPH_WIDTH - 1u - x))) != 0;
}

static bool text_pixel(const char *text, unsigned max_chars, unsigned x, unsigned y,
                       unsigned origin_x, unsigned origin_y, unsigned scale)
{
    if (x < origin_x || y < origin_y || y >= origin_y + GLYPH_HEIGHT * scale)
        return false;
    unsigned relative_x = (x - origin_x) / scale;
    unsigned column = relative_x / GLYPH_ADVANCE;
    if (column >= max_chars || relative_x % GLYPH_ADVANCE >= GLYPH_WIDTH) return false;
    for (unsigned i = 0; i <= column; ++i) if (text[i] == '\0') return false;
    return glyph_pixel(text[column], relative_x % GLYPH_ADVANCE,
                        (y - origin_y) / scale);
}

static uint16_t pixel_color(const lcd_view_t *view, unsigned x, unsigned y)
{
    if (!view) return COLOR_BLACK;
    uint16_t color = COLOR_BLACK;
    if (view->test_pattern) {
        color = x < LCD_WIDTH / 3u ? COLOR_RED :
                (x < (LCD_WIDTH * 2u) / 3u ? COLOR_GREEN : COLOR_BLUE);
        if (x == 0 || y == 0 || x == LCD_WIDTH - 1u || y == LCD_HEIGHT - 1u)
            color = COLOR_WHITE;
    }
    for (unsigned line = 0; line < LCD_VIEW_LINES; ++line) {
        if (text_pixel(view->lines[line], LCD_TEXT_COLUMNS, x, y,
                       1u, 4u + line * 12u, 1u))
            return line == 0 ? COLOR_CYAN : COLOR_WHITE;
    }
    if (view->show_passkey && text_pixel(view->passkey, 6u, x, y,
            (LCD_WIDTH - 6u * GLYPH_ADVANCE * PASSKEY_SCALE) / 2u,
            PASSKEY_Y, PASSKEY_SCALE)) return COLOR_YELLOW;
    if (text_pixel("AUTOKEY LITE", sizeof("AUTOKEY LITE") - 1u, x, y,
                   1u, LCD_HEIGHT - 12u, 1u)) return COLOR_CYAN;
    return color;
}

static bool view_valid(const lcd_view_t *view)
{
    if (!view || !view->show_passkey) return true;
    if (view->passkey[6] != '\0') return false;
    for (unsigned i = 0; i < 6; ++i)
        if (view->passkey[i] < '0' || view->passkey[i] > '9') return false;
    return true;
}

static bool render_frame(const lcd_view_t *view)
{
    if (!initialized || failed || !tile) return false;
    if (!view_valid(view)) { fail_display(ESP_ERR_INVALID_ARG); return false; }
    for (unsigned y = 0; y < LCD_HEIGHT; y += LCD_TILE_ROWS) {
        for (unsigned row = 0; row < LCD_TILE_ROWS; ++row) {
            for (unsigned x = 0; x < LCD_WIDTH; ++x) {
                uint16_t color = pixel_color(view, x, y + row);
                unsigned offset = (row * LCD_WIDTH + x) * LCD_PIXEL_BYTES;
                /* ST7735 nhận byte cao RGB565 trước, không phụ thuộc endian CPU. */
                tile[offset] = (uint8_t)(color >> 8);
                tile[offset + 1] = (uint8_t)color;
            }
        }
        /* Chỉ có một color transfer: ISR cũ không được xác nhận strip mới. */
        (void)xSemaphoreTake(transfer_done, 0);
        esp_err_t error = esp_lcd_panel_draw_bitmap(panel, 0, (int)y,
                            LCD_WIDTH, (int)(y + LCD_TILE_ROWS), tile);
        if (error != ESP_OK) { fail_display(error); return false; }
        if (xSemaphoreTake(transfer_done, pdMS_TO_TICKS(LCD_TRANSFER_TIMEOUT_MS)) != pdTRUE) {
            /* Driver vendor chưa truyền return của tx_color; timeout vẫn bắt lỗi này. */
            fail_display(ESP_ERR_TIMEOUT);
            return false;
        }
    }
    protocol_zeroize(tile, LCD_TILE_BYTES);
    return true;
}

bool lcd_display_ready(void)
{
    return initialized && !failed;
}

bool lcd_display_render(const lcd_view_t *view)
{
    if (!view) return false;
    return render_frame(view);
}

bool lcd_display_blank(void)
{
    return render_frame(NULL);
}

bool lcd_display_init(void)
{
    if (failed) return false; /* Lỗi DMA cần reboot, không tự dùng lại buffer chưa chắc đã rảnh. */
    if (initialized) return true;
    esp_err_t error = ESP_OK;
    transfer_done = xSemaphoreCreateBinary();
    tile = heap_caps_malloc(LCD_TILE_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!transfer_done || !tile) { error = ESP_ERR_NO_MEM; goto init_error; }

    spi_bus_config_t bus = {
        .mosi_io_num = AK_LCD_MOSI_GPIO,
        .miso_io_num = -1,
        .sclk_io_num = AK_LCD_SCLK_GPIO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_TILE_BYTES
    };
    error = spi_bus_initialize(AK_LCD_SPI_HOST, &bus, SPI_DMA_CH_AUTO);
    if (error != ESP_OK) goto init_error;
    bus_owned = true;
    esp_lcd_panel_io_spi_config_t io = {
        .cs_gpio_num = AK_LCD_CS_GPIO,
        .dc_gpio_num = AK_LCD_DC_GPIO,
        .spi_mode = 0,
        .pclk_hz = CONFIG_AUTOKEY_LCD_CLOCK_HZ,
        .trans_queue_depth = 1,
        .on_color_trans_done = color_transfer_done,
        .user_ctx = transfer_done,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8
    };
    error = esp_lcd_new_panel_io_spi(AK_LCD_SPI_HOST, &io, &panel_io);
    if (error != ESP_OK) goto init_error;
    esp_lcd_panel_dev_config_t configuration = {
        .reset_gpio_num = AK_LCD_RST_GPIO,
#if CONFIG_AUTOKEY_LCD_COLOR_BGR
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
#else
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
#endif
        .bits_per_pixel = 16
    };
    error = esp_lcd_new_panel_st7735(panel_io, &configuration, &panel);
    if (error != ESP_OK) goto init_error;
    error = esp_lcd_panel_reset(panel);
    if (error != ESP_OK) goto init_error;
    error = esp_lcd_panel_init(panel);
    if (error != ESP_OK) goto init_error;
    error = esp_lcd_panel_disp_on_off(panel, false);
    if (error != ESP_OK) goto init_error;
    error = esp_lcd_panel_swap_xy(panel, CONFIG_AUTOKEY_LCD_SWAP_XY);
    if (error != ESP_OK) goto init_error;
    error = esp_lcd_panel_mirror(panel, CONFIG_AUTOKEY_LCD_MIRROR_X, CONFIG_AUTOKEY_LCD_MIRROR_Y);
    if (error != ESP_OK) goto init_error;
    error = esp_lcd_panel_set_gap(panel, CONFIG_AUTOKEY_LCD_X_GAP, CONFIG_AUTOKEY_LCD_Y_GAP);
    if (error != ESP_OK) goto init_error;
    error = esp_lcd_panel_invert_color(panel, CONFIG_AUTOKEY_LCD_INVERT_COLOR);
    if (error != ESP_OK) goto init_error;
    initialized = true;
    if (!lcd_display_blank()) return false;
    error = esp_lcd_panel_disp_on_off(panel, true);
    if (error != ESP_OK) { fail_display(error); return false; }
    ESP_LOGI(TAG, "ST7735S SPI configured %ux%u; hardware verification pending",
             LCD_WIDTH, LCD_HEIGHT);
    return true;

init_error:
    /* Chưa enqueue color DMA trong nhánh này, có thể giải phóng an toàn. */
    if (panel) { (void)esp_lcd_panel_del(panel); panel = NULL; }
    if (panel_io) { (void)esp_lcd_panel_io_del(panel_io); panel_io = NULL; }
    if (bus_owned) { (void)spi_bus_free(AK_LCD_SPI_HOST); bus_owned = false; }
    if (tile) { heap_caps_free(tile); tile = NULL; }
    if (transfer_done) { vSemaphoreDelete(transfer_done); transfer_done = NULL; }
    failed = true;
    initialized = false;
    ESP_LOGE(TAG, "LCD init rejected, error=%s", esp_err_to_name(error));
    return false;
}
