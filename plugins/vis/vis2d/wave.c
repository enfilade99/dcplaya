/**
 * @file    wave.c
 * @brief   10. Wave — 80 PCM vertical wave bars extending from y = 240.
 */

#include "vis2d.h"

#define WV_BANDS 8
#define WV_PCM   80

static vis2d_state_t wv;

static int wv_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&wv, WV_BANDS, WV_PCM);
}

static int wv_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&wv);
  return 0;
}

static int wv_start(void)
{
  vis2d_state_reset(&wv);
  wv.ready = 1;
  return 0;
}

static int wv_stop(void)
{
  wv.ready = 0;
  return 0;
}

static int wv_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&wv, elapsed_ms);
  return 0;
}

static int wv_render(void)
{
  const float w = VIS2D_WIDTH / (float) WV_PCM;
  draw_clipbox_t saved;
  int i;

  if (!wv.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < WV_PCM; ++i) {
    float s = wv.pcm[i];
    float abss = (s < 0.0f) ? -s : s;
    float h = s * 200.0f;
    float x = (float) i * w;
    float a, r, g, b;

    vis2d_hue(0.5f + abss * 0.5f, 0.85f, &a, &r, &g, &b);
    if (h >= 0.0f) {
      vis2d_box(x, 240.0f, w - 1.0f, h + 2.0f, a, r, g, b);
    } else {
      vis2d_box(x, 240.0f + h, w - 1.0f, 2.0f - h, a, r, g, b);
    }
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_wave_driver, &vis2d_meters_driver,
             "Wave", "Vertical rainbow bars driven by PCM waveform", wv)
