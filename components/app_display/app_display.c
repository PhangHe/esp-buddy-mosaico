// SPDX-License-Identifier: Apache-2.0

#include "app_display.h"

#include "bsp/esp_mosaico.h"
#include "esp_check.h"
#include "esp_display_present.h"
#include "esp_gsp.h"
#include "esp_gsp_esp_lcd.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"

static const char *TAG = "gsp_board";
static struct esp_display_presenter *s_presenter;
static uint16_t s_rotation_degrees;
static portMUX_TYPE s_brightness_lock = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_pending_brightness;
static bool s_brightness_pending;
static int s_brightness_percent = -1;

static esp_err_t board_display_init(esp_display_present_target_config_t *out_target)
{
    ESP_RETURN_ON_FALSE(out_target != NULL, ESP_ERR_INVALID_ARG, TAG,
                        "present target is null");

    const bsp_display_config_t config = BSP_DISPLAY_DEFAULT_CONFIG();
    esp_lcd_panel_handle_t panel = NULL;
    ESP_RETURN_ON_ERROR(bsp_display_new(&config, &panel), TAG,
                        "initialize CO5300");
    ESP_RETURN_ON_FALSE(panel != NULL && bsp_display_get_panel_io() != NULL,
                        ESP_ERR_INVALID_STATE, TAG, "panel/io missing");

    *out_target = (esp_display_present_target_config_t) {
        .hw = {
            .panel = panel,
            .io = bsp_display_get_panel_io(),
            .panel_type = ESP_DISPLAY_PRESENT_PANEL_IO,
            .input_pixel_format = ESP_DISPLAY_PRESENT_PIXEL_FORMAT_RGB565,
            .rotation = ESP_DISPLAY_PRESENT_ROTATE_0,
            .swap_bytes = true,
#if CONFIG_BSP_CO5300_ENABLE_TE
            .te_enabled = true,
            .te_sync = {
                .gpio_num = BSP_LCD_TE,
                .bus_freq_hz = BSP_LCD_PIXEL_CLOCK_HZ,
                .data_lines = BSP_LCD_DATA_WIDTH,
            },
#endif
        },
        .fb = {
            .mode = ESP_DISPLAY_PRESENT_MODE_AUTO,
        },
    };
    const char *te_mode = "off";
    int te_gpio = -1;
#if CONFIG_BSP_CO5300_ENABLE_TE
    te_mode = "on";
    te_gpio = BSP_LCD_TE;
#endif
    ESP_LOGI(TAG, "GSP present target %dx%d RGB565 TE=%s GPIO=%d",
             BSP_LCD_H_RES, BSP_LCD_V_RES, te_mode, te_gpio);
    return ESP_OK;
}

static esp_err_t board_touch_init(esp_lcd_touch_handle_t *out_touch)
{
    ESP_RETURN_ON_FALSE(out_touch != NULL, ESP_ERR_INVALID_ARG, TAG,
                        "touch output is null");
    const esp_err_t err = bsp_touch_new(BSP_LCD_ROTATION_DEFAULT, out_touch);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "touch unavailable (%s); continuing without it",
                 esp_err_to_name(err));
        *out_touch = NULL;
        return ESP_OK;
    }
    return ESP_OK;
}

esp_err_t app_display_init(esp_gsp_esp_lcd_config_t *out_config)
{
    ESP_RETURN_ON_FALSE(out_config != NULL, ESP_ERR_INVALID_ARG, TAG, "output is null");
    esp_gsp_esp_lcd_config_t config = ESP_GSP_ESP_LCD_CONFIG_INIT();
    /* CO5300 QSPI requires both the X origin and width in multiples of 4 pixels.
     * GSP defaults to no expansion; the BSP rounder only covers LVGL. */
    config.render_alignment = (esp_display_present_render_alignment_t) {
        .x_pixels = 4,
        .width_pixels = 4,
    };
    ESP_RETURN_ON_ERROR(board_display_init(&config.display), TAG, "display initialization");
    ESP_RETURN_ON_ERROR(board_touch_init(&config.touch), TAG, "touch initialization");

    /* Own the presenter so the IMU can use the official Vibe Mode rotation
     * path: rotate inside the presenter (panel + touch transform together),
     * leaving the physical CO5300 MADCTL at rotation 0. GSP borrows it. */
    esp_display_presenter_config_t presenter_config = {
        .width = BSP_LCD_H_RES,
        .height = BSP_LCD_V_RES,
        .pixel_format = ESP_DISPLAY_PRESENT_PIXEL_FORMAT_RGB565,
        .max_damage_areas = 1,
        .target = config.display,
    };
    ESP_RETURN_ON_ERROR(esp_display_presenter_create(&presenter_config, &s_presenter),
                        TAG, "create display presenter");
    config.presenter = s_presenter;
    s_rotation_degrees = 0;
    ESP_LOGI(TAG, "presenter created: rotation stays inside presenter; "
             "CO5300 MADCTL remains at 0");
    *out_config = config;
    return ESP_OK;
}

