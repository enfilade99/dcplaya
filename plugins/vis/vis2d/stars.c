/**
 * @file    stars.c
 * @brief   15. Stars — 44 stars flying outward with a beating center square.
 */

#include "vis2d.h"

#define ST_BANDS 8
#define ST_COUNT 44

typedef struct {
  float ang;
  float d;
  float sp;
} vis2d_star_t;

static vis2d_state_t st;
static vis2d_star_t  st_list[ST_COUNT];
static unsigned int  st_rng = 0x9E3779B9u;

/* Tiny self-contained xorshift32 PRNG returning [0..1] (no libc rand()) */
static float st_randf(void)
{
  unsigned int x = st_rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  st_rng = x;
  return (float) (x & 0xFFFFu) * (1.0f / 65535.0f);
}

static void st_seed_stars(void)
{
  int i;
  st_rng = 0x9E3779B9u;
  for (i = 0; i < ST_COUNT; ++i) {
    st_list[i].ang = st_randf() * 360.0f;
    st_list[i].d   = st_randf() * 300.0f;
    st_list[i].sp  = 0.5f + st_randf();
  }
}

static int st_init(any_driver_t * d)
{
  (void) d;
  st_seed_stars();
  return vis2d_state_init(&st, ST_BANDS, 0);
}

static int st_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&st);
  return 0;
}

static int st_start(void)
{
  vis2d_state_reset(&st);
  st_seed_stars();
  st.ready = 1;
  return 0;
}

static int st_stop(void)
{
  st.ready = 0;
  return 0;
}

static int st_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  float dt, push;
  int i;

  (void) vp;
  (void) proj;
  dt = vis2d_state_update(&st, elapsed_ms);
  if (!st.ready) return 0;

  push = 1.5f + st.loud * 14.0f;
  for (i = 0; i < ST_COUNT; ++i) {
    st_list[i].d += st_list[i].sp * push * dt * 30.0f;
    if (st_list[i].d > 420.0f) {
      st_list[i].d   = 8.0f + st_randf() * 30.0f;
      st_list[i].ang = st_randf() * 360.0f;
    }
  }
  return 0;
}

static int st_render(void)
{
  draw_clipbox_t saved;
  float c;
  int i;

  if (!st.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < ST_COUNT; ++i) {
    float rad = st_list[i].ang * VIS2D_DEG2RAD;
    float d = st_list[i].d;
    float x = 320.0f + Cos(rad) * d;
    float y = 240.0f + Sin(rad) * d * 0.75f;
    float sz = 2.0f + d * (1.0f / 60.0f);
    float br = 0.35f + d * (1.0f / 500.0f);

    if (br > 1.0f) br = 1.0f;
    vis2d_box(x, y, sz, sz, br, 1.0f, 1.0f, 1.0f);
  }

  /* Center square beats with the low notes */
  c = 14.0f + st.lv[0] * 60.0f;
  vis2d_box(320.0f - c * 0.5f, 240.0f - c * 0.5f,
            c, c, 0.5f, 0.6f, 0.8f, 1.0f);
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_stars_driver, &vis2d_tiles_driver,
             "Stars", "Starfield rushing out with the loudness", st)
