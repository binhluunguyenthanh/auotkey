#ifndef AUTOKEY_LCD_DISPLAY_H
#define AUTOKEY_LCD_DISPLAY_H

#include <stdbool.h>

/* Font 5x7 + một cột cách: 128 / 6 = 21 ký tự mỗi dòng, thêm NUL. */
#define LCD_VIEW_LINES 6u
#define LCD_TEXT_COLUMNS 21u
#define LCD_TEXT_CAPACITY (LCD_TEXT_COLUMNS + 1u)

typedef struct {
    char lines[LCD_VIEW_LINES][LCD_TEXT_CAPACITY];
    bool show_passkey;
    char passkey[7]; /* Sáu chữ số và NUL; chỉ dành màn hình. */
    bool test_pattern;
} lcd_view_t;

/*
 * Chỉ display_task gọi các API này. Render chờ SPI/DMA xong, không gọi từ
 * BLE callback hoặc access_task. ACK là giao dịch SPI xong, không phải đo quang học.
 */
bool lcd_display_init(void);
bool lcd_display_render(const lcd_view_t *view);
bool lcd_display_blank(void);
bool lcd_display_ready(void);

#endif
