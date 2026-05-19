#include "esp_lcd_panel_xfv032qv01a.h"

static const char *TAG = "lcd_panel.xfv032qv01a";

static esp_err_t panel_xfv032qv01a_del(esp_lcd_panel_t *panel);
static esp_err_t panel_xfv032qv01a_reset(esp_lcd_panel_t *panel);
static esp_err_t panel_xfv032qv01a_init(esp_lcd_panel_t *panel);
static esp_err_t panel_xfv032qv01a_draw_bitmap(esp_lcd_panel_t *panel, int x_start, int y_start, int x_end, int y_end,
                                          const void *color_data);
static esp_err_t panel_xfv032qv01a_invert_color(esp_lcd_panel_t *panel, bool invert_color_data);
static esp_err_t panel_xfv032qv01a_mirror(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y);
static esp_err_t panel_xfv032qv01a_swap_xy(esp_lcd_panel_t *panel, bool swap_axes);
static esp_err_t panel_xfv032qv01a_set_gap(esp_lcd_panel_t *panel, int x_gap, int y_gap);
static esp_err_t panel_xfv032qv01a_disp_on_off(esp_lcd_panel_t *panel, bool off);
static esp_err_t panel_xfv032qv01a_sleep(esp_lcd_panel_t *panel, bool sleep);

typedef struct {
    esp_lcd_panel_t base;
    esp_lcd_panel_io_handle_t io;
    int reset_gpio_num;
    uint8_t madctl_val;
    int x_gap;
    int y_gap;
} xfv032qv01a_panel_t;

esp_err_t panel_xfv032qv01a_bus_SPI_init(size_t buffer_size, esp_lcd_panel_io_handle_t *lcd_io)
{
    esp_err_t ret = ESP_OK;

    ESP_LOGD(TAG, "Initialize SPI bus");
    const spi_bus_config_t buscfg = {
        .sclk_io_num = LCD_GPIO_SPI_SCLK,
        .mosi_io_num = LCD_GPIO_SPI_MOSI,
        .miso_io_num = GPIO_NUM_NC,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = buffer_size,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_SPI_NUM, &buscfg, SPI_DMA_CH_AUTO), TAG, "SPI init failed");

    ESP_LOGD(TAG, "Install panel IO");
    const esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = LCD_GPIO_SPI_DC, 
        .cs_gpio_num = LCD_GPIO_SPI_CS,
        .pclk_hz = LCD_PIXEL_CLK_HZ,
        .lcd_cmd_bits = LCD_CMD_BITS,
        .lcd_param_bits = LCD_PARAM_BITS,
        .spi_mode = 3,
        .trans_queue_depth = 10,
    };
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_NUM, &io_config, lcd_io), err, TAG, "New panel IO failed");

    return ESP_OK;
err:
    if (*lcd_io) {
        esp_lcd_panel_io_del(*lcd_io);
    }
    spi_bus_free(LCD_SPI_NUM);
    return ret;
}

esp_err_t esp_lcd_new_panel_xfv032qv01a(esp_lcd_panel_io_handle_t *io,esp_lcd_panel_handle_t *ret_panel)
{
    esp_err_t ret = ESP_OK;
    xfv032qv01a_panel_t *LCD = NULL;
    ESP_GOTO_ON_FALSE( ret_panel, ESP_ERR_INVALID_ARG, err, TAG, "invalid argument");
    LCD = calloc(1, sizeof(xfv032qv01a_panel_t));
    ESP_GOTO_ON_FALSE(LCD, ESP_ERR_NO_MEM, err, TAG, "no mem for xfv032qv01a panel");

    panel_xfv032qv01a_bus_SPI_init(LCD_H_RES * LCD_DRAW_BUFF_HEIGHT * sizeof(uint16_t), io);
    ESP_GOTO_ON_FALSE(*io , ESP_ERR_INVALID_ARG, err, TAG, "invalid argument");

    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_GPIO_SPI_RST,
        .color_space = LCD_COLOR_SPACE,
        .bits_per_pixel = LCD_BITS_PER_PIXEL,
    };

    // reset 
    if (panel_config.reset_gpio_num >= 0) {
        gpio_config_t io_conf = {
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = 1ULL << panel_config.reset_gpio_num,
        };
        ESP_GOTO_ON_ERROR(gpio_config(&io_conf), err, TAG, "configure GPIO for RST line failed");
    }

    LCD->io = *io;
    LCD->madctl_val = 0x36;// default value
    LCD->x_gap = 0;// default value
    LCD->y_gap = 0;// default value
    LCD->reset_gpio_num = panel_config.reset_gpio_num;
    LCD->base.del = panel_xfv032qv01a_del;
    LCD->base.reset = panel_xfv032qv01a_reset;
    LCD->base.init = panel_xfv032qv01a_init;
    LCD->base.draw_bitmap = panel_xfv032qv01a_draw_bitmap;
    LCD->base.invert_color = panel_xfv032qv01a_invert_color;
    LCD->base.set_gap = panel_xfv032qv01a_set_gap;
    LCD->base.mirror = panel_xfv032qv01a_mirror;
    LCD->base.swap_xy = panel_xfv032qv01a_swap_xy;
    LCD->base.disp_on_off = panel_xfv032qv01a_disp_on_off;
    LCD->base.disp_sleep = panel_xfv032qv01a_sleep;
    *ret_panel = &(LCD->base);
    ESP_LOGD(TAG, "new LCD:xfv032qv01a panel @%p", LCD);

    return ESP_OK;
