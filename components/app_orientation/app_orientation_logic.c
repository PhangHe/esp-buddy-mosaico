// SPDX-License-Identifier: Apache-2.0
#include "app_orientation_logic.h"

#include <math.h>
#include <stddef.h>

#define RAD_TO_DEG 57.2957795f
#define MAX_DT_MS 100u

app_orientation_config_t app_orientation_default_config(void)
{
    return (app_orientation_config_t) {
        .accel_xy_min_g = 0.50f,
        .accel_z_max_g = 0.85f,
        .accel_correction = 0.18f,
        .shake_linear_g = 0.45f,
        .shake_gyro_dps = 500.0f,
        .rest_linear_g = 0.17f,
        .rest_gyro_dps = 15.0f,
        .integrate_deadband_dps = 1.5f,
        .stable_ms = 700u,
    };
}

static float wrap_360(float degrees)
{
    while (degrees >= 360.0f) {
        degrees -= 360.0f;
    }
    while (degrees < 0.0f) {
        degrees += 360.0f;
    }
    return degrees;
}

/* Shortest signed delta from `from` to `to`, in (-180, 180]. */
static float angle_delta(float to, float from)
{
    float delta = wrap_360(to - from);
    if (delta > 180.0f) {
        delta -= 360.0f;
    }
    return delta;
}

void app_orientation_logic_init(app_orientation_state_t *state)
{
    if (state == NULL) {
        return;
    }
    *state = (app_orientation_state_t) {
        .theta_deg = 0.0f,
        .candidate_quad = -1,
        .candidate_since_ms = 0,
        .last_update_ms = 0,
        .applied_cw_deg = 0,
        .shake_events = 0,
        .initialized = false,
        .shaking = false,
    };
}

bool app_orientation_logic_update(app_orientation_state_t *state,
                                  const app_orientation_config_t *config,
                                  float ax, float ay, float az,
                                  float gx, float gy, float gz,
                                  uint32_t now_ms,
                                  uint16_t *out_cw_deg)
{
    if (state == NULL || config == NULL) {
        return false;
    }

    const float magnitude = sqrtf(ax * ax + ay * ay + az * az);
    const float linear = fabsf(magnitude - 1.0f);
    const float in_plane = sqrtf(ax * ax + ay * ay);
    const float gyro_magnitude = sqrtf(gx * gx + gy * gy + gz * gz);
    const bool impact = linear > config->shake_linear_g || gyro_magnitude > config->shake_gyro_dps;
    if (impact) {
        state->shaking = true;
        state->shake_events++;
        state->candidate_quad = -1;
        state->candidate_since_ms = 0;
    } else {
        state->shaking = false;
    }

    uint32_t dt_ms = 0;
    if (state->initialized) {
        dt_ms = now_ms - state->last_update_ms;
        if (dt_ms > MAX_DT_MS) {
            dt_ms = MAX_DT_MS;
        }
    }
    state->last_update_ms = now_ms;

    const bool gravity_valid = in_plane >= config->accel_xy_min_g &&
                               fabsf(az) <= config->accel_z_max_g;
    const float gravity_angle = gravity_valid
                                ? wrap_360(atan2f(-ax, ay) * RAD_TO_DEG)
                                : 0.0f;

    if (!state->initialized) {
        /* An upright device gives an absolute angle immediately. When it
         * starts flat the current pose is the reference (clockwise = 0);
         * the gyroscope then tracks subsequent turns on the table. */
        state->theta_deg = gravity_valid ? gravity_angle : 0.0f;
        state->initialized = true;
    } else if (!impact) {
        if (gravity_valid) {
            const float delta = angle_delta(gravity_angle, state->theta_deg);
            state->theta_deg = wrap_360(state->theta_deg + delta * config->accel_correction);
        } else if (fabsf(gz) >= config->integrate_deadband_dps) {
            /* Positive gyro Z is counter-clockwise (right-hand rule) while
             * theta is clockwise: theta -= gz * dt. */
            state->theta_deg = wrap_360(state->theta_deg - gz * (float)dt_ms / 1000.0f);
        }
    }

    const bool resting = !impact && linear <= config->rest_linear_g &&
                         gyro_magnitude <= config->rest_gyro_dps;
    if (!resting) {
        state->candidate_quad = -1;
        state->candidate_since_ms = 0;
        return false;
    }

    const int quadrant = (int)floorf((state->theta_deg + 45.0f) / 90.0f) & 3;
    if (state->candidate_quad != quadrant) {
        state->candidate_quad = (int8_t)quadrant;
        state->candidate_since_ms = now_ms;
        return false;
    }
    if ((now_ms - state->candidate_since_ms) < config->stable_ms) {
        return false;
    }

    const uint16_t target = (uint16_t)(quadrant * 90);
    if (target == state->applied_cw_deg) {
        return false;
    }
    state->applied_cw_deg = target;
    if (out_cw_deg != NULL) {
        *out_cw_deg = target;
    }
    return true;
}
