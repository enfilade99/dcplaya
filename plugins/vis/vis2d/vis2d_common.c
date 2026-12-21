/**
 * @file    vis2d_common.c
 * @brief   Shared audio smoothing, colour ramps, clipbox helpers, and
 *          plugin entry point (lef_main) for DCPlaya 2D visualizers.
 *
 * Built on DCPlaya by Benjamin Gerard (ben) and Vincent Penne (vincentp).
 */

#include "vis2d.h"

/* ---------------------------------------------------------------------- */
/* Colour helpers                                                         */
/* ---------------------------------------------------------------------- */

/* Colour stops for a level: green -> yellow -> red (exact port of rv_heat) */
void vis2d_heat(float x, float a, float * out_a, float * out_r,
                float * out_g, float * out_b)
{
  if (x < 0.0f) x = 0.0f;
  if (x > 1.0f) x = 1.0f;
  *out_a = a;
  if (x < 0.5f) {
    *out_r = 0.15f + 1.7f * x;
    *out_g = 1.0f;
    *out_b = 0.25f - 0.3f * x;
  } else {
    *out_r = 1.0f;
    *out_g = 1.0f - 1.7f * (x - 0.5f);
    *out_b = 0.10f;
  }
}

/* Rainbow ramp with 0.1 floor (exact port of rv_hue) */
void vis2d_hue(float x, float a, float * out_a, float * out_r,
               float * out_g, float * out_b)
{
  float k, f;
  int s;
  x -= (float)(int)x;
  if (x < 0.0f) x += 1.0f;
  k = x * 6.0f;
  s = (int)k;
  f = k - (float)s;
  *out_a = a;
  switch (s) {
  case 0:  *out_r = 1.0f;     *out_g = f;        *out_b = 0.1f;     break;
  case 1:  *out_r = 1.0f - f; *out_g = 1.0f;     *out_b = 0.1f;     break;
  case 2:  *out_r = 0.1f;     *out_g = 1.0f;     *out_b = f;        break;
  case 3:  *out_r = 0.1f;     *out_g = 1.0f - f; *out_b = 1.0f;     break;
  case 4:  *out_r = f;        *out_g = 0.1f;     *out_b = 1.0f;     break;
  default: *out_r = 1.0f;     *out_g = 0.1f;     *out_b = 1.0f - f; break;
  }
}

/* ---------------------------------------------------------------------- */
/* Clipbox guard                                                          */
/* ---------------------------------------------------------------------- */

void vis2d_begin_draw(draw_clipbox_t * saved)
{
  draw_get_clipping(saved);
  draw_set_clipping4(0.0f, 0.0f, VIS2D_WIDTH, VIS2D_HEIGHT);
}

void vis2d_end_draw(const draw_clipbox_t * saved)
{
  draw_set_clipping(saved);
}

/* ---------------------------------------------------------------------- */
/* Audio state                                                            */
/* ---------------------------------------------------------------------- */

int vis2d_state_init(vis2d_state_t * s, int bands, int pcm_samples)
{
  memset(s, 0, sizeof(*s));
  if (bands < 1) bands = 1;
  if (bands > VIS2D_MAX_BANDS) bands = VIS2D_MAX_BANDS;
  if (pcm_samples < 0) pcm_samples = 0;
  if (pcm_samples > VIS2D_MAX_PCM) pcm_samples = VIS2D_MAX_PCM;

  s->n = bands;
  s->pcm_n = pcm_samples;
  s->top = 400.0f;
  s->bands = fft_create_bands(bands, 0);
  return s->bands ? 0 : -1;
}

void vis2d_state_shutdown(vis2d_state_t * s)
{
  if (s->bands) {
    free(s->bands);
    s->bands = 0;
  }
  s->ready = 0;
}

void vis2d_state_reset(vis2d_state_t * s)
{
  memset(s->lv, 0, sizeof(s->lv));
  memset(s->pk, 0, sizeof(s->pk));
  memset(s->pcm, 0, sizeof(s->pcm));
  s->top = 400.0f;
  s->loud = 0.0f;
  s->t = 0.0f;
  s->dt = 0.016f;
}

float vis2d_state_update(vis2d_state_t * s, int elapsed_ms)
{
  static short raw_pcm[VIS2D_MAX_PCM];
  int i;
  float dt, mx = 0.0f, sum = 0.0f, attack;

  if (!s->ready || !s->bands) return 0.0f;

  dt = elapsed_ms * (1.0f / 1000.0f);
  if (dt > 0.05f) dt = 0.05f;
  if (dt <= 0.0f) dt = 0.001f;
  s->dt = dt;
  s->t += dt;

  fft_fill_bands(s->bands);

  for (i = 0; i < s->n; ++i) {
    float v = (float) s->bands->band[i].v;
    if (v > mx) mx = v;
  }

  /* Adaptive ceiling follows the loudest sound heard lately */
  s->top *= (1.0f - 0.15f * dt);
  if (mx > s->top) s->top = mx;
  if (s->top < 400.0f) s->top = 400.0f;

  attack = 22.0f * dt;
  if (attack > 1.0f) attack = 1.0f;

  for (i = 0; i < s->n; ++i) {
    float ratio = (float) s->bands->band[i].v / s->top;
#ifdef _arch_dreamcast
    float l = (ratio > 0.0f) ? fsqrt(ratio) : 0.0f;
#else
    float l = (ratio > 0.0f) ? (float) sqrt((double) ratio) : 0.0f;
#endif
    float cur = s->lv[i];
    float p;

    if (l > 1.0f) l = 1.0f;
    if (l < 0.0f) l = 0.0f;

    /* Fast attack, smooth linear decay */
    if (l > cur) {
      l = cur + (l - cur) * attack;
    } else {
      float old = cur - 1.6f * dt;
      if (l < old) l = old;
    }
    if (l < 0.0f) l = 0.0f;
    s->lv[i] = l;

    p = s->pk[i] - 0.35f * dt;
    if (l > p) p = l;
    s->pk[i] = p;

    sum += l;
  }

  s->loud = sum / (float) s->n;

  if (s->pcm_n > 0) {
    fft_fill_pcm(raw_pcm, s->pcm_n);
    for (i = 0; i < s->pcm_n; ++i) {
      s->pcm[i] = raw_pcm[i] * (1.0f / 32768.0f);
    }
  }

  return dt;
}

/* ---------------------------------------------------------------------- */
/* Plugin entry point                                                     */
/* ---------------------------------------------------------------------- */

any_driver_t * lef_main(void)
{
  return (any_driver_t *) &vis2d_classic_driver;
}
