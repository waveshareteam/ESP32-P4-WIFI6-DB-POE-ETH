idf_component_get_property(board_pack_dir waveshare__waveshare_boards COMPONENT_DIR)

set(SRCS "")
list(APPEND SRCS
    "src/board_camera.c"
    "src/board_codec.c"
    "src/board_audio.c"
    "src/board_display.c"
    "src/board_ethernet.c"
    "src/board_storage.c"
    "src/board_wifi.c"
)

set(INCLUDE_DIRS "include")

idf_component_register(
    SRCS ${SRCS}
    INCLUDE_DIRS ${INCLUDE_DIRS}
    PRIV_INCLUDE_DIRS "${board_pack_dir}/boards/esp32_p4_wifi6_db_poe_eth"
    REQUIRES
        esp_board_manager
        esp_driver_gpio
        esp_driver_i2s
        esp_lcd
        esp_lcd_touch
        esp_lvgl_adapter
        esp_netif
    PRIV_REQUIRES
        esp_driver_i2c
        esp_eth
        esp_event
        esp_lcd_touch_gt911
        esp_mm
        esp_psram
        esp_timer
        esp_wifi
        fatfs
        nvs_flash
        waveshare__waveshare_boards
)

target_compile_options(
    ${COMPONENT_LIB} PRIVATE
        -Wno-format
        -Wno-int-conversion
        -Wno-incompatible-pointer-types
        -Wno-unused-variable
        -Wno-unused-function
        -Wno-overflow
        -Wno-unused-but-set-variable
        -Wno-discarded-qualifiers)
