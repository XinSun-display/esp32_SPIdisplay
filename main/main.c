/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_check.h"
#include "driver/gpio.h"
#include "lvgl.h"
#include "esp_lvgl_port.h"
#include "ui/ui.h"

#define DISPLAY_MODEL xfv032qv01a

// x -> "x"
#define STRINGIFY_HELPER(x) #x
#define STRINGIFY(x)        STRINGIFY_HELPER(x)

// Concatenate include file name
#define _ESP_LCD_PANEL_HEADER(model) esp_lcd_panel_##model.h
#define ESP_LCD_PANEL_HEADER(model)  _ESP_LCD_PANEL_HEADER(model)
#include STRINGIFY(ESP_LCD_PANEL_HEADER(DISPLAY_MODEL))

// Concatenate new panel function name
#define _ESP_LCD_NEW_PANEL_IMPL(model, io, panel) esp_lcd_new_panel_##model(io, panel)
#define _ESP_LCD_NEW_PANEL(model, io, panel)      _ESP_LCD_NEW_PANEL_IMPL(model, io, panel)
#define esp_lcd_new_panel_displayModel(io, panel) _ESP_LCD_NEW_PANEL(DISPLAY_MODEL, io, panel)

#define LCD_GPIO_BL         (-1)

#define BUTTON1_GPIO GPIO_NUM_39  
#define BUTTON2_GPIO GPIO_NUM_34  
#define BUTTON3_GPIO GPIO_NUM_35  

static const char *TAG = "main";

/* LCD IO and panel */
static esp_lcd_panel_io_handle_t lcd_io = NULL;
static esp_lcd_panel_handle_t lcd_panel = NULL;

/* LVGL display */
static lv_display_t *lvgl_disp = NULL;

static esp_err_t app_lcd_init(void)
{
    esp_err_t ret = ESP_OK;

    /* LCD backlight */
    if (LCD_GPIO_BL >= 0) {
        gpio_config_t bk_gpio_config = {
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = 1ULL << LCD_GPIO_BL
        };
        ESP_ERROR_CHECK(gpio_config(&bk_gpio_config));
    }

    /* LCD initialization */
    ESP_LOGD(TAG, "Install LCD driver");
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_displayModel(&lcd_io, &lcd_panel), err, TAG, "New panel failed");

    esp_lcd_panel_reset(lcd_panel);
    esp_lcd_panel_init(lcd_panel);
    esp_lcd_panel_mirror(lcd_panel, true, true);
    esp_lcd_panel_disp_on_off(lcd_panel, true);

    /* LCD backlight on */
    if (LCD_GPIO_BL >= 0) {
        ESP_ERROR_CHECK(gpio_set_level(LCD_GPIO_BL, 1));
    }

    return ESP_OK;

err:
    if (lcd_panel) {
        esp_lcd_panel_del(lcd_panel);
    }
    if (lcd_io) {
        esp_lcd_panel_io_del(lcd_io);
    }
    spi_bus_free(LCD_SPI_NUM);

    return ret;
}

static esp_err_t app_lvgl_init(void)
{
        /* Initialize LVGL */
        const lvgl_port_cfg_t lvgl_cfg = {
            .task_priority = 4,         /* LVGL task priority */
            .task_stack = 8192,         /* LVGL task stack size */
            .task_affinity = -1,        /* LVGL task pinned to core (-1 is no affinity) */
            .task_max_sleep_ms = 100,   /* Maximum sleep in LVGL task */
            .timer_period_ms = 5        /* LVGL timer tick period in ms */
        };
        ESP_RETURN_ON_ERROR(lvgl_port_init(&lvgl_cfg), TAG, "LVGL port initialization failed");
    
        /* Add LCD screen */
        ESP_LOGD(TAG, "Add LCD screen");
        const lvgl_port_display_cfg_t disp_cfg = {
            .io_handle = lcd_io,
            .panel_handle = lcd_panel,
            .buffer_size = LCD_H_RES * LCD_DRAW_BUFF_HEIGHT,
            .double_buffer = LCD_DRAW_BUFF_DOUBLE,
            .hres = LCD_H_RES,
            .vres = LCD_V_RES,
            .monochrome = false,
    #if LVGL_VERSION_MAJOR >= 9
            .color_format = LV_COLOR_FORMAT_RGB565,
    #endif
            .rotation = {
                .swap_xy = false,
                .mirror_x = false,
                .mirror_y = false,
            },
            .flags = {
                .buff_dma = true,
    #if LVGL_VERSION_MAJOR >= 9
                .swap_bytes = true,
    #endif
            }
        };
        lvgl_disp = lvgl_port_add_disp(&disp_cfg);
    
    return ESP_OK;
}

/**
 * @brief Demo UI
 * 
 * @return None
 */
void ui_demo(void)
{
    /* Label */
    lv_obj_t *label = lv_label_create(lv_scr_act());
    lv_obj_set_width(label, LCD_H_RES/2);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(label, LV_SYMBOL_BELL" Hello world Espressif and LVGL "LV_SYMBOL_BELL"\n "LV_SYMBOL_WARNING" For simplier initialization, use BSP "LV_SYMBOL_WARNING);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, 20);
    lv_obj_set_style_text_color(label, lv_color_black(), 0);

    /* Button */
    lv_obj_t *btn = lv_btn_create(lv_scr_act());
    label = lv_label_create(btn);
    lv_label_set_text_static(label, "Rotate screen");
    lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -30);
    // lv_obj_add_event_cb(btn, _app_button_cb, LV_EVENT_CLICKED, NULL);

    /* show the screen */
    lv_disp_t * dispp = lv_display_get_default();
    lv_theme_t * theme = lv_theme_default_init(dispp, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_RED),false, LV_FONT_DEFAULT);
    lv_disp_set_theme(dispp, theme);
    lv_disp_load_scr(lv_scr_act());
}

