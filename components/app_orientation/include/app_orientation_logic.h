// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Pure (hardware-free) ESP-Mosaico screen-orientation estimator.
 *
 * This follows the official Vibe Mode orientation rule (see the Vibe Mode
 * app_device/vibe_device.c): raw BMI270 acceleration decides the quarter turn;
 * |z| must be below 0.80, the chosen in-plane axis must dominate the other by
 * 1.7x, and a new candidate must stay unchanged for 300 ms.
 *
 * This is the official Vibe Mode mapping verbatim. Buddy's GSP scene is
 * upright in the same physical pose as Vibe Mode's UI (raw y > 0 is 0), so
 * no frame offset is applied:
 *
 *   raw y > 0 ->   0 deg      raw x > 0 ->  90 deg
 *   raw y < 0 -> 180 deg      raw x < 0 -> 270 deg
 *
 * Flat on a table, or between quadrants, keeps the last orientation (no
 * gyroscope tracking): that is also the official behavior.
 */

typedef struct {
    /** |accel z| must be below this to read an in-plane orientation. */
    float upright_z_max;
    /** Dominant axis must exceed the other axis by this factor. */
    float dominant_ratio;
    /** How long the same candidate must hold before the rotation is accepted. */
    uint32_t stable_ms;
} app_orientation_config_t;

typedef struct {
    uint16_t orientation;      /**< Currently applied presenter rotation, 0/90/180/270. */
    uint16_t candidate;        /**< Latest candidate, 0/90/180/270. */
    uint32_t candidate_since_ms;
    uint32_t accepted_events;
    bool candidate_valid;
} app_orientation_state_t;

/** Defaults: z max 0.80, dominant ratio 1.7, 300 ms stability. */
app_orientation_config_t app_orientation_default_config(void);

/** Reset to orientation 0 (the official Vibe Mode upright) with no candidate. */
void app_orientation_logic_init(app_orientation_state_t *state);

/**
 * Feed one raw BMI270 accelerometer sample in g. Returns true when a new
 * settled presenter rotation is accepted (out_rotation is then 0/90/180/270).
 * Pass NULL for out_rotation if only state->orientation is needed.
 */
bool app_orientation_logic_update(app_orientation_state_t *state,
                                  const app_orientation_config_t *config,
                                  float ax, float ay, float az,
                                  uint32_t now_ms,
                                  uint16_t *out_rotation);

#ifdef __cplusplus
}
#endif
