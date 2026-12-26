// SPDX-License-Identifier: Apache-2.0
/*
 * Host-side regression tests for the pure IMU orientation estimator.
 * No ESP-IDF headers are needed; build with tests/run_orientation_logic.py.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "app_orientation_logic.h"

#define STEP_MS 20u

static int s_checks;
static int s_failures;

#define CHECK(cond) do { \
    ++s_checks; \
    if (!(cond)) { \
        ++s_failures; \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    } \
} while (0)

typedef struct {
    app_orientation_state_t state;
    app_orientation_config_t config;
    uint32_t now_ms;
    uint16_t last_target;
    unsigned emissions;
} harness_t;

static void harness_init(harness_t *h)
{
    h->config = app_orientation_default_config();
    app_orientation_logic_init(&h->state);
    h->now_ms = 0;
    h->last_target = 0;
    h->emissions = 0;
}

/* Accelerometer in the display frame for a device turned `cw` degrees. */
static void upright_accel(float cw, float *ax, float *ay, float *az)
{
    const float r = cw * 0.01745329252f;
    *ax = -sinf(r);
    *ay = cosf(r);
    *az = 0.0f;
}

static bool feed_until(harness_t *h, float ax, float ay, float az,
                       float gz, uint32_t duration_ms, unsigned *emissions)
{
    const unsigned before = h->emissions;
    for (uint32_t t = 0; t < duration_ms; t += STEP_MS) {
        h->now_ms += STEP_MS;
        uint16_t target = 0;
        if (app_orientation_logic_update(&h->state, &h->config,
                                         ax, ay, az, 0.0f, 0.0f, gz,
                                         h->now_ms, &target)) {
            h->last_target = target;
            h->emissions++;
        }
    }
    if (emissions != NULL) {
        *emissions = h->emissions - before;
    }
    return h->emissions != before;
}

static void feed_upright(harness_t *h, float cw, uint32_t duration_ms, unsigned *emissions)
{
    float ax, ay, az;
    upright_accel(cw, &ax, &ay, &az);
    (void)feed_until(h, ax, ay, az, 0.0f, duration_ms, emissions);
}

static void test_upright_quadrants(void)
{
    harness_t h;
    harness_init(&h);
    unsigned n = 0;

    feed_upright(&h, 0.0f, 1500u, &n);
    CHECK(n == 0u);
    CHECK(h.last_target == 0u);

    feed_upright(&h, 90.0f, 1800u, &n);
    CHECK(n == 1u);
    CHECK(h.last_target == 90u);
    CHECK(h.state.applied_cw_deg == 90u);

    feed_upright(&h, 180.0f, 1800u, &n);
    CHECK(n == 1u);
    CHECK(h.last_target == 180u);

    feed_upright(&h, 270.0f, 1800u, &n);
    CHECK(n == 1u);
    CHECK(h.last_target == 270u);

    feed_upright(&h, 0.0f, 1800u, &n);
    CHECK(n == 1u);
    CHECK(h.last_target == 0u);

    /* Holding a settled quadrant must not repeat the rotation. */
    feed_upright(&h, 0.0f, 1500u, &n);
    CHECK(n == 0u);
}

static void test_flat_gyro_turns(void)
{
    harness_t h;
    harness_init(&h);
    unsigned n = 0;

    /* Flat at boot: the current pose is the reference, no event. */
    feed_until(&h, 0.0f, 0.0f, 1.0f, 0.0f, 1500u, &n);
    CHECK(n == 0u);

    /* Turn clockwise on the table: gyro z is negative. */
    feed_until(&h, 0.0f, 0.0f, 1.0f, -120.0f, 750u, &n);
    CHECK(n == 0u); /* still moving / candidate cooling down */
    feed_until(&h, 0.0f, 0.0f, 1.0f, 0.0f, 1200u, &n);
    CHECK(n == 1u);
    CHECK(h.last_target == 90u);

    /* Turn back counter-clockwise to the reference. */
    feed_until(&h, 0.0f, 0.0f, 1.0f, 120.0f, 750u, &n);
    feed_until(&h, 0.0f, 0.0f, 1.0f, 0.0f, 1200u, &n);
    CHECK(n == 1u);
    CHECK(h.last_target == 0u);
}

static void test_flat_partial_turn_holds(void)
{
    harness_t h;
    harness_init(&h);
    unsigned n = 0;

    feed_until(&h, 0.0f, 0.0f, 1.0f, 0.0f, 300u, &n);
    /* ~22.5 degrees: nearest quadrant is still 0. */
    feed_until(&h, 0.0f, 0.0f, 1.0f, -45.0f, 500u, &n);
    feed_until(&h, 0.0f, 0.0f, 1.0f, 0.0f, 1200u, &n);
    CHECK(n == 0u);
    CHECK(h.last_target == 0u);

    /* Another 22.5 degrees reaches the next quadrant. */
    feed_until(&h, 0.0f, 0.0f, 1.0f, -45.0f, 500u, &n);
    feed_until(&h, 0.0f, 0.0f, 1.0f, 0.0f, 1200u, &n);
    CHECK(n == 1u);
    CHECK(h.last_target == 90u);
}

static void test_shake_is_ignored(void)
{
    harness_t h;
    harness_init(&h);
    unsigned n = 0;

    feed_upright(&h, 0.0f, 1500u, &n);
    CHECK(n == 0u);

    /* A clear acceleration impulse is a shake, not a new placement. */
    for (uint32_t t = 0; t < 400u; t += STEP_MS) {
        h.now_ms += STEP_MS;
        uint16_t target = 0;
        if (app_orientation_logic_update(&h.state, &h.config,
                                         0.0f, 2.2f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         h.now_ms, &target)) {
            h.last_target = target;
            h.emissions++;
        }
    }
    CHECK(h.state.shaking);
    CHECK(h.state.shake_events > 0u);
    CHECK(h.emissions == 0u);

    feed_upright(&h, 0.0f, 1200u, &n);
    CHECK(n == 0u);
    CHECK(h.last_target == 0u);

    /* The estimator still works after the shake. */
    feed_upright(&h, 180.0f, 1800u, &n);
    CHECK(n == 1u);
    CHECK(h.last_target == 180u);
}

static void test_upright_rejects_tiny_tilt(void)
{
    harness_t h;
    harness_init(&h);
    unsigned n = 0;

    /* 25 degrees from upright: closest quadrant is still 0. */
    feed_upright(&h, 25.0f, 1600u, &n);
    CHECK(n == 0u);
    CHECK(h.last_target == 0u);

    /* 65 degrees from upright: nearest quadrant is 90. */
    feed_upright(&h, 65.0f, 1800u, &n);
    CHECK(n == 1u);
    CHECK(h.last_target == 90u);
}

int main(void)
{
    test_upright_quadrants();
    test_flat_gyro_turns();
    test_flat_partial_turn_holds();
    test_shake_is_ignored();
    test_upright_rejects_tiny_tilt();

    printf("orientation_logic_test: %d checks, %d failure(s)\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
