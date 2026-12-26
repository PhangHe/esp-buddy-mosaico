// SPDX-License-Identifier: Apache-2.0
#include "app_orientation_logic.h"

#include <math.h>
#include <stddef.h>

app_orientation_config_t app_orientation_default_config(void)
{
    return (app_orientation_config_t) {
        .upright_z_max = 0.80f,
        .dominant_ratio = 1.7f,
        .stable_ms = 300u,
    };
}

void app_orientation_logic_init(app_orientation_state_t *state)
{
    if (state == NULL) {
        return;
    }
    *state = (app_orientation_state_t) {
        .orientation = 0u,
        .candidate = 0u,
        .candidate_since_ms = 0u,
        .accepted_events = 0u,
        .candidate_valid = false,
    };
}

bool app_orientation_logic_update(app_orientation_state_t *state,
                                  const app_orientation_config_t *config,
                                  float ax, float ay, float az,
                                  uint32_t now_ms,
                                  uint16_t *out_rotation)
{
    if (state == NULL || config == NULL) {
        return false;
    }

    /* Start from the last applied orientation: flat or diagonal placements
     * hold what they had, exactly like the Vibe Mode task. */
    uint16_t wanted = state->orientation;
    if (fabsf(az) < config->upright_z_max) {
        const float abs_x = fabsf(ax);
        const float abs_y = fabsf(ay);
        if (abs_x > abs_y * config->dominant_ratio) {
            /* Official Vibe Mode: x > 0 -> 90, x < 0 -> 270. */
            wanted = ax > 0.0f ? 90u : 270u;
        } else if (abs_y > abs_x * config->dominant_ratio) {
            /* Official Vibe Mode: y > 0 -> 0, y < 0 -> 180. */
            wanted = ay > 0.0f ? 0u : 180u;
        }
    }

    if (!state->candidate_valid || wanted != state->candidate) {
        state->candidate = wanted;
        state->candidate_since_ms = now_ms;
        state->candidate_valid = true;
        return false;
    }
    if (wanted == state->orientation ||
            (now_ms - state->candidate_since_ms) < config->stable_ms) {
        return false;
    }

    state->orientation = wanted;
    state->accepted_events++;
    if (out_rotation != NULL) {
        *out_rotation = wanted;
    }
    return true;
}