esp_err_t app_display_rotate(esp_gsp_handle_t *ui, uint16_t degrees)
{
    ESP_RETURN_ON_FALSE(ui != NULL && *ui != NULL, ESP_ERR_INVALID_ARG, TAG,
                        "GSP handle is null");
    ESP_RETURN_ON_FALSE(degrees == 0u || degrees == 90u || degrees == 180u || degrees == 270u,
                        ESP_ERR_INVALID_ARG, TAG, "unsupported rotation %u", (unsigned)degrees);
    ESP_RETURN_ON_FALSE(s_presenter != NULL, ESP_ERR_INVALID_STATE, TAG,
                        "display presenter is not initialized");
    if (s_rotation_degrees == degrees) {
        return ESP_OK;
    }

    esp_gsp_esp_lcd_pause_t *pause = NULL;
    esp_err_t err = esp_gsp_esp_lcd_pause(*ui, 1000u, &pause);
    if (err != ESP_OK) {
        if (pause != NULL) {
            esp_gsp_handle_t recovered = NULL;
            const esp_err_t recover_err = esp_gsp_esp_lcd_resume_paused(pause, &recovered);
            ESP_LOGW(TAG, "resume after failed pause for rotation: %s", esp_err_to_name(recover_err));
        }
        ESP_LOGW(TAG, "pause GSP before rotation %u failed: %s",
                 (unsigned)degrees, esp_err_to_name(err));
        return err;
    }

    /* Official Vibe Mode path: quiesce the presenter and rotate inside it.
     * This updates the panel and touch transform together; do not additionally
     * rotate the physical panel via BSP MADCTL. */
    err = esp_display_presenter_quiesce(s_presenter, 500u);
    if (err == ESP_OK) {
        err = esp_display_presenter_set_rotation(
                  s_presenter, (esp_display_present_rotation_t)degrees);
    }
    esp_gsp_handle_t resumed = NULL;
    const esp_err_t resume_err = esp_gsp_esp_lcd_resume_paused(pause, &resumed);
    if (resume_err != ESP_OK) {
        ESP_LOGE(TAG, "resume GSP after rotation %u failed: %s",
                 (unsigned)degrees, esp_err_to_name(resume_err));
        return resume_err;
    }
    if (resumed != NULL && resumed != *ui) {
        ESP_LOGW(TAG, "GSP handle changed across pause/resume; using resumed handle");
        *ui = resumed;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set presenter rotation to %u failed: %s",
                 (unsigned)degrees, esp_err_to_name(err));
        return err;
    }
    s_rotation_degrees = degrees;

    const esp_err_t flush_err = esp_gsp_flush(*ui, 1000u);
    if (flush_err != ESP_GSP_OK) {
        ESP_LOGW(TAG, "flush after rotation %u failed: %d",
                 (unsigned)degrees, (int)flush_err);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "presenter rotation set to %u deg (panel + touch transform)",
             (unsigned)degrees);
    return ESP_OK;
}

esp_err_t app_display_request_brightness(uint8_t percent)
{
    ESP_RETURN_ON_FALSE(percent <= 100U, ESP_ERR_INVALID_ARG, TAG,
                        "brightness %u out of range", (unsigned)percent);
    taskENTER_CRITICAL(&s_brightness_lock);
    s_pending_brightness = percent;
    s_brightness_pending = true;
    taskEXIT_CRITICAL(&s_brightness_lock);
    return ESP_OK;
}

bool app_display_take_brightness(uint8_t *out_percent)
{
    if (out_percent == NULL) {
        return false;
    }
    bool available = false;
    uint8_t percent = 0;
    taskENTER_CRITICAL(&s_brightness_lock);
    if (s_brightness_pending) {
        percent = s_pending_brightness;
        s_brightness_pending = false;
        available = true;
    }
    taskEXIT_CRITICAL(&s_brightness_lock);
    if (!available || (int)percent == s_brightness_percent) {
        return false;
    }
    *out_percent = percent;
    return true;
}

esp_err_t app_display_set_brightness(esp_gsp_handle_t *ui, uint8_t percent)
{
    ESP_RETURN_ON_FALSE(ui != NULL && *ui != NULL, ESP_ERR_INVALID_ARG, TAG,
                        "GSP handle is null");
    ESP_RETURN_ON_FALSE(percent <= 100U, ESP_ERR_INVALID_ARG, TAG,
                        "brightness %u out of range", (unsigned)percent);
    if ((int)percent == s_brightness_percent) {
        return ESP_OK;
    }

    esp_gsp_esp_lcd_pause_t *pause = NULL;
    esp_err_t err = esp_gsp_esp_lcd_pause(*ui, 1000u, &pause);
    if (err != ESP_OK) {
        if (pause != NULL) {
            esp_gsp_handle_t recovered = NULL;
            const esp_err_t recover_err = esp_gsp_esp_lcd_resume_paused(pause, &recovered);
            ESP_LOGW(TAG, "resume after failed brightness pause: %s", esp_err_to_name(recover_err));
        }
        ESP_LOGW(TAG, "pause GSP before brightness %u failed: %s",
                 (unsigned)percent, esp_err_to_name(err));
        return err;
    }

    err = bsp_display_brightness_set((int)percent);
    esp_gsp_handle_t resumed = NULL;
    const esp_err_t resume_err = esp_gsp_esp_lcd_resume_paused(pause, &resumed);
    if (resume_err != ESP_OK) {
        ESP_LOGE(TAG, "resume GSP after brightness %u failed: %s",
                 (unsigned)percent, esp_err_to_name(resume_err));
        return resume_err;
    }
    if (resumed != NULL && resumed != *ui) {
        ESP_LOGW(TAG, "GSP handle changed across pause/resume; using resumed handle");
        *ui = resumed;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set CO5300 brightness to %u failed: %s",
                 (unsigned)percent, esp_err_to_name(err));
        return err;
    }
    s_brightness_percent = percent;

    const esp_err_t flush_err = esp_gsp_flush(*ui, 1000u);
    if (flush_err != ESP_GSP_OK) {
        ESP_LOGW(TAG, "flush after brightness %u failed: %d",
                 (unsigned)percent, (int)flush_err);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "display brightness set to %u%%", (unsigned)percent);
    return ESP_OK;
}
