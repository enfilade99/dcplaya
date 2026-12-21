/**
 * @file    dots.c
 * @brief   17. Dots — 24 lollipop dots with stems and white peak markers.
 */

#include "vis2d.h"

#define DT_BANDS 24

static vis2d_state_t dt;

static int dt_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&dt, DT_BANDS, 0);
}

static int dt_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&dt);
  return 0;
}

static int dt_start(void)
{
  vis2d_state_reset(&dt);
  dt.ready = 1;
  return 0;
}

static int dt_stop(void)
{
  dt.ready = 0;
  return 0;
}

static int dt_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&dt, elapsed_ms);
  return 0;
}

static int dt_render(void)
{
  const float w = 560.0f / (float) DT_BANDS;
  draw_clipbox_t saved;
  int i;

  if (!dt.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < DT_BANDS; ++i) {
    float x = 40.0f + (float) i * w + w * 0.5f;
    float y = 430.0f - dt.lv[i] * 320.0f;
    float yp = 430.0f - dt.pk[i] * 320.0f;
    float a, r, g, b;

    vis2d_hue(((float) (i + 1) / (float) DT_BANDS) * 0.8f, 1.0f,
              &a, &r, &g, &b);
    vis2d_box(x - 2.0f, y, 4.0f, 430.0f - y, 0.25f, r, g, b);
    vis2d_box(x - 7.0f, y - 7.0f, 14.0f, 14.0f, a, r, g, b);
    vis2d_box(x - 4.0f, yp - 4.0f, 8.0f, 8.0f, 0.6f, 1.0f, 1.0f, 1.0f);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_dots_driver, &vis2d_blocks_driver,
             "Dots", "Bouncing dots with stems and peak markers", dt)
