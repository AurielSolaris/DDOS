# 23. Wallpaper and glass panels

With Pillow installed, choose a photo with obvious left and right edges and run

```sh
python build.py --desktop --wallpaper landscape.jpg
python boot.py --uefi
```

Enter `NANOWM`. The build crops the center to a 16:9 frame and writes a 320×180 BMP to `B:/wallpaper.bmp`. Nano-X scales that image to the display. If the edges disappeared, inspect the crop before debugging framebuffer pitch.

## Test the override

A persistent `D:/wallpaper.bmp` takes precedence on desktop startup. Use an uncompressed bottom-up 24-bit BMP at most 320×180. To compare against the packaged image, move your override to an unused name and reopen NanoWM. With neither asset the desktop supplies its blue background.

## Check the panel sample

Open the launcher over a visibly distinct part of a window. Close it, move the window and reopen the launcher. Its blurred and tinted background should reflect the new sample. An already open panel retains its snapshot while moving. Inspect capture timing in `glass.c` if a newly opened panel still shows obsolete content.

## Source files

[`build.py`](../../build.py) · [`tools/system_image.py`](../../tools/system_image.py) · [`ddos/desktop/wallpaper.h`](../../ddos/desktop/wallpaper.h) · [`ddos/desktop/glass.c`](../../ddos/desktop/glass.c) · [`ddos/desktop/taskbar.c`](../../ddos/desktop/taskbar.c)

---

[← Task Manager and htop](22-monitoring.md) · [DDOS chapters](README.md) · [Host and guest regression tests →](24-testing.md)
