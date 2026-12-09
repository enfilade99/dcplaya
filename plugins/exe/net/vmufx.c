/**
 * @file    vmufx.c
 * @brief   DCPlaya VMU screen : song text that scrolls cleanly, and a set
 *          of music visualizers.
 *
 * The VMU is drawn by the main program (vmu68.c, vmu_lcd_update). Its
 * scroller reads past the end of the song text when a radio title changes
 * (the length is only measured when the song changes), and it can't show
 * accented letters : that is the "garbled" text. The main program is not
 * rebuilt, so this plugin sends vmu_lcd_update to its own version : the
 * first bytes of the function become a jump here (put back on shutdown).
 *
 * Which picture is chosen with vmu_set_visual() (Lua), as before.
 */

#include <kos.h>
#include <string.h>
#include <math.h>
#include "playa_info.h"
#include "fft.h"

/* ---- from the main program (found by name when the plugin loads) ---- */
extern void vmu_lcd_update(void);
extern int vmu_visual;
extern void icache_flush_range(uint32 start, uint32 count);

#define W 48
#define H 32
#define TXT_H 6		/* text band at the top */

enum {
  /* 0..2 keep the old numbers : none, scope (wave), fft (bars) */
  FX_NONE, FX_WAVE, FX_BARS, FX_MIRROR, FX_BURST, FX_RINGS, FX_VU,
  FX_STARS, FX_FIRE, FX_TUNNEL, FX_COUNT
};

static uint8 px[H][W];		/* 1 = pixel on */
static uint8 lcd[H * W / 8];
static fftbands_t *bands16;
static float gain = 1.0f, bassavg, peak[16], level[16];
static int frame;

/* ------------------------------------------------------------------ */
/* the hook                                                            */
/* ------------------------------------------------------------------ */

static uint16 saved[6];
static uint16 *hooked;

static void vmufx_update(void);

/* The first 12 bytes of vmu_lcd_update become :
     mov.l @(disp,pc),r0 ; jmp @r0 ; nop ; (nop) ; .long vmufx_update
   (the address must sit on a multiple of 4) */
void vmufx_hook(void)
{
  uint16 *p = (uint16 *) vmu_lcd_update;
  uint32 target = (uint32) vmufx_update;
  int old;

  if (hooked || !p || ((uint32) p & 1)) return;
  old = irq_disable();
  memcpy(saved, p, sizeof(saved));
  if (((uint32) p & 3) == 0) {
    p[0] = 0xD001; p[1] = 0x402B; p[2] = 0x0009; p[3] = 0x0009;
    p[4] = target & 0xffff; p[5] = target >> 16;
  } else {
    p[0] = 0xD001; p[1] = 0x402B; p[2] = 0x0009;
    p[3] = target & 0xffff; p[4] = target >> 16;
  }
  icache_flush_range((uint32) p, sizeof(saved));
  hooked = p;
  irq_restore(old);
}

void vmufx_unhook(void)
{
  int old;
  if (!hooked) return;
  old = irq_disable();
  memcpy(hooked, saved, sizeof(saved));
  icache_flush_range((uint32) hooked, sizeof(saved));
  hooked = 0;
  irq_restore(old);
}

/* ------------------------------------------------------------------ */
/* drawing                                                             */
/* ------------------------------------------------------------------ */

static void pset(int x, int y)
{
  if ((unsigned) x < W && (unsigned) y < H) px[y][x] = 1;
}

static void rect(int x0, int y0, int x1, int y1)
{
  int x, y;
  for (y = y0; y < y1; ++y)
    for (x = x0; x < x1; ++x)
      pset(x, y);
}

static void line(float x0, float y0, float x1, float y1)
{
  float dx = x1 - x0, dy = y1 - y0;
  int n = (int) (fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy)) + 1, i;
  for (i = 0; i <= n; ++i)
    pset((int) (x0 + dx * i / n + 0.5f), (int) (y0 + dy * i / n + 0.5f));
}

/* 4x4 ordered dither : fake grey */
static const uint8 bayer[4][4] = {
  { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 }
};
static int dith(float v, int x, int y)
{
  return v * 16.0f > bayer[y & 3][x & 3] + 0.5f;
}

