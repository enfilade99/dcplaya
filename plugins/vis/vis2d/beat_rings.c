/**
 * @file    beat_rings.c
 * @brief   5. Beat rings — rings burst from the center on bass beats.
 */

#include "vis2d.h"

#define BR_BANDS    12
#define BR_MAX      6
#define BR_CIRCLE_N 40

typedef struct {
  float r;
  float a;
  float h;
} beat_ring_t;

static vis2d_state_t br;
static beat_ring_t   br_rings[BR_MAX];
static int           br_count;
static float         br_bavg;
static float         br_bwait;
static float         br_cs[BR_CIRCLE_N];
static float         br_sn[BR_CIRCLE_N];
static int           br_tables_ok;

static void br_build_tables(void)
{
  int i;
  if (br_tables_ok) return;
  for (i = 0; i < BR_CIRCLE_N; ++i) {
    float rad = ((float) i * (2.0f * (float) MF_PI)) / (float) BR_CIRCLE_N;
    br_cs[i] = Cos(rad);
    br_sn[i] = Sin(rad);
  }
  br_tables_ok = 1;
}

static int br_init(any_driver_t * d)
{
  (void) d;
  br_build_tables();
  return vis2d_state_init(&br, BR_BANDS, 0);
}

static int br_shutdown(any_driver_t * d)
{
  (void) d;
  vis2d_state_shutdown(&br);
  return 0;
}

static int br_start(void)
{
  vis2d_state_reset(&br);
  br_count = 0;
  br_bavg = 0.0f;
  br_bwait = 0.0f;
  br.ready = 1;
  return 0;
}

static int br_stop(void)
{
  br.ready = 0;
  return 0;
}

static int br_process(viewport_t * vp, matrix_t proj, int elapsed_ms)
{
  float dt, bass;
  int i = 0;

  (void) vp;
  (void) proj;
  dt = vis2d_state_update(&br, elapsed_ms);
  if (!br.ready) return 0;

  /* Beat detector: bass jumps clearly above its recent average */
  bass = (br.lv[0] + br.lv[1] + br.lv[2]) * (1.0f / 3.0f);
  br_bavg = br_bavg * 0.92f + bass * 0.08f;
  br_bwait -= dt;

  if (bass > br_bavg * 1.25f + 0.06f && br_bwait <= 0.0f && br_count < BR_MAX) {
    br_rings[br_count].r = 20.0f;
    br_rings[br_count].a = 0.95f;
    br_rings[br_count].h = br.t * 0.07f;
    ++br_count;
    br_bwait = 0.18f;
  }

  while (i < br_count) {
    br_rings[i].r += 260.0f * dt;
    br_rings[i].a -= 0.55f * dt;
    if (br_rings[i].a <= 0.0f || br_rings[i].r > 420.0f) {
      br_rings[i] = br_rings[--br_count];
    } else {
      ++i;
    }
  }
  return 0;
}

static int br_render(void)
{
  draw_clipbox_t saved;
  float core;
  int i, k;

  if (!br.ready) return 0;

  vis2d_begin_draw(&saved);
  for (i = 0; i < br_count; ++i) {
    float rad = br_rings[i].r;
    float a, r, g, b;

    vis2d_hue(br_rings[i].h, br_rings[i].a, &a, &r, &g, &b);
    for (k = 0; k < BR_CIRCLE_N; ++k) {
      float x = 320.0f + br_cs[k] * rad - 2.0f;
      float y = 240.0f + br_sn[k] * rad * 0.85f - 2.0f;
      vis2d_box(x, y, 4.0f, 4.0f, a, r, g, b);
    }
  }

  /* Soft core breathing with the music */
  core = 10.0f + br.loud * 40.0f;
  vis2d_box(320.0f - core, 240.0f - core * 0.85f,
            core * 2.0f, core * 1.7f,
            0.25f + br.loud * 0.4f, 1.0f, 1.0f, 1.0f);
  vis2d_end_draw(&saved);
  return 0;
}

VIS2D_DRIVER(vis2d_rings_driver, &vis2d_edges_driver,
             "Beat rings", "Rings expanding from center on bass beats", br)
