// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Pure (hardware-free) screen-orientation estimator.
 *
 * Inputs are in the DISPLAY frame, in g and degrees/second:
 *   x = screen right, y = screen up, z = screen normal (towards the viewer).
 * At rest with the screen upright, proper acceleration is (0, +1, 0);
 * lying face up it is (0, 0, +1).
 *
 * The estimated angle is the device's clockwise rotation from that upright
 * pose. An upright device (gravity in the x/y plane) supplies the absolute
 * angle; while lying flat the gyroscope tracks changes. Candidate quadrants
 * must remain still for `stable_ms`; a shake freezes the estimate so that it
 * does not turn the picture accidentally.
 */

typedef struct {
    /** Minimum in-plane gravity (g) needed to trust the accelerometer. */
    float accel_xy_min_g;
    /** Maximum |z| (g) for the accelerometer orientation estimate. */
    float accel_z_max_g;
    /** Per-sample correction towards the gravity-derived angle. */
    float accel_correction;
    /** Linear acceleration (| |a| - 1 g |) above which a sample is a shake. */
    float shake_linear_g;
    /** Gyro magnitude (dps) above which a sample is a shake. */
    float shake_gyro_dps;
    /** Maximum linear acceleration (g) for a resting orientation sample. */
    float rest_linear_g;
    /** Maximum gyro magnitude (dps) for a resting orientation sample. */
    float rest_gyro_dps;
    /** Ignore tiny gyro rates while flat (bias/noise deadband). */
    float integrate_deadband_dps;
    /** How long a quadrant must remain a resting candidate before emitting. */
    uint32_t stable_ms;
} app_orientation_config_t;

typedef struct {
    float theta_deg;          /**< Continuous clockwise device angle, 0..360. */
    int8_t candidate_quad;    /**< -1 when no resting candidate. */
    uint32_t candidate_since_ms;
    uint32_t last_update_ms;
    uint16_t applied_cw_deg;  /**< Last commanded clockwise device rotation. */
    uint32_t shake_events;
    bool initialized;
    bool shaking;
} app_orientation_state_t;

/** Defaults for the ESP-Mosaico screen (documented in the component README). */
app_orientation_config_t app_orientation_default_config(void);

/** Reset the estimator to upright (rotation 0) with no candidate. */
void app_orientation_logic_init(app_orientation_state_t *state);

/**
 * Feed one IMU sample. Returns true when a new settled quadrant is accepted.
 * *out_cw_deg is then 0/90/180/270: the device's clockwise rotation from
 * upright. The caller maps that angle to its display driver's convention.
 */
bool app_orientation_logic_update(app_orientation_state_t *state,
                                  const app_orientation_config_t *config,
                                  float ax, float ay, float az,
                                  float gx, float gy, float gz,
                                  uint32_t now_ms,
                                  uint16_t *out_cw_deg);

#ifdef __cplusplus
}
#endif