/* the main program's layout : row 0 is the bottom, x is mirrored */
static void send(void)
{
  int x, y;
  uint8 dev_addr;
  maple_device_t *dev;

  memset(lcd, 0, sizeof(lcd));
  for (y = 0; y < H; ++y) {
    uint8 *row = lcd + (H - 1 - y) * (W / 8);
    for (x = 0; x < W; ++x)
      if (px[y][x]) {
	int bx = W - 1 - x;
	row[bx >> 3] |= 0x80 >> (bx & 7);
      }
  }
  dev_addr = maple_first_lcd();
  if (dev_addr && !maple_compat_resolve(dev_addr, &dev, MAPLE_FUNC_LCD) && dev)
    vmu_draw_lcd(dev, lcd);
}

/* ------------------------------------------------------------------ */
/* text                                                                */
/* ------------------------------------------------------------------ */

/* 3x5 letters, rows top to bottom, bits left to right */
static const char *glyph(int c)
{
  switch (c) {
  case 'A': return "010101111101101"; case 'B': return "110101110101110";
  case 'C': return "011100100100011"; case 'D': return "110101101101110";
  case 'E': return "111100110100111"; case 'F': return "111100110100100";
  case 'G': return "011100101101011"; case 'H': return "101101111101101";
  case 'I': return "111010010010111"; case 'J': return "001001001101010";
  case 'K': return "101101110101101"; case 'L': return "100100100100111";
  case 'M': return "101111111101101"; case 'N': return "110101101101101";
  case 'O': return "010101101101010"; case 'P': return "110101110100100";
  case 'Q': return "010101101110011"; case 'R': return "110101110101101";
  case 'S': return "011100010001110"; case 'T': return "111010010010010";
  case 'U': return "101101101101111"; case 'V': return "101101101101010";
  case 'W': return "101101111111101"; case 'X': return "101101010101101";
  case 'Y': return "101101010010010"; case 'Z': return "111001010100111";
  case '0': return "111101101101111"; case '1': return "010110010010111";
  case '2': return "110001010100111"; case '3': return "110001010001110";
  case '4': return "101101111001001"; case '5': return "111100110001110";
  case '6': return "011100111101111"; case '7': return "111001010010010";
  case '8': return "111101111101111"; case '9': return "111101111001110";
  case ':': return "000010000010000"; case '-': return "000000111000000";
  case '.': return "000000000000010"; case ',': return "000000000010100";
  case '!': return "010010010000010"; case '?': return "110001010000010";
  case '\'': return "010010000000000"; case '/': return "001001010100100";
  case '&': return "010101010101011"; case '(': return "010100100100010";
  case ')': return "010001001001010"; case '+': return "000010111010000";
  case '#': return "101111101111101"; case '@': return "010101111100011";
  case '"': return "101101000000000"; case '*': return "000101010101000";
  default: return "000000000000000";
  }
}

static int putc3(int x, int y, int c)
{
  const char *g = glyph(c);
  int i;
  for (i = 0; i < 15; ++i)
    if (g[i] == '1') pset(x + i % 3, y + i / 3);
  return x + 4;
}

/* UTF-8 accented letters -> plain letters, everything else unknown -> skip */
static int plain(const unsigned char **ps)
{
  const unsigned char *s = *ps;
  int c = *s++;
  if (c < 0x80) {
    *ps = s;
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c < 32 || c > 126) c = ' ';
    return c;
  }
  if (c == 0xC3 && *s >= 0x80 && *s <= 0xBF) {
    static const char map[] =
      "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPS"	/* 80..9F */
      "AAAAAAACEEEEIIIIDNOOOOO/OUUUUYPY";	/* A0..BF */
    c = map[*s - 0x80];
    *ps = s + 1;
    return c;
  }
  /* skip the rest of an unknown UTF-8 letter, or a lone Latin-1 byte */
  if (c >= 0xC0) while (*s >= 0x80 && *s < 0xC0) ++s;
  *ps = s;
  if (c >= 0xC0 && c <= 0xFF) return '?';
  return 0;
}

static char text[200];
static int text_len, scrollx;

static void add(const char *src)
{
  const unsigned char *s = (const unsigned char *) src;
  while (s && *s && text_len < (int) sizeof(text) - 1) {
    int c = plain(&s);
    if (c) text[text_len++] = c;
  }
  text[text_len] = 0;
}

/* build the line from the song info : a fresh copy every time, so it can
   never read past its end */
static void make_text(void)
{
  playa_info_t *info = playa_info_lock();
  const char *artist = 0, *title = 0;
  static char last[200];

  text_len = 0;
  if (info && info->valid) {
    artist = info->info[PLAYA_INFO_ARTIST].s;
    title = info->info[PLAYA_INFO_TITLE].s;
    if (artist && *artist) add(artist);
    if (artist && *artist && title && *title) add(" - ");
    if (title && *title) add(title);
  }
  if (info) playa_info_release(info);
  if (!text_len) add("DCPLAYA");
  if (strcmp(last, text)) {	/* new text : start from the right */
    strcpy(last, text);
    scrollx = 0;
  }
}

