/**
 * @file    oscilloscope.c
 * @brief   3. Oscilloscope — 96-sample PCM waveform line with soft glow.
 */

#include "vis2d.h"

#define SC_BANDS 8
#define SC_PCM   96

static vis2d_state_t sc;

static int sc_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&sc, SC_BANDS, SC_PCM);
}

static int sc_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&sc);
  return 0;
}

static int sc_start(void)
{
  vis2d_state_reset(&sc);
  sc.ready = 1;
  return 0;
}

static int sc_stop(void)
{
  sc.ready = 0;
  return 0;
}

static int sc_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&sc, elapsed_ms);
  return 0;
}

static int sc_render(void)
{
  const float w = VIS2D_WIDTH / (float) SC_PCM;
  draw_clipbox_t saved;
  int i;

  if (!sc.ready) return 0;

  vis2d_begin_draw(&saved);
  vis2d_box(0.0f, 239.0f, VIS2D_WIDTH, 2.0f, 0.35f, 0.2f, 1.0f, 0.4f);

  for (i = 0; i < SC_PCM; ++i) {
    float x = (float) i * w;
    float y = 240.0f + sc.pcm[i] * 190.0f;

    vis2d_box(x, y - 6.0f, w, 12.0f, 0.25f, 0.2f, 1.0f, 0.4f);
    vis2d_box(x, y - 2.0f, w,  4.0f, 1.00f, 0.6f, 1.0f, 0.7f);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_scope_driver, &vis2d_line_driver,
             "Oscilloscope", "Live waveform line from PCM audio", sc)
