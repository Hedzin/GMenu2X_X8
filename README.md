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
- X8 evdev input resets the screen blank timer; `backlightTimeout=60` in the
  default X8 config;
- PWM backlight control via `/sys/class/backlight/backlight/brightness`
  (levels 1..10, default 70%). The DTB uses a 1 kHz PWM period (LT1937 SHDN
  dimming is specified for 1..10 kHz; 20 kHz produced no visible dimming).
  `Settings > Backlight` changes brightness in 10% steps with immediate live
  preview (via a `MenuSettingInt` change callback) and keeps the
  MiyooCFW-compatible `/mnt/.backlight.conf` in sync; the screen timeout
  blanks the PWM backlight and any keypress restores it;
- sound via the mainline F1C100s codec driver (kernel 6.12 #30, ALSA + OSS
  emulation): `Settings > Audio volume` (0..90 in 10% steps, default 70)
  adjusts the F1C100s headphone DAC volume through the OSS mixer
  (`/dev/mixer`, `ALTPCM`, mapped to `Headphone Playback Volume` 0..63) with
  immediate live preview, and keeps the MiyooCFW-compatible
  `/mnt/.volume.conf` (0..9, default 7) in sync. The saved `.volume.conf` is
  restored at startup. The X8 **VOL+ / VOL−** keys (`KEY_VOLUMEUP` /
  `KEY_VOLUMEDOWN` from the `x8-input` evdev driver) adjust volume globally
  while GMenu2X is running. SDL 1.2.15 must be built with OSS audio enabled
  (`--enable-audio --enable-oss`, see below) so SDL applications and
  emulators can output through `/dev/dsp`;
- MiyooCFW-style `Power` action in the `settings` section: `A` = Poweroff,
  `R` = Reboot, `B` = Cancel. `shutdownOS()` saves config/selections and
  executes `/sbin/poweroff` or `/sbin/reboot` (sync → remount `/` read-only →
  `busybox poweroff/reboot -f`; with fallback to `reboot(2)`);
- clean integer shutdown: SIGINT/SIGTERM only set a flag and are handled in
  the main loop; SIGSEGV uses an async-signal-safe `_exit`. `SDL_FBCON_DONT_CLEAR`
  is not set on X8 and is unset before `SDL_Quit()` to avoid an SDL 1.2 fbcon
  `flip_address[1]` crash in `FB_VideoQuit` (the old kill path segfaulted);
- faster software rotation via tiled transpose (benchmark on X8: 375 ms →
  56 ms per 800×480 flip) and instant section switching on X8 (the original
  ~110-frame slide animation was unusably slow on the ARM926);
- deployed and tested on X8 hardware (earlier UI/backlight/power work on
  kernel 6.12 #28; audio integration on kernel 6.12 #30): autostart through
  `/etc/main` from `/etc/inittab`, PWM backlight verified in sysfs/debugfs,
  `/sbin/reboot` and clean SIGTERM respawn verified. `/etc/main` detaches
  fbcon (`/sys/class/vtconsole/vtcon*/bind = 0`) before launching GMenu2X so
  late kernel messages cannot draw over the directly mapped framebuffer; the
  framebuffer UI is rendered at 800×480 rotated into the 480×800 panel.

**SDL 1.2.15 X8 patch:** apply
`patches/sdl-1.2.15-x8-nokeyboard.patch` before building SDL. It makes
`SDL_NOKEYBOARD=1` skip `FB_OpenKeyboard()` (avoiding `VT_OPENQRY` /
`VT_ACTIVATE` / `VT_WAITACTIVE`, which can block or fail when no console
switch is available) and lets `FB_EnterGraphicsMode()` return success without
a keyboard fd. GMenu2X sets `SDL_NOKEYBOARD=1` on `PLATFORM_X8` because input
is read directly from `/dev/input/event*` (`x8-input`).

Still to do: physical button verification of the Power menu, backlight and
volume keys on the device, buildroot integration, sections and applications,
and global volume hotkeys while an application is running (MiyooCFW uses its
`daemon` for this; the X8 fork currently handles `KEY_VOLUMEUP/DOWN` inside
GMenu2X).

X8 rootfs startup files (`/etc/main`, `/etc/inittab`, `/etc/init.d/rcS`,
`/sbin/poweroff`, `/sbin/reboot`) live in the sibling `Hedzin/MiyooCFW` fork
under `rootfs-x8/`.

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

SDL 1.2.15 configure options used for the X8 OSS audio build:
`--host=arm-linux-gnueabi --prefix=/usr --enable-audio --enable-oss
--disable-alsa --disable-esd --disable-arts --disable-nas --disable-pulseaudio
--enable-dummyaudio --disable-diskaudio --disable-cdrom
--enable-video-fbcon --enable-video-dummy --disable-rpath` (plus the
`--disable-video-*` options for unused backends). The X8 patch
`patches/sdl-1.2.15-x8-nokeyboard.patch` must be applied before building SDL.
SDL selects the `dsp` (OSS) audio driver and opens `/dev/dsp` from the kernel
`SND_PCM_OSS`/`SND_MIXER_OSS` emulation.

Runtime needs `/usr/lib/libSDL-1.2.so.0` (with OSS audio), `libSDL_ttf-2.0.so.0`,
`libfreetype.so.6`, `libpng16.so.16`, `libz.so.1`, glibc/libstdc++ runtime
in `/lib`, font at `/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf`, and data
in `/usr/share/gmenu2x`; the binary lives in `/mnt/gmenu2x/gmenu2x` so its
home/sections directory is `/mnt/gmenu2x`.

Original 0x64c/gmenu2x notes: gmenu2x with support for rs97 with 320x480
resolution.
