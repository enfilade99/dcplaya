/**
 * @file    spectrum_line.c
 * @brief   4. Spectrum line — smooth glowing curve with soft fill underneath.
 */

#include "vis2d.h"

#define SL_BANDS 24
#define SL_STEPS 4

static vis2d_state_t sl;

static int sl_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&sl, SL_BANDS, 0);
}

static int sl_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&sl);
  return 0;
}

static int sl_start(void)
{
  vis2d_state_reset(&sl);
  sl.ready = 1;
  return 0;
}

static int sl_stop(void)
{
  sl.ready = 0;
  return 0;
}

static int sl_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&sl, elapsed_ms);
  return 0;
}

static int sl_render(void)
{
  const float seg = 600.0f / (float) ((SL_BANDS - 1) * SL_STEPS);
  float x = 20.0f;
  draw_clipbox_t saved;
  int i, k;

  if (!sl.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < SL_BANDS - 1; ++i) {
    float l0 = sl.lv[i];
    float l1 = sl.lv[i + 1];

    for (k = 0; k < SL_STEPS; ++k) {
      float f = (float) k / (float) SL_STEPS;
      /* Smoothstep interpolation between neighbouring bands */
      float s = f * f * (3.0f - 2.0f * f);
      float l = l0 + (l1 - l0) * s;
      float y = 420.0f - l * 300.0f;
      float a, r, g, b;

      vis2d_hue(0.55f + (x / VIS2D_WIDTH) * 0.4f, 1.0f, &a, &r, &g, &b);
      vis2d_box(x, y - 7.0f, seg + 1.0f, 14.0f, 0.18f, r, g, b);
      vis2d_box(x, y - 2.0f, seg + 1.0f,  4.0f, 1.00f, r, g, b);
      vis2d_grad_v(x, y + 2.0f, seg + 1.0f, 420.0f - y,
                   0.22f, r, g, b,
                   0.00f, r, g, b);
      x += seg;
    }
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_line_driver, &vis2d_rings_driver,
             "Spectrum line", "Smooth glowing curve with soft fill", sl)
