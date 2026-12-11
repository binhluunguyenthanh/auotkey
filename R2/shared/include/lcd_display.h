#ifndef AUTOKEY_LCD_DISPLAY_H
#define AUTOKEY_LCD_DISPLAY_H

#include <stdbool.h>

#define LCD_VIEW_LINES 6u
#define LCD_TEXT_COLUMNS 21u
#define LCD_TEXT_CAPACITY (LCD_TEXT_COLUMNS + 1u)

typedef struct {
    char lines[LCD_VIEW_LINES][LCD_TEXT_CAPACITY];
    bool show_passkey;
    char passkey[7];
    bool test_pattern;
} lcd_view_t;

bool lcd_display_init(void);
bool lcd_display_render(const lcd_view_t *view);
bool lcd_display_blank(void);
bool lcd_display_ready(void);

#endif