err:
    if (LCD) {
            if (panel_config.reset_gpio_num >= 0) {
            gpio_reset_pin(panel_config.reset_gpio_num);
        }
        free(LCD);  
    }
    return ret;
}

static esp_err_t panel_xfv032qv01a_del(esp_lcd_panel_t *panel)
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);

    if (LCD->reset_gpio_num >= 0) {
        gpio_reset_pin(LCD->reset_gpio_num);
    }
    ESP_LOGD(TAG, "del LCD:xfv032qv01a panel @%p", LCD);
    free(LCD);
    return ESP_OK;
}

static esp_err_t panel_xfv032qv01a_reset(esp_lcd_panel_t *panel)
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);
    esp_lcd_panel_io_handle_t io = LCD->io;

    // perform software reset
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_SWRESET, NULL, 0), TAG,"io tx param failed");
    vTaskDelay(pdMS_TO_TICKS(20)); // spec, wait at least 20ms before sending new command

    // perform hardware reset
    if (LCD->reset_gpio_num >= 0) {
        gpio_set_level(LCD->reset_gpio_num, 1);
        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_set_level(LCD->reset_gpio_num, 0);
        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_set_level(LCD->reset_gpio_num, 1);
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    return ESP_OK;
}

static esp_err_t panel_xfv032qv01a_init(esp_lcd_panel_t *panel)
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);
    esp_lcd_panel_io_handle_t io = LCD->io;
   
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x11, NULL, 0), TAG,"io tx param failed");
    vTaskDelay(pdMS_TO_TICKS(120));          

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x36, (uint8_t[]) {0x00}, 1), TAG,"io tx param failed");
 
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x3A, (uint8_t[]) {0x05}, 1), TAG,"io tx param failed");  

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xB2, (uint8_t[]) {0x0C, 0x0C, 0x00, 0x33, 0x33}, 5), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xB7, (uint8_t[]) {0x57}, 1), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xBB, (uint8_t[]) {0x1B}, 1), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xC0, (uint8_t[]) {0x2C}, 1), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xC2, (uint8_t[]) {0x01}, 1), TAG,"io tx param failed");
  
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xC3, (uint8_t[]) {0x11}, 1), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xC6, (uint8_t[]) {0x0F}, 1), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xD0, (uint8_t[]) {0xA7}, 1), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xD0, (uint8_t[]) {0xA4, 0xA1}, 2), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xD6, (uint8_t[]) {0xA1}, 1), TAG,"io tx param failed");
 
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xE0, (uint8_t[]) {0xF0, 0x04, 0x09, 0x08, 0x09, 0x05, 0x32, 0x54, 0x48, 0x38, 0x12, 0x13, 0x2B, 0x35}, 14), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0xE1, (uint8_t[]) {0xF0, 0x06, 0x0B, 0x0A, 0x07, 0x13, 0x31, 0x54, 0x47, 0x3A, 0x14, 0x15, 0x2C, 0x32}, 14), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x21, NULL, 0), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x29, NULL, 0), TAG,"io tx param failed");

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x2C, NULL, 0), TAG,"io tx param failed");

    return ESP_OK;
}

