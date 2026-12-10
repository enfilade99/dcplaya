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
  FX_NONE, FX_WAVE, FX_BARS, FX_MIRROR, FX_BURST, FX_RINGS, FX_STARS,
  FX_FIRE, FX_BOT, FX_RIDGES, FX_BLOBS, FX_SURF, FX_SCOPE,
  FX_FIREWORKS, FX_CUBE, FX_CITY, FX_COUNT
};

static uint8 px[H][W];		/* 1 = pixel on */
static uint8 lcd[H * W / 8];
static fftbands_t *bands16;
static float gain = 1.0f, bassavg, peak[16], level[16], smooth[16];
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
    /* smooth : quick to rise, slow to fall (for shapes that breathe) */
    if (level[i] > smooth[i]) smooth[i] += (level[i] - smooth[i]) * 0.6f;
    else smooth[i] += (level[i] - smooth[i]) * 0.12f;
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

/* 360 burst : 24 arms joined by a web, like webbed feet. Each arm is a
   slice of the music (mirrored : bass down, highs up). Between two arms the
   edge sags in a little, the web is a light shade, the edge is solid. A
   round core swells on the kick, with a clear ring round it, and a dot
   marks each arm's recent peak. */
#define ARMS 12
static float ray_peak[ARMS];
static void fx_burst(void)
{
  float rad[ARMS];
  int k, x, y;
  float core = 2.2f + 2.2f * beat;
  float r0 = core + 2.0f;
  float maxr = VH / 2.0f + 13;	/* arms may leave the screen */
  float spin = frame * 0.004f;
  float a0 = 1.5708f + spin;	/* arm 0 points down */

  for (k = 0; k < ARMS; ++k) {
    int band = (k < ARMS / 2 ? k : ARMS - 1 - k) * 2;	/* 0..10 */
    float v = sqrtf(smooth[band] * 0.6f + smooth[band + 1] * 0.4f);
    rad[k] = r0 + 2.0f + v * (maxr - r0);
  }
  for (y = VY0; y < H; ++y)
    for (x = 0; x < W; ++x) {
      float dx = x - CX, dy = y - CY;
      float d = sqrtf(dx * dx + dy * dy), a, f, t, edge;
      int i, j;
      if (d <= core) { px[y][x] = 1; continue; }
      if (d < r0) continue;	/* the clear ring */
      a = atan2f(dy, dx) - a0;
      while (a < 0) a += 6.2832f;
      f = a * (ARMS / 6.2832f);
      i = (int) f % ARMS;
      j = (i + 1) % ARMS;
      t = f - (int) f;
      /* the web sags between two arms */
      edge = rad[i] + (rad[j] - rad[i]) * t;
      edge = r0 + (edge - r0) * (1.0f - 0.55f * sinf(t * 3.1416f));
      if (d > edge) continue;
      if (d > edge - 1.2f) px[y][x] = 1;	/* the edge */
      else if (((x + y) & 1) && d > r0 + 1) px[y][x] = 1;	/* the web */
    }
  /* the arms : solid lines from the ring to each tip */
  for (k = 0; k < ARMS; ++k) {
    float a = a0 + k * (6.2832f / ARMS);
    line(CX + cosf(a) * r0, CY + sinf(a) * r0,
	 CX + cosf(a) * rad[k], CY + sinf(a) * rad[k]);
  }
  for (k = 0; k < ARMS; ++k) {
    float a = a0 + k * (6.2832f / ARMS);
    if (rad[k] > ray_peak[k]) ray_peak[k] = rad[k];
    else ray_peak[k] -= 0.25f;
    if (ray_peak[k] > rad[k] + 1.5f)
      pset((int) (CX + cosf(a) * ray_peak[k] + 0.5f),
	   (int) (CY + sinf(a) * ray_peak[k] + 0.5f));
  }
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
    heat[H + 1][x] = heat[H][x] = (rand() & 255) / 255.0f * (0.55f + 0.5f * bass);
  for (y = VY0; y < H; ++y)
    for (x = 0; x < W; ++x) {
      float s = (heat[y + 1][x] + heat[y + 1][(x + W - 1) % W] +
		 heat[y + 1][(x + 1) % W] + heat[y + 2][x]) / 4.0f - 0.02f;
      heat[y][x] = s < 0 ? 0 : s;
      if (dith(s * 1.6f, x, y)) px[y][x] = 1;
    }
}

