/**
 * @file    bars.c
 * @brief   7. Bars — 24 heat-gradient spectrum bars without peak caps.
 */

#include "vis2d.h"

#define BR2_BANDS 24

static vis2d_state_t br2;

static int br2_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&br2, BR2_BANDS, 0);
}

static int br2_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&br2);
  return 0;
}

static int br2_start(void)
{
  vis2d_state_reset(&br2);
  br2.ready = 1;
  return 0;
}

static int br2_stop(void)
{
  br2.ready = 0;
  return 0;
}

static int br2_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&br2, elapsed_ms);
  return 0;
}

static int br2_render(void)
{
  const float w = 560.0f / (float) BR2_BANDS;
  draw_clipbox_t saved;
  int i;

  if (!br2.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < BR2_BANDS; ++i) {
    float l = br2.lv[i];
    float h = 4.0f + l * 300.0f;
    float x = 40.0f + (float) i * w;
    float a, r, g, b;

    vis2d_heat(l, 0.9f, &a, &r, &g, &b);
    vis2d_grad_v(x, 440.0f - h, w - 3.0f, h,
                 a, r, g, b,
                 0.9f, 0.1f, 0.8f, 0.25f);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_bars_driver, &vis2d_led_driver,
             "Bars", "Heat-gradient spectrum bars", br2)