static esp_err_t panel_xfv032qv01a_draw_bitmap(esp_lcd_panel_t *panel, int x_start, int y_start, int x_end, int y_end,const void *color_data)
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);
    assert((x_start < x_end) && (y_start < y_end) && "start position must be smaller than end position");
    esp_lcd_panel_io_handle_t io = LCD->io;

    x_start = (x_start + LCD->x_gap) > LCD_H_RES ? LCD_H_RES : (x_start + LCD->x_gap);
    x_end = (x_end + LCD->x_gap) > LCD_H_RES ? LCD_H_RES : (x_end + LCD->x_gap);
    y_start = (y_start + LCD->y_gap) > LCD_V_RES ? LCD_V_RES : (y_start + LCD->y_gap);
    y_end = (y_end + LCD->y_gap) > LCD_V_RES ? LCD_V_RES : (y_end + LCD->y_gap);

    // define an area of frame memory where MCU can access
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_CASET, (uint8_t[]) {
    (x_start >> 8) & 0xFF,
    x_start & 0xFF,
    ((x_end - 1) >> 8) & 0xFF,
    (x_end - 1) & 0xFF,
    }, 4), TAG, "io tx param failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_RASET, (uint8_t[]) {
    (y_start >> 8) & 0xFF,
    y_start & 0xFF,
    ((y_end - 1) >> 8) & 0xFF,
    (y_end - 1) & 0xFF,
    }, 4), TAG, "io tx param failed");
    // transfer frame buffer
    size_t len = (x_end - x_start) * (y_end - y_start) * 2;
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_color(io, LCD_CMD_RAMWR, color_data, len), TAG, "io tx color failed");

    return ESP_OK;
}

static esp_err_t panel_xfv032qv01a_invert_color(esp_lcd_panel_t *panel, bool invert_color_data)
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);
    esp_lcd_panel_io_handle_t io = LCD->io;
    int command = 0;
    if (invert_color_data) {
        command = LCD_CMD_INVON;
    } else {
        command = LCD_CMD_INVOFF;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, command, NULL, 0), TAG,
                        "io tx param failed");
    return ESP_OK;
}

static esp_err_t panel_xfv032qv01a_mirror(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y)
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);
    esp_lcd_panel_io_handle_t io = LCD->io;
    if (mirror_x) {
        LCD->madctl_val |= LCD_CMD_MX_BIT;
    } else {
        LCD->madctl_val &= ~LCD_CMD_MX_BIT;
    }
    if (mirror_y) {
        LCD->madctl_val |= LCD_CMD_MY_BIT;
    } else {
        LCD->madctl_val &= ~LCD_CMD_MY_BIT;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_MADCTL, (uint8_t[]) {LCD->madctl_val}, 1), TAG, "io tx param failed");

    return ESP_OK;
}

static esp_err_t panel_xfv032qv01a_swap_xy(esp_lcd_panel_t *panel, bool swap_axes)
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);
    esp_lcd_panel_io_handle_t io = LCD->io;
    if (swap_axes) {
        LCD->madctl_val |= LCD_CMD_MV_BIT;
    } else {
        LCD->madctl_val &= ~LCD_CMD_MV_BIT;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_MADCTL, (uint8_t[]) {LCD->madctl_val}, 1), TAG, "io tx param failed");

    return ESP_OK;
}

static esp_err_t panel_xfv032qv01a_set_gap(esp_lcd_panel_t *panel, int x_gap, int y_gap)     
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);
    LCD->x_gap = x_gap;
    LCD->y_gap = y_gap;
    return ESP_OK;
}

static esp_err_t panel_xfv032qv01a_disp_on_off(esp_lcd_panel_t *panel, bool on_off)
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);
    esp_lcd_panel_io_handle_t io = LCD->io;
    int command = 0;
    if (on_off) {
        command = LCD_CMD_DISPON;
    } else {
        command = LCD_CMD_DISPOFF;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, command, NULL, 0), TAG,"io tx param failed");

    return ESP_OK;
}

static esp_err_t panel_xfv032qv01a_sleep(esp_lcd_panel_t *panel, bool sleep)
{
    xfv032qv01a_panel_t *LCD = __containerof(panel, xfv032qv01a_panel_t, base);
    esp_lcd_panel_io_handle_t io = LCD->io;
    int command = 0;
    if (sleep) {
        command = LCD_CMD_SLPIN;
    } else {
        command = LCD_CMD_SLPOUT;
    }
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, command, NULL, 0), TAG,"io tx param failed");
    vTaskDelay(pdMS_TO_TICKS(100));

    return ESP_OK;
}
