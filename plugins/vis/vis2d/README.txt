DCPlaya native 2D visualizers (vis2d.lez)
==========================================

All 18 2D visualizers moved out of Lua (lua/radio_vis.lua) into a single
compiled C plugin so they run at full speed on real Dreamcast hardware.

Included visualizers (in driver list order):
   1. Classic bars     (classic_bars.c)   - 24 bars with falling peak caps
   2. Mirror bars      (mirror_bars.c)    - 28 mirrored rainbow bars
   3. Oscilloscope     (oscilloscope.c)   - 96-sample PCM waveform line
   4. Spectrum line    (spectrum_line.c)  - smooth glowing curve with soft fill
   5. Beat rings       (beat_rings.c)     - bass-triggered expanding rings
   6. Top and bottom   (top_bottom.c)     - 32 mirrored top and bottom edge bars
   7. Bars             (bars.c)           - 24 heat-gradient bars
   8. Hi-fi lights     (hifi_lights.c)    - 16 LED segment columns + peak light
   9. From the middle  (from_middle.c)    - 20 mirrored center-outward bars
  10. Wave             (wave.c)           - 80 PCM vertical rainbow wave bars
  11. Meters           (meters.c)         - dual 30-segment VU meters + cursor
  12. Orbit            (orbit.c)          - 24 orbiting squares with tails
  13. Rings            (rings.c)          - 7 nested pulsing rectangular frames
  14. Skyline          (skyline.c)        - 6 receding spectrum history rows
  15. Stars            (stars.c)          - 44 outward stars (own xorshift PRNG)
  16. Tiles            (tiles.c)          - 12x6 glowing tile grid
  17. Dots             (dots.c)           - 24 lollipop dots with peak markers
  18. Blocks           (blocks.c)         - 3 pulsing low/mid/high blocks

How to build:
  1. Copy this vis2d/ folder into plugins/vis/vis2d/
  2. Keep vis2d in SUBDIRS in plugins/vis/Makefile
  3. Build plugins as normal to produce vis2d.lez
  4. Replace lua/radio_vis.lua with the cleaned copy (empty radio_vis_list)

No changes to the main DCPlaya program (vt2_cable.bin) are required.
All 18 visualizers draw at z = 320 behind the player screen (radio_z = 400).
Pure float only; movement scales with frame time.

Functions called from the main program (vt2_cable.bin):
  draw_box1           (libs/draw/box.c)       Solid translucent box
  draw_box2v          (libs/draw/box.c)       Vertical gradient box
  draw_get_clipping   (libs/draw/clipping.c)  Save current clip box
  draw_set_clipping   (libs/draw/clipping.c)  Restore saved clip box
  draw_set_clipping4  (libs/draw/clipping.c)  Set 640x480 clip box
  fft_create_bands    (src/fft.c)             Allocate FFT band analyser
  fft_fill_bands      (src/fft.c)             Fill current frequency bands
  fft_fill_pcm        (src/fft.c)             Fill PCM waveform samples
  free                (KOS C library)         Free band analyser on shutdown
  memset              (KOS C library)         Clear state struct on reset

Inline Dreamcast SH-4 math (no libm symbol needed):
  fcos, fsin, fsqrt   (<dc/fmath.h>)

Exported by this plugin (called by the LEF loader):
  lef_main            (vis2d_common.c)        Returns head of the 18-driver list

Credits: DCPlaya by Benjamin Gerard (ben) and Vincent Penne (vincentp).