void button_task(void * arg)
{
    ESP_LOGI("button task", "start button task");

    // Initialize button1 GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BUTTON1_GPIO),  // Select the pin to configure
        .mode = GPIO_MODE_INPUT,                 // Set as input mode
        .pull_up_en = GPIO_PULLUP_DISABLE,       // Disable internal pull-up
        .pull_down_en = GPIO_PULLDOWN_DISABLE,   // Disable internal pull-down
        .intr_type = GPIO_INTR_DISABLE           // Disable interrupt
    };
    gpio_config(&io_conf);

    // Initialize button2 GPIO
    gpio_config_t io_conf2 = {
        .pin_bit_mask = (1ULL << BUTTON2_GPIO),  // Select the pin to configure
        .mode = GPIO_MODE_INPUT,                 // Set as input mode
        .pull_up_en = GPIO_PULLUP_DISABLE,       // Disable internal pull-up
        .pull_down_en = GPIO_PULLDOWN_DISABLE,   // Disable internal pull-down
        .intr_type = GPIO_INTR_DISABLE           // Disable interrupt
    };
    gpio_config(&io_conf2);

    // Initialize button3 GPIO
    gpio_config_t io_conf3 = {
        .pin_bit_mask = (1ULL << BUTTON3_GPIO),  // Select the pin to configure
        .mode = GPIO_MODE_INPUT,                 // Set as input mode
        .pull_up_en = GPIO_PULLUP_DISABLE,       // Disable internal pull-up
        .pull_down_en = GPIO_PULLDOWN_DISABLE,   // Disable internal pull-down
        .intr_type = GPIO_INTR_DISABLE           // Disable interrupt
    };
    gpio_config(&io_conf3);

    while(1)
    {
        //**************************  hardway button **************************
        // Read every 10ms
        // Button1 
        vTaskDelay(5/portTICK_PERIOD_MS); 
        int button_state = gpio_get_level(BUTTON1_GPIO); // read GPIO17 
        if (button_state == 0) 
        {
            vTaskDelay(50/portTICK_PERIOD_MS); // debounce
            button_state = gpio_get_level(BUTTON1_GPIO); // read GPIO17 level again
            if (button_state == 0) 
            {
                // action button1
                ESP_LOGI("button task", "button1 pressed");

                /* Task lock */
                lvgl_port_lock(0);

                _ui_screen_change(&ui_Screen2, LV_SCR_LOAD_ANIM_FADE_ON, 0, 0, &ui_Screen2_screen_init);

                /* Task unlock */
                lvgl_port_unlock();


                // Wait for button to be released
                while(button_state==0)
                {
                    vTaskDelay(10/portTICK_PERIOD_MS);
                    button_state = gpio_get_level(BUTTON1_GPIO); // read GPIO17 level again
                }
            }
        }

        // Button2 
        vTaskDelay(5/portTICK_PERIOD_MS); 
        button_state = gpio_get_level(BUTTON2_GPIO); // read GPIO16 level
        if (button_state == 0) 
        {
            vTaskDelay(50/portTICK_PERIOD_MS);// debounce
            button_state = gpio_get_level(BUTTON2_GPIO); // read GPIO16 level again
            if (button_state == 0) 
            {
                // action button2
                ESP_LOGI("button task", "button2 pressed");

                /* Task lock */
                lvgl_port_lock(0);

                _ui_screen_change(&ui_Screen3, LV_SCR_LOAD_ANIM_FADE_ON, 0, 0, &ui_Screen2_screen_init);
                
                /* Task unlock */
                lvgl_port_unlock();

                // Wait for button to be released
                while(button_state==0)
                {
                    vTaskDelay(10/portTICK_PERIOD_MS);
                    button_state = gpio_get_level(BUTTON2_GPIO); // read GPIO16 level again
                }
            }
        }

        // Button3 
        vTaskDelay(5/portTICK_PERIOD_MS); 
        button_state = gpio_get_level(BUTTON3_GPIO); // read GPIO15 level
        if (button_state == 0) 
        {
            vTaskDelay(50/portTICK_PERIOD_MS);// debounce
            button_state = gpio_get_level(BUTTON3_GPIO); // read GPIO15 level again
            if (button_state == 0) 
            {
                // action button3
                ESP_LOGI("button task", "button3 pressed");
                
                /* Task lock */
                lvgl_port_lock(0);

                _ui_screen_change(&ui_Screen1, LV_SCR_LOAD_ANIM_FADE_ON, 0, 0, &ui_Screen2_screen_init);
                
                /* Task unlock */
                lvgl_port_unlock();

                // Wait for button to be released
                while(button_state==0)
                {
                    vTaskDelay(10/portTICK_PERIOD_MS);
                    button_state = gpio_get_level(BUTTON3_GPIO); // read GPIO15 level again
                }
            }
        }
    }   
}

void app_main(void)
{
    /* LCD HW initialization */
    ESP_ERROR_CHECK(app_lcd_init());

    /* LVGL initialization */
    ESP_ERROR_CHECK(app_lvgl_init());

    //****** ui ******/
    /* Task lock */
    lvgl_port_lock(0);

    // ui_demo();
    ui_init();
    
    /* Task unlock */
    lvgl_port_unlock();

    //***** create button task ******/ 
    TaskHandle_t buttonTaskHandle;
    xTaskCreate(button_task,"button task",4096,NULL,5,&buttonTaskHandle);//stack size 4096, priority 5
}
