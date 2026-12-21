DCPlaya native 2D visualizers (vis2d.lez)
==========================================

Moves the 6 main 2D visualizers out of Lua (lua/radio_vis.lua) into a
compiled C plugin so they run at full speed like the 3D visualizers.

Included visualizers:
  1. Classic bars    (classic_bars.c)   - 24 bars with falling peak caps
  2. Mirror bars     (mirror_bars.c)    - 28 mirrored rainbow bars
  3. Oscilloscope    (oscilloscope.c)   - 96-sample PCM waveform line
  4. Spectrum line   (spectrum_line.c)  - smooth glowing curve with soft fill
  5. Beat rings      (beat_rings.c)     - bass-triggered expanding rings
  6. Top and bottom  (top_bottom.c)     - 32 mirrored top and bottom edge bars

How to build:
  1. Copy this vis2d/ folder into plugins/vis/vis2d/
  2. Add vis2d to SUBDIRS in plugins/vis/Makefile
  3. Build plugins as normal to produce vis2d.lez
  4. Place vis2d.lez with your other visual plugins on the disc

No changes to the main DCPlaya program (vt2_cable.bin) are required.
All 6 visualizers draw at z = 320 behind the player screen (radio_z = 400).

Functions called from the main program (vt2_cable.bin):
  draw_box1           (libs/draw/box.c)       Solid translucent box
  draw_box2v          (libs/draw/box.c)       Vertical gradient box
  draw_get_clipping   (libs/draw/clipping.c)  Save current clip box
  draw_set_clipping   (libs/draw/clipping.c)  Restore saved clip box
  draw_set_clipping4  (libs/draw/clipping.c)  Set 640x480 clip box
  fft_create_bands    (src/fft.c)             Allocate FFT band analyser
  fft_fill_bands      (src/fft.c)             Fill current frequency bands
  fft_fill_pcm        (src/fft.c)             Fill PCM waveform (Oscilloscope)
  free                (KOS C library)         Free band analyser on shutdown
  memset              (KOS C library, -O0)    Clear state struct (inlined at -O2)

Inline Dreamcast SH-4 math (no libm symbol needed):
  fcos, fsin, fsqrt   (<dc/fmath.h>)

Exported by this plugin (called by the LEF loader):
  lef_main            (vis2d_common.c)        Returns head of the 6-driver list

Cleaned Lua file:
  lua/radio_vis.lua has the 6 ported visualizers removed (12 older ones kept).
  No "DIAGNOSTIC (test 31)" or "DIAGNOSTIC (test 32)" code is present on
  master (commit 3bd4d2b); those only existed in the test disc build.

Credits: DCPlaya by Benjamin Gerard (ben) and Vincent Penne (vincentp).
