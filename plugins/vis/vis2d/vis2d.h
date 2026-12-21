/**
 * @file    vis2d.h
 * @brief   DCPlaya native 2D visualizers plugin (60 fps C port of radio_vis.lua).
 *
 * Moves the 6 core 2D visualizers out of the slow ~20 fps Lua loop into a
 * compiled DCPlaya visual plugin (.lez) that draws straight to the Dreamcast
 * PowerVR Tile Accelerator via draw_box1 / draw_box2v.
 *
 * Built on DCPlaya by Benjamin Gerard (ben) and Vincent Penne (vincentp).
 * Requires no changes to the main DCPlaya program.
 */

#ifndef _VIS2D_H_
#define _VIS2D_H_

#include <stdlib.h>
#include <string.h>
#include "dcplaya/config.h"
#include "math_float.h"
#include "vis_driver.h"
#include "fft.h"
#include "draw/box.h"
#include "draw/gc.h"
#include "draw/clipping.h"

/* Screen dimensions and Z depth.
 * radio_z in lua/radio.lua is 400 and radio_vis_create() uses radio_z - 80,
 * so z = 320 sits cleanly behind the player UI and in front of the background. */
#define VIS2D_WIDTH   640.0f
#define VIS2D_HEIGHT  480.0f
#define VIS2D_Z       320.0f

#define VIS2D_MAX_BANDS 64
#define VIS2D_MAX_PCM   256
#define VIS2D_DEG2RAD   0.01745329252f

/* ---------------------------------------------------------------------- */
/* Audio analysis state (matches lua/radio_vis.lua)                       */
/* ---------------------------------------------------------------------- */

typedef struct {
  int n;                        /* Number of frequency bands (1..64)      */
  int pcm_n;                    /* Number of PCM samples (0..256)         */
  fftbands_t * bands;           /* DCPlaya FFT band analyser              */
  float lv[VIS2D_MAX_BANDS];    /* Smoothed band levels (0..1)            */
  float pk[VIS2D_MAX_BANDS];    /* Slowly falling peak caps (0..1)        */
  float pcm[VIS2D_MAX_PCM];     /* Normalized PCM samples (-1..1)         */
  float top;                    /* Adaptive auto-gain ceiling             */
  float loud;                   /* Average band level (0..1)              */
  float t;                      /* Elapsed seconds since start            */
  float dt;                     /* Clamped frame delta in seconds         */
  int ready;                    /* Non-zero while active                  */
} vis2d_state_t;

int   vis2d_state_init(vis2d_state_t * s, int bands, int pcm_samples);
void  vis2d_state_shutdown(vis2d_state_t * s);
void  vis2d_state_reset(vis2d_state_t * s);
float vis2d_state_update(vis2d_state_t * s, int elapsed_ms);

/* ---------------------------------------------------------------------- */
/* Colour & drawing helpers (exact ports of rv_heat / rv_hue / rv_box)    */
/* ---------------------------------------------------------------------- */

void vis2d_heat(float x, float a, float * out_a, float * out_r,
                float * out_g, float * out_b);

void vis2d_hue(float x, float a, float * out_a, float * out_r,
               float * out_g, float * out_b);

/* Save/set full-screen 640x480 clipbox for the duration of a frame. */
void vis2d_begin_draw(draw_clipbox_t * saved);
void vis2d_end_draw(const draw_clipbox_t * saved);

static inline void vis2d_box(float x, float y, float w, float h,
                             float a, float r, float g, float b)
{
  if (w > 0.0f && h > 0.0f && a > 0.0f) {
    draw_box1(x, y, x + w, y + h, VIS2D_Z, a, r, g, b);
  }
}

static inline void vis2d_grad_v(float x, float y, float w, float h,
                                float a1, float r1, float g1, float b1,
                                float a2, float r2, float g2, float b2)
{
  if (w > 0.0f && h > 0.0f) {
    draw_box2v(x, y, x + w, y + h, VIS2D_Z,
               a1, r1, g1, b1, a2, r2, g2, b2);
  }
}

/* ---------------------------------------------------------------------- */
/* Driver registration macro                                              */
/* ---------------------------------------------------------------------- */

#define VIS2D_DRIVER(SYM, NEXT, NAME, DESC, PFX)                          \
  static int PFX##_opaque(void) { return 0; }                             \
  static driver_option_t * PFX##_options(any_driver_t * d, int i,         \
                                         driver_option_t * o)             \
  { (void) d; (void) i; return o; }                                       \
  vis_driver_t SYM = {                                                    \
    {                                                                     \
      (any_driver_t *) (NEXT), VIS_DRIVER, 0x0100, NAME,                  \
      "DCPlaya\0", DESC, 0,                                               \
      PFX##_init, PFX##_shutdown, PFX##_options, 0, 0, 0                  \
    },                                                                    \
    PFX##_start, PFX##_stop, PFX##_process,                               \
    PFX##_opaque, PFX##_render                                            \
  };

/* Linked list of all 18 drivers inside vis2d.lez */
extern vis_driver_t vis2d_classic_driver;
extern vis_driver_t vis2d_mirror_driver;
extern vis_driver_t vis2d_scope_driver;
extern vis_driver_t vis2d_line_driver;
extern vis_driver_t vis2d_rings_driver;
extern vis_driver_t vis2d_edges_driver;
extern vis_driver_t vis2d_bars_driver;
extern vis_driver_t vis2d_led_driver;
extern vis_driver_t vis2d_center_driver;
extern vis_driver_t vis2d_wave_driver;
extern vis_driver_t vis2d_meters_driver;
extern vis_driver_t vis2d_orbit_driver;
extern vis_driver_t vis2d_rect_rings_driver;
extern vis_driver_t vis2d_skyline_driver;
extern vis_driver_t vis2d_stars_driver;
extern vis_driver_t vis2d_tiles_driver;
extern vis_driver_t vis2d_dots_driver;
extern vis_driver_t vis2d_blocks_driver;

#endif /* _VIS2D_H_ */
