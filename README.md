# GMenu2X_X8

Fork of [0x64c/gmenu2x](https://github.com/0x64c/gmenu2x) adapted for the **X8**
handheld (Allwinner F1C100S, native 480×800 panel, **800×480 landscape** UI).

Base fork retains the resolution-aware GMenu2X code with configurable
`resolutionX` / `resolutionY` and the 800×480 skin.

## X8 port status

Work in progress. Implemented in branch `x8-port`:

- new `x8` platform target (`./configure --enable-platform=x8`) with
  800×480 resolution and 800×480 skin;
- X8 paths: config/sections live in the executable directory (e.g.
  `/mnt/gmenu2x`), `CARD_ROOT=/mnt`;
- direct evdev input for `x8-input` (`BTN_A/B/X/Y/TL/TR/SELECT/START/MODE`,
  `KEY_UP/DOWN/LEFT/RIGHT`);
- battery status from `/sys/class/power_supply/x8-battery`;
- dynamic keyboard/selector coordinates for 800×480 and font fallback/size;
- software rotation 800×480 → native 480×800 panel in `OutputSurface`
  (same direction as `fbcon=rotate:3`), with `SDL_NOMOUSE=1` and
  `SDL_NOKEYBOARD=1` for fbcon;
- refreshed 800×480 skin: `x8-gradient.png` wallpaper, 64×64 app icons,
  40×40 section icons, 140×112 link cells, 64px top bar, 34px bottom bar,
  rounded selection highlight, L/R section hints; layout adapted for X8
  (`iconSize`, `sectionIconSize`, scaled link sizes, description above bar);
- X8 evdev input resets the screen blank timer; `backlightTimeout=0` in the
  default X8 config until backlight control is implemented;
- faster software rotation via tiled transpose (benchmark on X8: 375 ms →
  56 ms per 800×480 flip) and instant section switching on X8 (the original
  ~110-frame slide animation was unusably slow on the ARM926);
- deployed and tested on X8 hardware (kernel 6.12 #27): GMenu2X runs from
  `/mnt/gmenu2x/gmenu2x`, renders the 800×480 UI rotated correctly and
  updates continuously.

**SDL 1.2.15 X8 patch:** apply
`patches/sdl-1.2.15-x8-nokeyboard.patch` before building SDL. It makes
`SDL_NOKEYBOARD=1` skip `FB_OpenKeyboard()` (avoiding `VT_OPENQRY` /
`VT_ACTIVATE` / `VT_WAITACTIVE`, which can block or fail when no console
switch is available) and lets `FB_EnterGraphicsMode()` return success without
a keyboard fd. GMenu2X sets `SDL_NOKEYBOARD=1` on `PLATFORM_X8` because input
is read directly from `/dev/input/event*` (`x8-input`).

Still to do: physical button verification, backlight brightness/poweroff sysfs
integration, buildroot integration, PWM/audio.

Build on PC/WSL:

```sh
autoreconf -fi
./configure --enable-platform=x8 --prefix=/tmp/gmenu2x
make -j4
make install
```

ARM cross-build (Ubuntu `arm-linux-gnueabi` toolchain, soft-float ARMv5):
dependencies SDL 1.2.15, SDL_ttf 2.0.11, freetype 2.13.2, libpng 1.6.43 and
zlib 1.3.1 are built into a sysroot, then:

```sh
autoreconf -fi
./configure --host=arm-linux-gnueabi --enable-platform=x8 --prefix=/usr \
  CPPFLAGS="-I$SYSROOT/usr/include -I$SYSROOT/usr/include/SDL" \
  LDFLAGS="-L$SYSROOT/usr/lib -Wl,-rpath,/usr/lib"
make -j4
```

Runtime needs `/usr/lib/libSDL-1.2.so.0`, `libSDL_ttf-2.0.so.0`,
`libfreetype.so.6`, `libpng16.so.16`, `libz.so.1`, glibc/libstdc++ runtime
in `/lib`, font at `/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf`, and data
in `/usr/share/gmenu2x`; the binary lives in `/mnt/gmenu2x/gmenu2x` so its
home/sections directory is `/mnt/gmenu2x`.

Original 0x64c/gmenu2x notes: gmenu2x with support for rs97 with 320x480
resolution.
