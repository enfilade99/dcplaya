/**
 * @file    orbit.c
 * @brief   12. Orbit — 24 orbiting rainbow squares with dimmer inner tails.
 */

#include "vis2d.h"

#define OB_BANDS 24

static vis2d_state_t ob;

static int ob_init(any_driver_t * d)
{
  (void) d;
  return vis2d_state_init(&ob, OB_BANDS, 0);
}

static int ob_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&ob);
  return 0;
}

static int ob_start(void)
{
  vis2d_state_reset(&ob);
  ob.ready = 1;
  return 0;
}

static int ob_stop(void)
{
  ob.ready = 0;
  return 0;
}

static int ob_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  (void) vp;
  (void) proj;
  vis2d_state_update(&ob, elapsed_ms);
  return 0;
}

static int ob_render(void)
{
  const float spin = ob.t * 20.0f;
  draw_clipbox_t saved;
  int i;

  if (!ob.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < OB_BANDS; ++i) {
    float l = ob.lv[i];
    float ang = (spin + (float) i * (360.0f / (float) OB_BANDS)) * VIS2D_DEG2RAD;
    float cs = Cos(ang);
    float sn = Sin(ang);
    float rad = 90.0f + l * 150.0f;
    float sz = 6.0f + l * 26.0f;
    float x = 320.0f + cs * rad * 1.2f;
    float y = 240.0f + sn * rad;
    float a, r, g, b;

    vis2d_hue((float) (i + 1) / (float) OB_BANDS, 0.9f, &a, &r, &g, &b);
    vis2d_box(x - sz * 0.5f, y - sz * 0.5f, sz, sz, a, r, g, b);

    /* Dimmer tail half way toward center */
    x = 320.0f + cs * rad * 0.6f;
    y = 240.0f + sn * rad * 0.5f;
    vis2d_box(x - sz * 0.25f, y - sz * 0.25f, sz * 0.5f, sz * 0.5f,
              0.45f, r, g, b);
  }
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_orbit_driver, &vis2d_rect_rings_driver,
             "Orbit", "Orbiting rainbow squares with inner tails", ob)
