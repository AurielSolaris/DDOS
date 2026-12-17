# 18. Launcher, shortcuts and input

Press F3 or Win+R in NanoWM. F3 also works when the host captures the Windows key. Type `calc` and press Enter. With Calculator open, use F2 to bring it forward. Try the DDOS button and launch the same application with the pointer.

## Check search results

Try `calculator`, `calc` and `cltr`. These exercise a full name, a prefix and letters in order. Results can include existing windows as well as application entries. A title or keyword match can bring in an unexpected candidate. Tab or the arrow keys move the selection before Enter activates it.

For a new shortcut, check the display name, search terms and executable in `taskbar.c` together. Verify the binary is present in the image and test with a running instance too.

## Isolate input faults

If clicking works but typing fails across applications, inspect keyboard translation before changing the ranking code. If keyboard activation works but clicks miss after scaling, compare the drawn tile and its hit area at the same [window scale](19-settings.md). Check pointer coordinates at both edges of the screen.

## Source files

[`ddos/desktop/taskbar.c`](../../ddos/desktop/taskbar.c) · [`ddos/desktop/keyboard.c`](../../ddos/desktop/keyboard.c) · [`ddos/desktop/mouse.c`](../../ddos/desktop/mouse.c) · [`ddos/desktop/desk_ui.h`](../../ddos/desktop/desk_ui.h)

---

[← From a draw call to the screen](17-presentation.md) · [DDOS chapters](README.md) · [Display settings and typography →](19-settings.md)