static void draw_text(void)
{
  int w = text_len * 4, x, i;
  if (w <= W) {		/* fits : centred, still */
    x = (W - w + 1) / 2;
    for (i = 0; i < text_len; ++i) x = putc3(x, 0, text[i]);
  } else {
    int span = w + 16;		/* gap before it comes round again */
    int off = (scrollx >> 1) % span;
    x = W - off;
    if (x > 0) x -= span;
    for (; x < W; x += span) {
      int xx = x;
      for (i = 0; i < text_len && xx < W; ++i) xx = putc3(xx, 0, text[i]);
    }
    ++scrollx;
  }
}

/* ------------------------------------------------------------------ */
/* music                                                               */
/* ------------------------------------------------------------------ */

static float beat;	/* 1 on a kick, then falls */

static void read_music(void)
{
  int i;
  float mx = 0, bass;
  if (!bands16) bands16 = fft_create_bands(16, 0);
  if (!bands16) return;
  fft_fill_bands(bands16);
  for (i = 0; i < 16; ++i) {
    float v = (float) bands16->band[i].v;
    if (v > 32767) v = 32767;
    if (v > mx) mx = v;
    level[i] = v;
  }
  /* auto gain : the loudest band reaches the top, slowly */
  if (mx * gain > 1.0f) gain = 1.0f / mx;
  else gain *= 1.01f;
  if (gain > 1.0f / 200.0f) gain = 1.0f / 200.0f;
  for (i = 0; i < 16; ++i) {
    level[i] *= gain;
    if (level[i] > 1) level[i] = 1;
    if (level[i] > peak[i]) peak[i] = level[i];
    else peak[i] -= 0.02f;
    if (peak[i] < 0) peak[i] = 0;
  }
  bass = (level[0] + level[1] + level[2]) / 3;
  if (bass > bassavg * 1.35f && bass > 0.3f) beat = 1;
  else beat *= 0.82f;
  bassavg = bassavg * 0.9f + bass * 0.1f;
}

/* visual area : rows TXT_H .. H-1 */
#define VY0 (TXT_H + 1)
#define VH  (H - VY0)
#define CX 23.5f
#define CY (VY0 + VH / 2.0f)

static void fx_bars(void)
{
  int i;
  for (i = 0; i < 12; ++i) {
    int h = (int) (level[i] * VH), pk = (int) (peak[i] * VH);
    rect(i * 4, H - h, i * 4 + 3, H);
    if (pk > h + 1) rect(i * 4, H - pk, i * 4 + 3, H - pk + 1);
  }
}

static void fx_mirror(void)
{
  int i;
  for (i = 0; i < 12; ++i) {
    int h = (int) (level[i] * VH / 2);
    int x = (int) CX - i * 2;
    rect(x, (int) CY - h, x + 1, (int) CY + h + 1);
    rect(47 - x, (int) CY - h, 48 - x, (int) CY + h + 1);
  }
}

static void fx_burst(void)
{
  int k;
  float r0 = 2 + 2 * beat, rr = 1 + 2 * beat;
  for (k = 0; k < 32; ++k) {
    float a = k * (6.2832f / 32) + frame * 0.03f;
    float v = level[k < 16 ? k : 31 - k];
    float r1 = r0 + 2 + v * (VH / 2.0f + 6);
    line(CX + cosf(a) * r0 * 1.3f, CY + sinf(a) * r0,
	 CX + cosf(a) * r1 * 1.3f, CY + sinf(a) * r1);
  }
  rect((int) (CX - rr), (int) (CY - rr), (int) (CX + rr + 1), (int) (CY + rr + 1));
}

static float ring_r[4] = { 99, 99, 99, 99 };
static void fx_rings(void)
{
  int i, k;
  static int next;
  if (beat > 0.99f) { ring_r[next] = 1; next = (next + 1) & 3; }
  for (i = 0; i < 4; ++i) {
    if (ring_r[i] > 40) continue;
    for (k = 0; k < 48; ++k) {
      float a = k * (6.2832f / 48);
      pset((int) (CX + cosf(a) * ring_r[i] * 1.3f), (int) (CY + sinf(a) * ring_r[i]));
    }
    ring_r[i] += 0.9f;
  }
  rect((int) CX - 1, (int) CY - 1, (int) CX + 2, (int) CY + 2);
}

