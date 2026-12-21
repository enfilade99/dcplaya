/**
 * @file    top_bottom.c
 * @brief   6. Top and bottom — 32 mirrored edge bars along top and bottom.
 */

#include "vis2d.h"

#define TB_BANDS 32

static vis2d_state_t tb;

static int tb_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&tb, TB_BANDS, 0);
}

static int tb_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&tb);
  return 0;
}

static int tb_start(void)
{
  vis2d_state_reset(&tb);
  tb.ready = 1;
  return 0;
}

static int tb_stop(void)
{
  tb.ready = 0;
  return 0;
}

static int tb_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&tb, elapsed_ms);
  return 0;
}

static int tb_render(void)
{
  const float w = VIS2D_WIDTH / (float) TB_BANDS;
  draw_clipbox_t saved;
  int i;

  if (!tb.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < TB_BANDS; ++i) {
    float h = 3.0f + tb.lv[i] * 110.0f;
    float a, r, g, b;

    vis2d_hue(0.5f + ((float) (i + 1) / (float) TB_BANDS) * 0.3f, 0.85f,
              &a, &r, &g, &b);

    vis2d_grad_v((float) i * w, 0.0f, w - 2.0f, h,
                 a, r, g, b,
                 0.1f, r, g, b);

    vis2d_grad_v(VIS2D_WIDTH - (float) (i + 1) * w, VIS2D_HEIGHT - h,
                 w - 2.0f, h,
                 0.1f, r, g, b,
                 a, r, g, b);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_edges_driver, &vis2d_bars_driver,
             "Top and bottom", "Mirrored bars along the top and bottom edges", tb)
