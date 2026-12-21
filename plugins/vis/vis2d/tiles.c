/**
 * @file    tiles.c
 * @brief   16. Tiles — 12x6 glowing tile matrix sweeping in hue.
 */

#include "vis2d.h"

#define TL_BANDS 12
#define TL_ROWS  6

static vis2d_state_t tl;

static int tl_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&tl, TL_BANDS, 0);
}

static int tl_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&tl);
  return 0;
}

static int tl_start(void)
{
  vis2d_state_reset(&tl);
  tl.ready = 1;
  return 0;
}

static int tl_stop(void)
{
  tl.ready = 0;
  return 0;
}

static int tl_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&tl, elapsed_ms);
  return 0;
}

static int tl_render(void)
{
  const float w = VIS2D_WIDTH / (float) TL_BANDS;
  const float h = VIS2D_HEIGHT / (float) TL_ROWS;
  draw_clipbox_t saved;
  int i, k;

  if (!tl.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < TL_BANDS; ++i) {
    float l = tl.lv[i];
    for (k = 1; k <= TL_ROWS; ++k) {
      float need = ((float) k - 0.5f) / (float) TL_ROWS;
      float al = (l - need) * 3.0f + 0.35f;
      if (al > 0.06f) {
        float a, r, g, b;
        if (al > 0.9f) al = 0.9f;
        vis2d_hue(0.6f - (float) k * 0.09f + tl.t * 0.03f, al,
                  &a, &r, &g, &b);
        vis2d_box((float) i * w + 2.0f,
                  VIS2D_HEIGHT - (float) k * h + 2.0f,
                  w - 4.0f, h - 4.0f,
                  a, r, g, b);
      }
    }
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_tiles_driver, &vis2d_dots_driver,
             "Tiles", "Glowing tile grid sweeping in hue", tl)
