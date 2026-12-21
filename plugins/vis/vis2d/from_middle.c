/**
 * @file    from_middle.c
 * @brief   9. From the middle — 20 rainbow bars mirrored outwards from center.
 */

#include "vis2d.h"

#define FM_BANDS 20

static vis2d_state_t fm;

static int fm_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&fm, FM_BANDS, 0);
}

static int fm_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&fm);
  return 0;
}

static int fm_start(void)
{
  vis2d_state_reset(&fm);
  fm.ready = 1;
  return 0;
}

static int fm_stop(void)
{
  fm.ready = 0;
  return 0;
}

static int fm_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&fm, elapsed_ms);
  return 0;
}

static int fm_render(void)
{
  const float w = 300.0f / (float) FM_BANDS;
  draw_clipbox_t saved;
  int i;

  if (!fm.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < FM_BANDS; ++i) {
    float l = fm.lv[i];
    float h = 4.0f + l * 300.0f;
    float d = (float) i * w;
    float a, r, g, b;

    vis2d_hue(0.55f + ((float) (i + 1) / (float) FM_BANDS) * 0.45f, 0.9f,
              &a, &r, &g, &b);

    vis2d_grad_v(320.0f + d, 440.0f - h, w - 2.0f, h,
                 a, r, g, b, 0.3f, r, g, b);
    vis2d_grad_v(320.0f - d - w, 440.0f - h, w - 2.0f, h,
                 a, r, g, b, 0.3f, r, g, b);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_center_driver, &vis2d_wave_driver,
             "From the middle", "Spectrum bars mirrored outward from center", fm)
