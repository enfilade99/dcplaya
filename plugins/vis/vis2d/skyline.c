/**
 * @file    skyline.c
 * @brief   14. Skyline — 6 receding spectrum history rows in perspective.
 */

#include "vis2d.h"

#define SK_BANDS 16
#define SK_ROWS  6

static vis2d_state_t sk;
static float         sk_hist[SK_ROWS][SK_BANDS];
static int           sk_count;
static float         sk_hacc;

static int sk_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&sk, SK_BANDS, 0);
}

static int sk_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&sk);
  return 0;
}

static int sk_start(void)
{
  vis2d_state_reset(&sk);
  memset(sk_hist, 0, sizeof(sk_hist));
  sk_count = 0;
  sk_hacc = 0.0f;
  sk.ready = 1;
  return 0;
}

static int sk_stop(void)
{
  sk.ready = 0;
  return 0;
}

static int sk_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  float dt;
  int i, k;

  (void) vp;
  (void) proj;
  dt = vis2d_state_update(&sk, elapsed_ms);
  if (!sk.ready) return 0;

  /* Same scroll speed regardless of frame rate */
  sk_hacc += dt * 30.0f;
  if (sk_hacc >= 3.0f) {
    sk_hacc = 0.0f;
    for (k = SK_ROWS - 1; k > 0; --k) {
      for (i = 0; i < SK_BANDS; ++i) {
        sk_hist[k][i] = sk_hist[k - 1][i];
      }
    }
    for (i = 0; i < SK_BANDS; ++i) {
      sk_hist[0][i] = sk.lv[i];
    }
    if (sk_count < SK_ROWS) ++sk_count;
  }

  return 0;
}

static int sk_render(void)
{
  draw_clipbox_t saved;
  int k, i;

  if (!sk.ready) return 0;

  vis2d_begin_draw(&saved);
  for (k = sk_count - 1; k >= 0; --k) {
    float sc = 1.0f - (float) k * 0.11f;
    float w = 520.0f * sc / (float) SK_BANDS;
    float x0 = 320.0f - 260.0f * sc;
    float base = 430.0f - (float) k * 44.0f;
    float a, r, g, b;

    vis2d_hue(0.35f + (float) k * 0.07f, 1.0f - (float) k * 0.14f,
              &a, &r, &g, &b);
    for (i = 0; i < SK_BANDS; ++i) {
      float h = 3.0f + sk_hist[k][i] * 150.0f * sc;
      vis2d_grad_v(x0 + (float) i * w, base - h, w - 2.0f, h,
                   a, r, g, b,
                   a * 0.4f, r * 0.4f, g * 0.4f, b * 0.4f);
    }
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_skyline_driver, &vis2d_stars_driver,
             "Skyline", "Receding spectrum history rows", sk)
