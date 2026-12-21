/**
 * @file    mirror_bars.c
 * @brief   2. Mirror bars — 28 rainbow bars mirrored up and down from center.
 */

#include "vis2d.h"

#define MB_BANDS 28

static vis2d_state_t mb;

static int mb_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&mb, MB_BANDS, 0);
}

static int mb_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&mb);
  return 0;
}

static int mb_start(void)
{
  vis2d_state_reset(&mb);
  mb.ready = 1;
  return 0;
}

static int mb_stop(void)
{
  mb.ready = 0;
  return 0;
}

static int mb_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&mb, elapsed_ms);
  return 0;
}

static int mb_render(void)
{
  const float w = 560.0f / (float) MB_BANDS;
  draw_clipbox_t saved;
  int i;

  if (!mb.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < MB_BANDS; ++i) {
    float l = mb.lv[i];
    float h = 2.0f + l * 170.0f;
    float x = 40.0f + (float) i * w;
    float a, r, g, b;

    vis2d_hue(((float) (i + 1) / (float) MB_BANDS) * 0.8f, 0.9f,
              &a, &r, &g, &b);
    vis2d_grad_v(x, 240.0f - h, w - 3.0f, h,
                 0.25f, r, g, b,
                 a, r, g, b);
    vis2d_grad_v(x, 240.0f, w - 3.0f, h,
                 a, r, g, b,
                 0.25f, r, g, b);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_mirror_driver, &vis2d_scope_driver,
             "Mirror bars", "Bars mirrored up and down from the center", mb)
