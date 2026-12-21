/**
 * @file    hifi_lights.c
 * @brief   8. Hi-fi lights — 16 LED columns (12 segments) with peak light.
 */

#include "vis2d.h"

#define HL_BANDS 16
#define HL_SEGS  12

static vis2d_state_t hl;

static int hl_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&hl, HL_BANDS, 0);
}

static int hl_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&hl);
  return 0;
}

static int hl_start(void)
{
  vis2d_state_reset(&hl);
  hl.ready = 1;
  return 0;
}

static int hl_stop(void)
{
  hl.ready = 0;
  return 0;
}

static int hl_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&hl, elapsed_ms);
  return 0;
}

static int hl_render(void)
{
  const float w = 560.0f / (float) HL_BANDS;
  draw_clipbox_t saved;
  int i, s;

  if (!hl.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < HL_BANDS; ++i) {
    float x = 40.0f + (float) i * w;
    int lit = (int) (hl.lv[i] * (float) HL_SEGS + 0.5f);
    int p = (int) (hl.pk[i] * (float) HL_SEGS + 0.5f);

    if (lit > HL_SEGS) lit = HL_SEGS;
    if (p > HL_SEGS) p = HL_SEGS;

    for (s = 1; s <= lit; ++s) {
      float y = 440.0f - (float) s * 26.0f;
      if (s > 10) {
        vis2d_box(x, y, w - 4.0f, 22.0f, 0.95f, 1.0f, 0.15f, 0.1f);
      } else if (s > 7) {
        vis2d_box(x, y, w - 4.0f, 22.0f, 0.95f, 1.0f, 0.9f, 0.1f);
      } else {
        vis2d_box(x, y, w - 4.0f, 22.0f, 0.95f, 0.2f, 0.95f, 0.3f);
      }
    }

    if (p > lit && p > 0) {
      vis2d_box(x, 440.0f - (float) p * 26.0f,
                w - 4.0f, 22.0f, 0.5f, 1.0f, 1.0f, 1.0f);
    }
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_led_driver, &vis2d_center_driver,
             "Hi-fi lights", "LED segment columns with peak hold", hl)
