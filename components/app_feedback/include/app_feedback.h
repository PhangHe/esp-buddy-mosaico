// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Device battery snapshot published by the background fuel-gauge task. */
typedef struct {
    bool valid;          /**< True when the BQ27220 answered the last read. */
    uint8_t percent;     /**< BQ27220 state-of-charge, clamped to 0..100. */
    bool charging;       /**< BQ27220 current is positive (same rule as Vibe Mode). */
} app_feedback_power_t;

/** Start the haptic/audio cue task and the battery monitoring task.
 * Returns quickly; hardware initialization happens in the tasks. Idempotent. */
esp_err_t app_feedback_start(void);

/** Copy the latest battery snapshot. Thread-safe; returns an invalid snapshot
 * before the gauge has initialized. */
void app_feedback_power_get(app_feedback_power_t *out);

/** Queue the approval-arrival cue: two short vibration pulses plus a short
 * three-note chime. Non-blocking and safe from a GSP timer callback. No other
 * event plays a cue. */
void app_feedback_approval_arrived(void);

#ifdef __cplusplus
}
#endif
