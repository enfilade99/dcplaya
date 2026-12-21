/**
 * @file    rings.c
 * @brief   13. Rings — 7 nested rectangular frames pulsing with the music.
 */

#include "vis2d.h"

#define RG_BANDS 7

static vis2d_state_t rg;

static int rg_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&rg, RG_BANDS, 0);
}

static int rg_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&rg);
  return 0;
}

static int rg_start(void)
{
  vis2d_state_reset(&rg);
  rg.ready = 1;
  return 0;
}

static int rg_stop(void)
{
  rg.ready = 0;
  return 0;
}

static int rg_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&rg, elapsed_ms);
  return 0;
}

static void rg_draw_ring(float hw, float hh, float t,
                         float a, float r, float g, float b)
{
  vis2d_box(320.0f - hw, 240.0f - hh, hw * 2.0f, t, a, r, g, b);
  vis2d_box(320.0f - hw, 240.0f + hh - t, hw * 2.0f, t, a, r, g, b);
  vis2d_box(320.0f - hw, 240.0f - hh, t, hh * 2.0f, a, r, g, b);
  vis2d_box(320.0f + hw - t, 240.0f - hh, t, hh * 2.0f, a, r, g, b);
}

static int rg_render(void)
{
  draw_clipbox_t saved;
  int i;

  if (!rg.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < RG_BANDS; ++i) {
    float l = rg.lv[i];
    float hw = 30.0f + (float) i * 34.0f + l * 40.0f;
    float a, r, g, b;

    vis2d_hue(((float) (i + 1) / (float) RG_BANDS) * 0.7f + rg.t * 0.05f,
              0.25f + l * 0.7f, &a, &r, &g, &b);
    rg_draw_ring(hw, hw * 0.72f, 3.0f + l * 10.0f, a, r, g, b);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_rect_rings_driver, &vis2d_skyline_driver,
             "Rings", "Concentric pulsing rectangular frames", rg)
