set(shared "${CMAKE_CURRENT_LIST_DIR}/../../shared")
idf_component_register(SRCS "board.c" "radio.c" "bus.c" "reader.c" "pn532.c" "${shared}/src/lcd_display.c" "${shared}/src/protocol.c"
    INCLUDE_DIRS "." "${shared}/include"
    PRIV_REQUIRES espressif__quickjs-ng waveshare__esp_lcd_st7735 esp_lcd esp_driver_spi esp_driver_gpio
                  esp_driver_uart driver bt nvs_flash mbedtls esp_timer esp_hw_support bootloader_support
    EMBED_TXTFILES "engine.js")
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
idf_component_get_property(bt_lib bt COMPONENT_LIB)
target_compile_definitions(${bt_lib} PRIVATE MYNEWT_VAL_BLE_ATT_SVR_QUEUED_WRITE=0 MYNEWT_VAL_BLE_ATT_SVR_WRITE_NO_RSP=0)
idf_component_get_property(qjs_lib espressif__quickjs-ng COMPONENT_LIB)
target_compile_options(${qjs_lib} PRIVATE -fno-strict-aliasing)
