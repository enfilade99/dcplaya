/**
 * @file    classic_bars.c
 * @brief   1. Classic bars — 24 spectrum bars with falling white peak caps.
 */

#include "vis2d.h"

#define CB_BANDS 24

static vis2d_state_t cb;

static int cb_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&cb, CB_BANDS, 0);
}

static int cb_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&cb);
  return 0;
}

static int cb_start(void)
{
  vis2d_state_reset(&cb);
  cb.ready = 1;
  return 0;
}

static int cb_stop(void)
{
  cb.ready = 0;
  return 0;
}

static int cb_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&cb, elapsed_ms);
  return 0;
}

static int cb_render(void)
{
  const float w = 560.0f / (float) CB_BANDS;
  draw_clipbox_t saved;
  int i;

  if (!cb.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < CB_BANDS; ++i) {
    float l = cb.lv[i];
    float h = 4.0f + l * 300.0f;
    float x = 40.0f + (float) i * w;
    float a, r, g, b;
    float py;

    vis2d_heat(l, 0.9f, &a, &r, &g, &b);
    vis2d_grad_v(x, 440.0f - h, w - 3.0f, h,
                 a, r, g, b,
                 0.9f, 0.1f, 0.8f, 0.25f);

    py = 436.0f - cb.pk[i] * 300.0f - 4.0f;
    vis2d_box(x, py, w - 3.0f, 3.0f, 0.9f, 1.0f, 1.0f, 1.0f);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_classic_driver, &vis2d_mirror_driver,
             "Classic bars", "Spectrum bars with falling peak caps", cb)