/* fast sine : 256 steps per turn */
static float sintab[256];
static float vsin(int i) { return sintab[i & 255]; }
static void tables(void)
{
  int i;
  if (sintab[64] > 0.5f) return;
  for (i = 0; i < 256; ++i) sintab[i] = sinf(i * 6.2832f / 256);
}

/* ridge lines : the last moments as mountain ranges coming towards you */
static float ridge[8][24];
static void fx_ridges(void)
{
  int k, x, i;
  if ((frame % 3) == 0) {
    memmove(ridge[1], ridge[0], sizeof(ridge[0]) * 7);
    for (i = 0; i < 24; ++i) ridge[0][i] = smooth[i * 11 / 23];
  }
  for (k = 7; k >= 0; --k) {	/* back to front */
    int base = VY0 + 4 + (7 - k) * 3;
    for (x = 0; x < W; ++x) {
      float e = 1.0f - ((x - 23.5f) * (x - 23.5f)) / 600.0f;
      int i = x / 2, y, top;
      if (e < 0.05f) e = 0.05f;
      top = base - (int) (ridge[k][i] * 14 * e);
      if (top < VY0) top = VY0;
      for (y = top + 1; y <= base && y < H; ++y) px[y][x] = 0;	/* hide behind */
      pset(x, top);
    }
  }
}

/* metaballs : liquid blobs, the bass makes them swell */
static void fx_blobs(void)
{
  int x, y, b;
  float bx[3], by[3], br[3];
  for (b = 0; b < 3; ++b) {
    int t = frame * (b + 2) + b * 80;
    bx[b] = CX + 15 * vsin(t / 3) ;
    by[b] = CY + 8 * vsin(t / 2 + 64);
    br[b] = 3.5f + 2.5f * smooth[b * 4] + 2 * beat;
  }
  for (y = VY0; y < H; ++y)
    for (x = 0; x < W; ++x) {
      float v = 0;
      for (b = 0; b < 3; ++b) {
	float dx = x - bx[b], dy = (y - by[b]) * 1.2f;
	v += br[b] * br[b] / (dx * dx + dy * dy + 0.5f);
      }
      if (v > 1.0f) px[y][x] = 1;
      else if (v > 0.55f && dith((v - 0.55f) / 0.45f, x, y)) px[y][x] = 1;
    }
}

/* vector scope : the sound drawn against itself, an old-school figure */
static void fx_scope(void)
{
  short spl[96];
  int i;
  float sc = (VH / 2.0f - 1) / 32768.0f * 1.6f;
  fft_fill_pcm(spl, 96);
  for (i = 0; i < 80; ++i) {
    float x0 = CX + spl[i] * sc * 1.5f, y0 = CY + spl[i + 12] * sc;
    float x1 = CX + spl[i + 1] * sc * 1.5f, y1 = CY + spl[i + 13] * sc;
    if (y0 < VY0) y0 = VY0; if (y1 < VY0) y1 = VY0;
    line(x0, y0, x1, y1);
  }
}

/* fireworks : a burst on every kick */
static float spark[64][5];	/* x, y, dx, dy, life */
static void fx_fireworks(void)
{
  int i, k;
  if (beat > 0.99f) {
    float cx = 8 + (rand() % 32), cy = VY0 + 3 + (rand() % 9);
    for (k = 0, i = 0; i < 64 && k < 20; ++i)
      if (spark[i][4] <= 0) {
	float a = k * (6.2832f / 20), sp = 0.7f + (rand() & 63) / 100.0f;
	spark[i][0] = cx; spark[i][1] = cy;
	spark[i][2] = cosf(a) * sp; spark[i][3] = sinf(a) * sp * 0.8f;
	spark[i][4] = 14 + (rand() & 7);
	++k;
      }
  }
  for (i = 0; i < 64; ++i) {
    float *p = spark[i];
    if (p[4] <= 0) continue;
    p[0] += p[2]; p[1] += p[3]; p[3] += 0.05f; p[2] *= 0.97f; p[4] -= 1;
    if (p[4] > 4 || ((int) p[4] + frame) & 1) pset((int) p[0], (int) p[1]);
  }
  for (k = 0; k < W; ++k) pset(k, H - 1);
}

