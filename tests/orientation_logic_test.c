// SPDX-License-Identifier: Apache-2.0
/*
 * Host-side regression tests for the official Vibe Mode BMI270 orientation
 * rule (raw axes, 1.7x dominant ratio, |z|<0.80, 300 ms stability).
 */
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

static void feed(harness_t *h, float ax, float ay, float az, uint32_t duration_ms)
{
    for (uint32_t t = 0; t < duration_ms; t += STEP_MS) {
        h->now_ms += STEP_MS;
        uint16_t target = 0;
        if (app_orientation_logic_update(&h->state, &h->config,
                                         ax, ay, az, h->now_ms, &target)) {
            h->last_target = target;
            h->emissions++;
        }
    }
}

/* Raw readings for the official table: y>0=0, x>0=90, y<0=180, x<0=270. */
static void feed_raw(harness_t *h, uint16_t rotation, uint32_t duration_ms)
{
    switch (rotation) {
    case 0:
        feed(h, 0.02f, 0.99f, 0.02f, duration_ms);       /* y > 0 */
        break;
    case 90:
        feed(h, 0.99f, 0.02f, 0.02f, duration_ms);       /* x > 0 */
        break;
    case 180:
        feed(h, -0.02f, -0.99f, 0.02f, duration_ms);     /* y < 0 */
        break;
    case 270:
    default:
        feed(h, -0.99f, 0.02f, 0.02f, duration_ms);      /* x < 0 */
        break;
    }
}

static void test_initial_pose(void)
{
    harness_t h;
    harness_init(&h);

    /* Official Vibe Mode upright (raw y>0) is rotation 0. */
    feed_raw(&h, 0, 1000u);
    CHECK(h.emissions == 0u);
    CHECK(h.state.orientation == 0u);

    /* Our earlier boot pose (raw x<0) is official 270, not 0. */
    harness_init(&h);
    feed_raw(&h, 270, 280u);
    CHECK(h.emissions == 0u); /* 300 ms has not elapsed yet */
    feed_raw(&h, 270, 40u);
    CHECK(h.emissions == 1u);
    CHECK(h.last_target == 270u);
    CHECK(h.state.orientation == 270u);
}

static void test_four_quadrants(void)
{
    harness_t h;
    harness_init(&h);

    feed_raw(&h, 0, 400u);
    CHECK(h.emissions == 0u);

    feed_raw(&h, 90, 80u);
    CHECK(h.emissions == 0u); /* brief movement must not rotate */
    feed_raw(&h, 90, 300u);
    CHECK(h.emissions == 1u);
    CHECK(h.last_target == 90u);

    feed_raw(&h, 180, 340u);
    CHECK(h.emissions == 2u);
    CHECK(h.last_target == 180u);

    feed_raw(&h, 270, 340u);
    CHECK(h.emissions == 3u);
    CHECK(h.last_target == 270u);

    feed_raw(&h, 0, 340u);
    CHECK(h.emissions == 4u);
    CHECK(h.last_target == 0u);

    /* Holding a settled orientation never repeats. */
    feed_raw(&h, 0, 800u);
    CHECK(h.emissions == 4u);
    CHECK(h.state.accepted_events == 4u);
}

static void test_flat_holds(void)
{
    harness_t h;
    harness_init(&h);
    feed_raw(&h, 90, 400u);
    CHECK(h.emissions == 1u);
    CHECK(h.state.orientation == 90u);

    /* Flat on a table: xy rotation must be ignored; keep 90. */
    feed(&h, 0.99f, 0.0f, 0.99f, 1000u);
    CHECK(h.emissions == 1u);
    CHECK(h.state.orientation == 90u);

    /* Back upright on y<0: absolute quadrant takes over again. */
    feed_raw(&h, 180, 340u);
    CHECK(h.emissions == 2u);
    CHECK(h.last_target == 180u);
}

static void test_dominant_ratio(void)
{
    harness_t h;
    harness_init(&h);
    feed_raw(&h, 0, 400u);

    /* Diagonal: neither axis dominates by 1.7x; hold 0. */
    feed(&h, 0.7f, 0.7f, 0.1f, 1000u);
    CHECK(h.emissions == 0u);

    /* x now dominates 1.7x -> 90. */
    feed(&h, 0.95f, 0.30f, 0.1f, 340u);
    CHECK(h.emissions == 1u);
    CHECK(h.last_target == 90u);
}

static void test_z_window(void)
{
    harness_t h;
    harness_init(&h);
    /* |z| = 0.81 > 0.80: no quadrant reading, even with x > 0. */
    feed(&h, 0.80f, 0.0f, 0.81f, 800u);
    CHECK(h.emissions == 0u);
    CHECK(h.state.orientation == 0u);

    /* |z| = 0.79 < 0.80 with x > 0 -> 90 after 300 ms. */
    feed(&h, 0.80f, 0.0f, 0.79f, 340u);
    CHECK(h.emissions == 1u);
    CHECK(h.last_target == 90u);
}

static void test_candidate_reset(void)
{
    harness_t h;
    harness_init(&h);
    feed_raw(&h, 0, 400u);

    /* Almost-but-not-quite stable x>0: 260 ms then back. */
    feed_raw(&h, 90, 260u);
    feed_raw(&h, 0, 200u);
    CHECK(h.emissions == 0u);

    /* A short pulse later must start a fresh 300 ms timer. */
    feed_raw(&h, 90, 320u);
    CHECK(h.emissions == 1u);
    CHECK(h.last_target == 90u);
}

static void test_jitter_does_not_turn(void)
{
    harness_t h;
    harness_init(&h);
    for (int i = 0; i < 10; ++i) {
        feed_raw(&h, 90, 100u);
        feed_raw(&h, 270, 100u);
    }
    CHECK(h.emissions == 0u);
    CHECK(h.state.orientation == 0u);
}

int main(void)
{
    test_initial_pose();
    test_four_quadrants();
    test_flat_holds();
    test_dominant_ratio();
    test_z_window();
    test_candidate_reset();
    test_jitter_does_not_turn();

    printf("orientation_logic_test: %d checks, %d failure(s)\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
