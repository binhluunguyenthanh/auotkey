#ifndef AUTOKEY_BOARD_PINS_H
#define AUTOKEY_BOARD_PINS_H

#include <stdbool.h>
#include <stdint.h>

/* Mapping do người dùng chốt; không đổi theo lựa chọn geometry của LCD. */
#define AK_LCD_CS_GPIO 10
#define AK_LCD_DC_GPIO 9
#define AK_LCD_RST_GPIO 8
#define AK_LCD_MOSI_GPIO 11
#define AK_LCD_SCLK_GPIO 12
#define AK_BUTTON_GPIO 4
#define AK_LCD_SPI_HOST SPI2_HOST

#define AK_BOARD_USED_GPIO_MASK ((UINT64_C(1) << AK_LCD_CS_GPIO) | \
    (UINT64_C(1) << AK_LCD_DC_GPIO) | (UINT64_C(1) << AK_LCD_RST_GPIO) | \
    (UINT64_C(1) << AK_LCD_MOSI_GPIO) | (UINT64_C(1) << AK_LCD_SCLK_GPIO) | \
    (UINT64_C(1) << AK_BUTTON_GPIO))

/* -1 nghĩa CAN chưa chốt; đây chỉ là kiểm tra reservation, không cấu hình CAN. */
static inline bool board_pins_conflict(int can_tx, int can_rx, uint64_t reserved)
{
    if (can_tx < -1 || can_tx > 48 || can_rx < -1 || can_rx > 48) return true;
    if ((can_tx >= 22 && can_tx <= 25) || (can_rx >= 22 && can_rx <= 25)) return true;
    if (can_tx >= 0 && (AK_BOARD_USED_GPIO_MASK & (UINT64_C(1) << can_tx))) return true;
    if (can_rx >= 0 && (AK_BOARD_USED_GPIO_MASK & (UINT64_C(1) << can_rx))) return true;
    if (can_tx >= 0 && can_tx == can_rx) return true;
    uint64_t assigned = AK_BOARD_USED_GPIO_MASK;
    if (can_tx >= 0) assigned |= UINT64_C(1) << can_tx;
    if (can_rx >= 0) assigned |= UINT64_C(1) << can_rx;
    return (reserved & assigned) != 0;
}

#endif
