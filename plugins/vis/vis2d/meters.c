/**
 * @file    meters.c
 * @brief   11. Meters — dual horizontal 30-segment VU meters with peak cursor.
 */

#include "vis2d.h"

#define MT_BANDS 16
#define MT_SEGS  30

static vis2d_state_t mt;
static float         mt_vu1;
static float         mt_vu2;
static float         mt_lo;
static float         mt_hi;

static int mt_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&mt, MT_BANDS, 0);
}

static int mt_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&mt);
  return 0;
}

static int mt_start(void)
{
  vis2d_state_reset(&mt);
  mt_vu1 = 0.0f;
  mt_vu2 = 0.0f;
  mt_lo = 0.0f;
  mt_hi = 0.0f;
  mt.ready = 1;
  return 0;
}

static int mt_stop(void)
{
  mt.ready = 0;
  return 0;
}

static int mt_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  const int half = MT_BANDS / 2;
  float dt, lo = 0.0f, hi = 0.0f, decay;
  int i;

  (void) vp;
  (void) proj;
  dt = vis2d_state_update(&mt, elapsed_ms);
  if (!mt.ready) return 0;

  for (i = 0; i < half; ++i) lo += mt.lv[i];
  for (i = half; i < MT_BANDS; ++i) hi += mt.lv[i];
  lo /= (float) half;
  hi /= (float) (MT_BANDS - half);
  mt_lo = lo;
  mt_hi = hi;

  /* Frame-rate-independent peak fall (matches 0.01/frame at 30 fps) */
  decay = 0.30f * dt;
  mt_vu1 = mt_vu1 - decay;
  if (lo > mt_vu1) mt_vu1 = lo;
  if (mt_vu1 < 0.0f) mt_vu1 = 0.0f;
  if (mt_vu1 > 1.0f) mt_vu1 = 1.0f;

  mt_vu2 = mt_vu2 - decay;
  if (hi > mt_vu2) mt_vu2 = hi;
  if (mt_vu2 < 0.0f) mt_vu2 = 0.0f;
  if (mt_vu2 > 1.0f) mt_vu2 = 1.0f;

  return 0;
}

static void mt_draw_meter(float y, float l, float p)
{
  int lit = (int) (l * (float) MT_SEGS + 0.5f);
  int pidx = (int) (p * (float) (MT_SEGS - 1));
  int s;
  float px;

  if (lit > MT_SEGS) lit = MT_SEGS;
  if (pidx < 0) pidx = 0;
  if (pidx >= MT_SEGS) pidx = MT_SEGS - 1;

  vis2d_box(60.0f, y - 6.0f, 520.0f, 62.0f, 0.45f, 0.0f, 0.0f, 0.0f);
  for (s = 1; s <= MT_SEGS; ++s) {
    float x = 66.0f + (float) (s - 1) * 17.0f;
    if (s <= lit) {
      float a, r, g, b;
      vis2d_heat((float) (s - 1) / (float) (MT_SEGS - 1), 0.95f,
                 &a, &r, &g, &b);
      vis2d_box(x, y, 13.0f, 50.0f, a, r, g, b);
    } else {
      vis2d_box(x, y, 13.0f, 50.0f, 0.35f, 0.2f, 0.2f, 0.2f);
    }
  }
  px = 66.0f + (float) pidx * 17.0f;
  vis2d_box(px, y - 3.0f, 13.0f, 56.0f, 0.9f, 1.0f, 1.0f, 1.0f);
}

static int mt_render(void)
{
  draw_clipbox_t saved;

  if (!mt.ready) return 0;

  vis2d_begin_draw(&saved);
  mt_draw_meter(190.0f, mt_lo, mt_vu1);
  mt_draw_meter(270.0f, mt_hi, mt_vu2);
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_meters_driver, &vis2d_orbit_driver,
             "Meters", "Dual horizontal VU meters with peak cursor", mt)
