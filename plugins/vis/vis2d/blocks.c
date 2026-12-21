/**
 * @file    blocks.c
 * @brief   18. Blocks — three large pulsing blocks (low, mid, high).
 */

#include "vis2d.h"

#define BK_BANDS 12

static vis2d_state_t bk;

static int bk_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&bk, BK_BANDS, 0);
}

static int bk_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&bk);
  return 0;
}

static int bk_start(void)
{
  vis2d_state_reset(&bk);
  bk.ready = 1;
  return 0;
}

static int bk_stop(void)
{
  bk.ready = 0;
  return 0;
}

static int bk_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&bk, elapsed_ms);
  return 0;
}

static int bk_render(void)
{
  const int third = BK_BANDS / 3;
  draw_clipbox_t saved;
  int k, i;

  if (!bk.ready) return 0;

  vis2d_begin_draw(&saved);
  for (k = 0; k < 3; ++k) {
    float s = 0.0f;
    float sz, cx, a, r, g, b;

    for (i = 0; i < third; ++i) {
      s += bk.lv[k * third + i];
    }
    s /= (float) third;
    sz = 60.0f + s * 150.0f;
    cx = 140.0f + (float) k * 180.0f;

    vis2d_hue(0.02f + (float) k * 0.3f, 0.3f + s * 0.6f, &a, &r, &g, &b);
    vis2d_box(cx - sz * 0.5f, 240.0f - sz * 0.5f, sz, sz, a, r, g, b);
    vis2d_box(cx - sz * 0.25f, 240.0f - sz * 0.25f,
              sz * 0.5f, sz * 0.5f, 0.9f, r, g, b);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_blocks_driver, 0,
             "Blocks", "Three pulsing blocks for low, mid, and high notes", bk)