static void fx_wave(void)
{
  short spl[W];
  int x, py = 0;
  fft_fill_pcm(spl, W);
  for (x = 0; x < W; ++x) {
    int y = (int) (CY + spl[x] * (VH / 2.0f - 1) / 32768.0f);
    if (y < VY0) y = VY0;
    if (y >= H) y = H - 1;
    if (x) line(x - 1, py, x, y);
    py = y;
  }
}

static void fx_vu(void)
{
  float lo = (level[0] + level[1] + level[2] + level[3]) / 4;
  float hi = (level[8] + level[9] + level[10] + level[11]) / 4;
  static float plo, phi;
  int x, n;
  if (lo > plo) plo = lo; else plo -= 0.01f;
  if (hi > phi) phi = hi; else phi -= 0.01f;
  putc3(0, VY0 + 3, 'L'); putc3(0, VY0 + 15, 'H');
  n = (int) (lo * 42);
  for (x = 0; x < n; x += 2) rect(5 + x, VY0 + 1, 6 + x, VY0 + 10);
  rect(5 + (int) (plo * 42), VY0 + 1, 6 + (int) (plo * 42), VY0 + 10);
  n = (int) (hi * 42);
  for (x = 0; x < n; x += 2) rect(5 + x, VY0 + 13, 6 + x, VY0 + 22);
  rect(5 + (int) (phi * 42), VY0 + 13, 6 + (int) (phi * 42), VY0 + 22);
}

static float star[40][3];
static void fx_stars(void)
{
  int i;
  for (i = 0; i < 40; ++i) {
    float *s = star[i];
    if (s[2] <= 0.05f) {
      s[0] = ((rand() & 255) - 128) / 128.0f;
      s[1] = ((rand() & 255) - 128) / 128.0f;
      s[2] = 1;
    }
    s[2] -= 0.01f + 0.04f * beat;
    {
      int x = (int) (CX + s[0] * 10 / s[2]), y = (int) (CY + s[1] * 6 / s[2]);
      if (y < VY0 || x < 0 || x >= W || y >= H) s[2] = 0;
      else { pset(x, y); if (s[2] < 0.3f) pset(x + 1, y); }
    }
  }
}

static float heat[H + 2][W];
static void fx_fire(void)
{
  int x, y;
  float bass = (level[0] + level[1]) / 2;
  for (x = 0; x < W; ++x)
    heat[H + 1][x] = heat[H][x] = (rand() & 255) / 255.0f * (0.6f + bass);
  for (y = VY0; y < H; ++y)
    for (x = 0; x < W; ++x) {
      float s = (heat[y + 1][x] + heat[y + 1][(x + W - 1) % W] +
		 heat[y + 1][(x + 1) % W] + heat[y + 2][x]) / 4.0f - 0.015f;
      heat[y][x] = s < 0 ? 0 : s;
      if (dith(s * 1.6f, x, y)) px[y][x] = 1;
    }
}

static void fx_tunnel(void)
{
  int k;
  for (k = 0; k < 6; ++k) {
    float z = fmodf(k * 4 - frame * 0.5f, 24.0f) + 0.6f;
    float s = 30 / z, w = s * 1.5f * (1 + 0.15f * beat), h = s * 0.8f;
    float cx = CX + 3 * sinf(frame * 0.07f + z * 0.1f);
    float cy = CY + 2 * cosf(frame * 0.05f + z * 0.1f);
    line(cx - w, cy - h, cx + w, cy - h); line(cx - w, cy + h, cx + w, cy + h);
    line(cx - w, cy - h, cx - w, cy + h); line(cx + w, cy - h, cx + w, cy + h);
  }
}

/* ------------------------------------------------------------------ */

static void vmufx_update(void)
{
  int fx = vmu_visual;
  int y;

  ++frame;
  memset(px, 0, sizeof(px));
  if ((frame & 15) == 1) make_text();
  if (fx != FX_NONE) {
    read_music();
    switch (fx) {
    case FX_BARS: fx_bars(); break;
    case FX_MIRROR: fx_mirror(); break;
    case FX_BURST: fx_burst(); break;
    case FX_RINGS: fx_rings(); break;
    case FX_WAVE: fx_wave(); break;
    case FX_VU: fx_vu(); break;
    case FX_STARS: fx_stars(); break;
    case FX_FIRE: fx_fire(); break;
    case FX_TUNNEL: fx_tunnel(); break;
    default: fx_bars(); break;
    }
    /* keep the text readable : clear what a picture drew over it */
    for (y = 0; y < TXT_H; ++y) memset(px[y], 0, W);
  }
  draw_text();
  send();
}
