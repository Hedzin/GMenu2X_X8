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
- dynamic keyboard/selector coordinates for 800×480 and font fallback/size.

Still to do: rotation 480×800 → 800×480, backlight brightness/poweroff sysfs
integration, skin scaling/redraw, testing on X8 hardware, buildroot integration.

Build on PC/WSL:

```sh
autoreconf -fi
./configure --enable-platform=x8 --prefix=/tmp/gmenu2x
make -j4
make install
```

Original 0x64c/gmenu2x notes: gmenu2x with support for rs97 with 320x480
resolution.