/* Playa-Bot : a little boombox that dances, speakers pump on the bass */
static const char *bot[11] = {
  "..##########..",
  ".#..........#.",
  "#..###..###..#",
  "#.#...##...#.#",
  "#.#...##...#.#",
  "#.#...##...#.#",
  "#..###..###..#",
  ".#..........#.",
  "..##########..",
  "....#....#....",
  "...##....##...",
};
static void fx_bot(void)
{
  int r, c, i;
  int hop = (int) (4 * beat);
  int lean = (int) (2 * vsin(frame * 3));
  int x0 = 17 + lean, y0 = H - 13 - hop;
  int pump = smooth[0] + smooth[1] > 0.9f;
  for (r = 0; r < 11; ++r)
    for (c = 0; c < 14; ++c) {
      char ch = bot[r][c];
      if (r >= 9) {	/* legs swap every few frames */
	int legs = (frame >> 3) & 1;
	ch = bot[r][legs ? 13 - c : c];
      }
      if (ch == '#') pset(x0 + c, y0 + r);
    }
  /* speaker centres : big on the bass */
  for (i = 0; i < 2; ++i) {
    int cx = x0 + 4 + i * 5, cy = y0 + 4;
    pset(cx, cy);
    if (pump) { pset(cx - 1, cy); pset(cx + 1, cy); pset(cx, cy - 1); pset(cx, cy + 1); }
  }
  for (c = 0; c < W; ++c) pset(c, H - 1);
  /* music notes float up */
  for (i = 0; i < 3; ++i) {
    int nx = (x0 + 15 + i * 11 + frame / 2) % W;
    int ny = VY0 + 2 + ((frame / 3 + i * 7) % 10);
    rect(nx, ny, nx + 1, ny + 3); rect(nx + 1, ny, nx + 3, ny + 1);
    pset(nx - 1, ny + 3);
  }
}

/* surf the bars : a little rider bounces along the spectrum */
static float surf_x = 2, surf_y = 0, surf_v = 0;
static void fx_surf(void)
{
  int i, h[12], top, x, y;
  for (i = 0; i < 12; ++i) {
    h[i] = 2 + (int) (smooth[i] * (VH - 8));
    rect(i * 4, H - h[i], i * 4 + 3, H);
  }
  surf_x += 0.6f;
  if (surf_x > W - 4) surf_x = 0;
  i = (int) (surf_x + 1.5f) / 4;
  if (i > 11) i = 11;
  top = H - h[i];
  surf_v += 0.35f;
  surf_y += surf_v;
  if (surf_y > top - 4) {	/* landed : the beat throws it up */
    surf_y = top - 4;
    surf_v = -(1.2f + 3.2f * beat + 1.5f * smooth[i]);
  }
  if (surf_y < VY0) { surf_y = VY0; surf_v = 0; }
  x = (int) surf_x; y = (int) surf_y;
  rect(x, y, x + 3, y + 3);
  px[y + 1][x + 1] = 0;	/* a window */
  if (surf_v < -1) { pset(x - 1, y + 3); pset(x - 2, y + 4); }	/* trail */
}

/* 3D cube : spins in perspective (like the first mock-up), sized to
   fill the picture area at rest and grow to the very edge on a kick */
