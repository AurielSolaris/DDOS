# 21. Calculator, Calendar, Clock and Snake

These small applications provide quick checks after changing [input handling](18-launcher.md) or [presentation](17-presentation.md).

## Calculator

Open Calculator with F2. Type `12+3` and Enter, then N. Expect 15 followed by −15. C clears the state, Backspace edits a number and Q closes the window. Repeat using the pointer to distinguish a keyboard mapping problem from an arithmetic problem.

## Calendar and Clock

Open both applications. Clock should advance once per second. In Calendar browse months with Left and Right, then press Home to return to the current month. Compare the highlighted day with Clock. Both use the guest RTC in UTC. Check the date boundary in UTC when comparing with the host's local time.

## Snake

Press Enter to start. Steer with the arrows or WASD and cross an edge to verify wrapping. Space pauses and resumes movement. Test that other windows still respond during a pause. Self-collision ends a game. Restart in the same window to check the best score. Closing the process ends that score's lifetime.

## Source files

[`ddos/desktop/calculator.c`](../../ddos/desktop/calculator.c) · [`ddos/desktop/calendar.c`](../../ddos/desktop/calendar.c) · [`ddos/desktop/snake.c`](../../ddos/desktop/snake.c)

---

[← File Manager and Notepad](20-files.md) · [DDOS chapters](README.md) · [Task Manager and htop →](22-monitoring.md)
