// SPDX-License-Identifier: Apache-2.0
#include "app_feedback.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "app_settings.h"
#include "bsp/esp_mosaico.h"
#include "esp_check.h"
#include "esp_codec_dev.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

/* Short, bright three-note approval cue (C6/E6/G6) generated on the fly:
 * no audio asset is needed and the UI bundle budget does not grow. */
#define CUE_SAMPLE_RATE 48000U
#define CUE_CHANNELS 2U
#define CUE_CHUNK_FRAMES 480U
#define CUE_TOTAL_MS 440U
#define CUE_TOTAL_FRAMES (CUE_SAMPLE_RATE * CUE_TOTAL_MS / 1000U)
#define CUE_VOLUME_PERCENT 65
#define CUE_TWO_PI 6.28318530718f

/* Two 90 ms haptic pulses, 70 ms apart, overlapping the chime. */
#define HAPTIC_FIRST_START_MS 0U
#define HAPTIC_FIRST_END_MS 90U
#define HAPTIC_SECOND_START_MS 160U
#define HAPTIC_SECOND_END_MS 250U

#define BATTERY_READ_PERIOD_MS 10000U
#define BATTERY_RETRY_PERIOD_MS 30000U
#define CUE_TASK_STACK_BYTES 8192U
#define BATTERY_TASK_STACK_BYTES 6144U
#define CUE_TASK_PRIORITY 3U
#define BATTERY_TASK_PRIORITY 2U
#define CUE_QUEUE_LENGTH 4U

static const char *TAG = "app_feedback";

typedef enum {
    CUE_APPROVAL = 1,
} cue_event_t;

typedef struct {
    uint16_t start_ms;
    uint16_t duration_ms;
    float freq_hz;
} chime_note_t;

static const chime_note_t s_chime_notes[] = {
    { .start_ms = 0U, .duration_ms = 110U, .freq_hz = 1046.50f },
    { .start_ms = 125U, .duration_ms = 110U, .freq_hz = 1318.51f },
    { .start_ms = 250U, .duration_ms = 190U, .freq_hz = 1568.00f },
};

static QueueHandle_t s_cue_queue;
static bool s_started;
static portMUX_TYPE s_power_lock = portMUX_INITIALIZER_UNLOCKED;
static app_feedback_power_t s_power;

static void set_motor(bool on, bool *motor_ready)
{
    if (!*motor_ready) {
        return;
    }
    const esp_err_t err = bsp_motor_set(on);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "motor %s failed: %s", on ? "on" : "off", esp_err_to_name(err));
    }
}

static int16_t chime_sample(uint32_t frame)
{
    const float t = (float)frame / (float)CUE_SAMPLE_RATE;
    float sample = 0.0f;
    for (size_t i = 0; i < sizeof(s_chime_notes) / sizeof(s_chime_notes[0]); ++i) {
        const chime_note_t *note = &s_chime_notes[i];
        const float start = (float)note->start_ms / 1000.0f;
        const float duration = (float)note->duration_ms / 1000.0f;
        const float local = t - start;
        if (local < 0.0f || local >= duration) {
            continue;
        }
        float envelope = 1.0f;
        if (local < 0.004f) {
            envelope = local / 0.004f;
        }
        const float remain = duration - local;
        if (remain < 0.012f) {
            envelope *= remain / 0.012f;
        }
        envelope *= expf(-local * 5.0f);
        const float phase = CUE_TWO_PI * note->freq_hz * local;
        sample += (sinf(phase) + 0.18f * sinf(2.0f * phase)) * envelope * 0.26f;
    }
    if (sample > 1.0f) {
        sample = 1.0f;
    } else if (sample < -1.0f) {
        sample = -1.0f;
    }
    return (int16_t)(sample * 32767.0f);
}

