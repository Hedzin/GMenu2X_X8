# GMenu2X_X8

Fork of [0x64c/gmenu2x](https://github.com/0x64c/gmenu2x) adapted for the **X8**
handheld (Allwinner F1C100S, native 480×800 panel, **800×480 landscape** UI).

Base fork retains the resolution-aware GMenu2X code with configurable
`resolutionX` / `resolutionY` and the 800×480 skin.

## X8 port status

Work in progress. Planned changes:

- `platform/x8` backend: evdev input, `x8-battery`, backlight sysfs, poweroff;
- 800×480 layout fixes and skin adjustments;
- rotation support for the X8 display;
- removal of Miyoo-specific `/dev/miyoo_*` and sysfs dependencies.

Original 0x64c/gmenu2x notes: gmenu2x with support for rs97 with 320x480
resolution.