static void fx_cube(void)
{
  float P[8][2], my = 0.01f, k;
  int i, j;
  float ax = frame * 0.035f, ay = frame * 0.055f;
  float ca = cosf(ax), sa = sinf(ax), cb = cosf(ay), sb = sinf(ay);
  for (i = 0; i < 8; ++i) {
    float x = (i & 1) ? 1 : -1, y = (i & 2) ? 1 : -1, z = (i & 4) ? 1 : -1;
    float y2 = y * ca - z * sa, z2 = y * sa + z * ca;
    float x3 = x * cb + z2 * sb, z3 = -x * sb + z2 * cb;
    float f = 3.0f / (z3 + 4.0f);
    P[i][0] = x3 * f * 1.25f;	/* wider than tall, like the screen */
    P[i][1] = y2 * f;
    if (fabsf(P[i][1]) > my) my = fabsf(P[i][1]);
  }
  /* fit : 3/4 of the height at rest, the full height on the kick */
  k = ((VH / 2.0f - 0.5f) * (0.75f + 0.25f * beat)) / my;
  for (i = 0; i < 8; ++i) { P[i][0] = CX + P[i][0] * k; P[i][1] = CY + P[i][1] * k; }
  for (i = 0; i < 8; ++i)
    for (j = i + 1; j < 8; ++j) {
      int d = i ^ j;
      if (d == 1 || d == 2 || d == 4) line(P[i][0], P[i][1], P[j][0], P[j][1]);
    }
}

/* night city : buildings rise with the music, windows flicker on beats */
static void fx_city(void)
{
  int b, x, y;
  static const uint8 wide[8] = { 6, 5, 7, 5, 6, 6, 7, 6 };
  /* stars and moon */
  for (b = 0; b < 10; ++b)
    if (((frame >> 3) + b) % 7) pset((b * 13 + 5) % W, VY0 + (b * 5) % 7);
  for (y = 0; y < 4; ++y)
    for (x = 0; x < 4; ++x)
      if ((x - 1.5f) * (x - 1.5f) + (y - 1.5f) * (y - 1.5f) < 4)
	pset(40 + x, VY0 + y);
  x = 0;
  for (b = 0; b < 8 && x < W; ++b) {
    int w = wide[b], top = H - 8 - (int) (smooth[b * 2] * (VH - 10)) - (b * 3) % 5;
    for (y = top; y < H; ++y) { pset(x, y); pset(x + w - 1, y); }
    for (y = x; y < x + w; ++y) pset(y, top);
    for (y = top + 2; y < H - 1; y += 3)
      for (int wx = x + 2; wx < x + w - 2; wx += 2) {
	int on = ((wx * 7 + y * 3 + b) % 5) < 2;
	if (beat > 0.6f && ((wx + y + frame) % 3) == 0) on = !on;
	if (on) pset(wx, y);
      }
    x += w;
  }
}

/* ------------------------------------------------------------------ */

static void vmufx_update(void)
{
  int fx = vmu_visual;
  int y;

  ++frame;
  tables();
  memset(px, 0, sizeof(px));
  if ((frame & 15) == 1) make_text();
  if (fx != FX_NONE) {
    read_music();
    switch (fx) {
    case FX_WAVE: fx_wave(); break;
    case FX_BARS: fx_bars(); break;
    case FX_MIRROR: fx_mirror(); break;
    case FX_BURST: fx_burst(); break;
    case FX_RINGS: fx_rings(); break;
    case FX_STARS: fx_stars(); break;
    case FX_FIRE: fx_fire(); break;
    case FX_BOT: fx_bot(); break;
    case FX_RIDGES: fx_ridges(); break;
    case FX_BLOBS: fx_blobs(); break;
    case FX_SURF: fx_surf(); break;
    case FX_SCOPE: fx_scope(); break;
    case FX_FIREWORKS: fx_fireworks(); break;
    case FX_CUBE: fx_cube(); break;
    case FX_CITY: fx_city(); break;
    default: fx_bars(); break;
    }
    /* keep the text readable : clear what a picture drew over it */
    for (y = 0; y < TXT_H; ++y) memset(px[y], 0, W);
  }
  draw_text();
  send();
}
