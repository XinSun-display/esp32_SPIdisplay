#ifndef __ESP_LCD_PANEL_XFV032QV01A_H__
#define __ESP_LCD_PANEL_XFV032QV01A_H__

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_lcd_panel_interface.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_commands.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_check.h"

#include "driver/spi_master.h"


#define LCD_SPI_NUM         (SPI2_HOST)
#define LCD_PIXEL_CLK_HZ    (40 * 1000 * 1000)
#define LCD_CMD_BITS        (8)
#define LCD_PARAM_BITS      (8)

#define LCD_GPIO_SPI_SCLK       (GPIO_NUM_18)
#define LCD_GPIO_SPI_MOSI       (GPIO_NUM_23)
#define LCD_GPIO_SPI_RST        (GPIO_NUM_22)
#define LCD_GPIO_SPI_DC         (GPIO_NUM_21)
#define LCD_GPIO_SPI_CS         (GPIO_NUM_5)

/* LCD size */
#define LCD_H_RES   (240)
#define LCD_V_RES   (320)

/* LCD settings */
#define LCD_COLOR_SPACE     (ESP_LCD_COLOR_SPACE_RGB)//(ESP_LCD_COLOR_SPACE_BGR)
#define LCD_BITS_PER_PIXEL  (16)
#define LCD_DRAW_BUFF_DOUBLE (1)
#define LCD_DRAW_BUFF_HEIGHT (10)
#define LCD_BL_ON_LEVEL     (1)

extern esp_err_t esp_lcd_new_panel_xfv032qv01a(esp_lcd_panel_io_handle_t *io, esp_lcd_panel_handle_t *ret_panel);

#endif