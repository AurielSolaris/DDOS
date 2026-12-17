# 19. Display settings and typography

Open Settings and keep another window visible. Press Right twice from 100% to reach 110%. The window contents and taskbar change size. The GOP mode and NanoWM title bar height stay fixed. Left reverses each 5% step and 0 resets the session to 100%. Limits are 75% and 125%.

## Compare copy paths

| Key | Mode | Effect |
| --- | --- | --- |
| 1 | Auto | Select SSE2 for eligible copies on supported CPUs |
| 2 | Software | Use the scalar path |
| 3 | CPU accelerated | Request SSE2 when available |

Try the same window movement in each mode. The adapter ID identifies hardware. The renderer still uses the CPU.

## Change the font

Choose **Load font**, enter a guest path such as `D:/fonts/demo.otf` and press Enter. F4 cancels. Paths are limited to 63 characters. OpenType and WOFF 1.0 decoding use FreeType. **Restore Inter** selects `B:/fonts/Inter.woff`, the bundled ASCII subset. Test labels with wide letters after any change.

The desktop also has an 8×8 bitmap fallback. The UEFI console uses separately rasterized JetBrains Mono. Changing the session font leaves that console asset intact.

## Source files

[`ddos/desktop/system_apps.c`](../../ddos/desktop/system_apps.c) · [`ddos/desktop/desk_ui.h`](../../ddos/desktop/desk_ui.h) · [`ddos/desktop/font8x8_basic.h`](../../ddos/desktop/font8x8_basic.h) · [`ddos/ports/freetype/build.py`](../../ddos/ports/freetype/build.py) · [`tools/rasterize-console-font.py`](../../tools/rasterize-console-font.py)

---

[← Launcher, shortcuts and input](18-launcher.md) · [DDOS chapters](README.md) · [File Manager and Notepad →](20-files.md)