static void play_approval_cue(esp_codec_dev_handle_t speaker, bool motor_ready,
                              bool use_haptics, bool use_audio)
{
    if (!use_haptics && !use_audio) {
        ESP_LOGI(TAG, "approval cue skipped: haptics and sound are both off");
        return;
    }
    bool audio_ready = false;
    if (use_audio && speaker != NULL) {
        esp_codec_dev_sample_info_t sample_info = {
            .sample_rate = CUE_SAMPLE_RATE,
            .bits_per_sample = 16,
            .channel = CUE_CHANNELS,
            .channel_mask = 0,
        };
        if (esp_codec_dev_open(speaker, &sample_info) == ESP_CODEC_DEV_OK) {
            audio_ready = true;
            const int volume_ret = esp_codec_dev_set_out_vol(speaker, CUE_VOLUME_PERCENT);
            if (volume_ret != ESP_CODEC_DEV_OK) {
                ESP_LOGW(TAG, "set speaker volume failed (%d)", volume_ret);
            }
        } else {
            ESP_LOGW(TAG, "speaker open failed; continuing with haptics only");
        }
    }

    int16_t pcm[CUE_CHUNK_FRAMES * CUE_CHANNELS];
    uint32_t frame = 0;
    bool motor_on = false;
    bool write_failed = false;
    const int64_t start_us = esp_timer_get_time();

    while (frame < CUE_TOTAL_FRAMES) {
        const uint32_t elapsed_ms = (uint32_t)((esp_timer_get_time() - start_us) / 1000);
        const bool want_motor = use_haptics &&
                                ((elapsed_ms < HAPTIC_FIRST_END_MS) ||
                                 (elapsed_ms >= HAPTIC_SECOND_START_MS &&
                                  elapsed_ms < HAPTIC_SECOND_END_MS));
        if (want_motor != motor_on) {
            set_motor(want_motor, &motor_ready);
            motor_on = want_motor;
        }

        if (audio_ready) {
            uint32_t frames = CUE_CHUNK_FRAMES;
            if (frame + frames > CUE_TOTAL_FRAMES) {
                frames = CUE_TOTAL_FRAMES - frame;
            }
            for (uint32_t i = 0; i < frames; ++i) {
                const int16_t value = chime_sample(frame + i);
                pcm[2U * i] = value;
                pcm[2U * i + 1U] = value;
            }
            const int write_ret = esp_codec_dev_write(speaker, pcm,
                                                      (int)(frames * CUE_CHANNELS * sizeof(int16_t)));
            if (write_ret != ESP_CODEC_DEV_OK) {
                ESP_LOGW(TAG, "speaker write failed (%d); cue aborted", write_ret);
                write_failed = true;
                break;
            }
            frame += frames;
        } else {
            frame += CUE_CHUNK_FRAMES;
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }

    if (motor_on) {
        set_motor(false, &motor_ready);
    }
    if (audio_ready) {
        const int close_ret = esp_codec_dev_close(speaker);
        if (close_ret != ESP_CODEC_DEV_OK) {
            ESP_LOGW(TAG, "speaker close failed (%d)", close_ret);
        }
    }
    ESP_LOGI(TAG, "approval cue played: haptic=%s audio=%s%s",
             (use_haptics && motor_ready) ? "yes" : "no", audio_ready ? "yes" : "no",
             write_failed ? " (speaker write failed)" : "");
}

static void cue_task(void *arg)
{
    (void)arg;
    bool motor_ready = false;
    bool motor_initialized = bsp_motor_init() == ESP_OK;
    if (motor_initialized) {
        motor_ready = true;
        set_motor(false, &motor_ready);
        ESP_LOGI(TAG, "haptic motor ready (GPIO%d)", BSP_MOTOR_GPIO);
    } else {
        ESP_LOGW(TAG, "haptic motor init failed; continuing without vibration");
    }

    esp_codec_dev_handle_t speaker = bsp_audio_codec_speaker_init();
    if (speaker != NULL) {
        ESP_LOGI(TAG, "ES8311 speaker ready");
    } else {
        ESP_LOGW(TAG, "ES8311 speaker init failed; continuing without sound");
    }

    uint8_t event = 0;
    for (;;) {
        if (xQueueReceive(s_cue_queue, &event, portMAX_DELAY) == pdTRUE &&
                event == CUE_APPROVAL) {
            app_settings_t settings;
            app_settings_get(&settings);
            play_approval_cue(speaker, motor_ready, settings.haptics, settings.sound);
        }
    }
}

static void publish_power(const app_feedback_power_t *power)
{
    taskENTER_CRITICAL(&s_power_lock);
    s_power = *power;
    taskEXIT_CRITICAL(&s_power_lock);
}

static void battery_task(void *arg)
{
    (void)arg;
    bool initialized = false;
    for (;;) {
        if (!initialized) {
            const esp_err_t init_err = bsp_battery_init();
            if (init_err != ESP_OK) {
                ESP_LOGW(TAG, "BQ27220 init failed (%s); retrying", esp_err_to_name(init_err));
                publish_power(&(app_feedback_power_t) {
                    .valid = false
                });
                vTaskDelay(pdMS_TO_TICKS(BATTERY_RETRY_PERIOD_MS));
                continue;
            }
            initialized = true;
            ESP_LOGI(TAG, "BQ27220 fuel gauge ready (I2C 0x%02X)", BSP_BATTERY_I2C_ADDR);
        }

        bsp_battery_status_t status = {0};
        const esp_err_t read_err = bsp_battery_read(&status);
        if (read_err == ESP_OK) {
            uint8_t percent = status.state_of_charge;
            if (percent > 100U) {
                percent = 100U;
            }
            const bool charging = status.current_ma > 0;
            const app_feedback_power_t power = {
                .valid = true,
                .percent = percent,
                .charging = charging,
            };
            publish_power(&power);
            ESP_LOGI(TAG, "battery: %u%% %d mV %+d mA%s", (unsigned)percent,
                     (int)status.voltage_mv, (int)status.current_ma,
                     charging ? " (charging)" : "");
        } else {
            ESP_LOGW(TAG, "BQ27220 read failed (%s)", esp_err_to_name(read_err));
            publish_power(&(app_feedback_power_t) {
                .valid = false
            });
        }
        vTaskDelay(pdMS_TO_TICKS(BATTERY_READ_PERIOD_MS));
    }
}

esp_err_t app_feedback_start(void)
{
    if (s_started) {
        return ESP_OK;
    }
    s_cue_queue = xQueueCreate(CUE_QUEUE_LENGTH, sizeof(uint8_t));
    if (s_cue_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreate(cue_task, "app_feedback_cue", CUE_TASK_STACK_BYTES, NULL,
                    CUE_TASK_PRIORITY, NULL) != pdPASS) {
        vQueueDelete(s_cue_queue);
        s_cue_queue = NULL;
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreate(battery_task, "app_feedback_batt", BATTERY_TASK_STACK_BYTES, NULL,
                    BATTERY_TASK_PRIORITY, NULL) != pdPASS) {
        ESP_LOGE(TAG, "battery task allocation failed");
        return ESP_ERR_NO_MEM;
    }
    s_started = true;
    return ESP_OK;
}

void app_feedback_power_get(app_feedback_power_t *out)
{
    if (out == NULL) {
        return;
    }
    taskENTER_CRITICAL(&s_power_lock);
    *out = s_power;
    taskEXIT_CRITICAL(&s_power_lock);
}

void app_feedback_approval_arrived(void)
{
    if (s_cue_queue == NULL) {
        return;
    }
    const uint8_t event = CUE_APPROVAL;
    if (xQueueSend(s_cue_queue, &event, 0) != pdTRUE) {
        ESP_LOGW(TAG, "approval cue queue full; dropping one cue");
    }
}
