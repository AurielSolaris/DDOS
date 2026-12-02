#include "desk_ui.h"

#include <stdio.h>
#include <time.h>

enum { WIDTH = 336, HEIGHT = 272 };

static GR_WINDOW_ID window;
static GR_GC_ID gc;
static bool clock_app;
static int month_offset;

static void centered(const char *text, int x, int y, GR_COLOR color)
{
    desk_text(window, gc, x - desk_text_width(gc, text) / 2, y, text, color);
}

static void calendar(const struct tm *today)
{
    static const char *week[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    struct tm first = *today;
    first.tm_mon += month_offset;
    first.tm_mday = 1;
    timegm(&first);
    char label[40];
    strftime(label, sizeof(label), "%B %Y", &first);
    centered(label, WIDTH / 2, 20, DESK_ON_SURFACE);
    static const char *buttons[] = {"<", "Today", ">"};
    for (int i = 0; i < 3; ++i) {
        int x = 24 + i * 108;
        desk_round(window, gc, x, 226, 72, 30, 8, DESK_HIGH);
        centered(buttons[i], x + 36, 234, DESK_PRIMARY);
    }
    for (int i = 0; i < 7; ++i)
        centered(week[i], 36 + i * 44, 50, DESK_MUTED);
    int year = first.tm_year + 1900;
    int count = days[first.tm_mon];
    if (first.tm_mon == 1 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))
        ++count;
    int slot = (first.tm_wday + 6) % 7;
    for (int day = 1; day <= count; ++day, ++slot) {
        int x = 36 + slot % 7 * 44, y = 77 + slot / 7 * 23;
        bool selected = !month_offset && day == today->tm_mday;
        if (selected)
            desk_round(window, gc, x - 17, y - 4, 34, 22, 7, DESK_HIGH);
        snprintf(label, sizeof(label), "%d", day);
        centered(label, x, y, selected ? DESK_PRIMARY : DESK_ON_SURFACE);
    }
}

static void clock_display(const struct tm *now)
{
    char text[48];
    strftime(text, sizeof(text), "%H:%M:%S UTC", now);
    centered(text, WIDTH / 2, 94, DESK_PRIMARY);
    strftime(text, sizeof(text), "%A, %d %B %Y", now);
    centered(text, WIDTH / 2, 126, DESK_ON_SURFACE);
}

static void paint(void)
{
    struct timespec now;
    struct tm utc;
    GrDdosFrame(GR_TRUE);
    desk_panel(window, gc, WIDTH, HEIGHT);
    if (clock_gettime(CLOCK_REALTIME, &now) || !gmtime_r(&now.tv_sec, &utc))
        centered("Clock unavailable", WIDTH / 2, 20, DESK_MUTED);
    else if (clock_app)
        clock_display(&utc);
    else
        calendar(&utc);
    GrDdosFrame(GR_FALSE);
}

int main(int argc, char **argv)
{
    const char *name = argc ? strrchr(argv[0], '/') : NULL;
    clock_app = argc && !strcmp(name ? name + 1 : argv[0], "clock");
    if (GrOpen() < 0)
        return 1;
    desk_sync_appearance();
    GR_SCREEN_INFO screen;
    GrGetScreenInfo(&screen);
    window = GrNewWindowEx(GR_WM_PROPS_APPFRAME | GR_WM_PROPS_CAPTION |
                           GR_WM_PROPS_CLOSEBOX | GR_WM_PROPS_NORESIZE,
                           clock_app ? "Clock" : "Calendar", GR_ROOT_WINDOW_ID,
                           (screen.cols - desk_px(WIDTH)) / 2,
                           (screen.rows - desk_px(HEIGHT + 38)) / 2,
                           desk_px(WIDTH), desk_px(HEIGHT), DESK_CONTAINER);
    gc = GrNewGC();
    GrSetGCUseBackground(gc, GR_FALSE);
    desk_install_font(gc);
    GrSelectEvents(window, GR_EVENT_MASK_EXPOSURE | GR_EVENT_MASK_BUTTON_DOWN |
                   GR_EVENT_MASK_KEY_DOWN | GR_EVENT_MASK_CLOSE_REQ | GR_EVENT_MASK_TIMER);
    desk_capture_glass(window, gc);
    GrMapWindow(window);
    GrSetFocus(window);
    GrCreateTimer(window, 1000);
    for (;;) {
        GR_EVENT event;
        GrGetNextEvent(&event);
        if (event.type == GR_EVENT_TYPE_CLOSE_REQ)
            break;
        if (!clock_app && event.type == GR_EVENT_TYPE_KEY_DOWN) {
            switch (event.keystroke.ch) {
            case MWKEY_LEFT: if (month_offset > -1200) --month_offset; break;
            case MWKEY_RIGHT: if (month_offset < 1200) ++month_offset; break;
            case MWKEY_HOME: month_offset = 0; break;
            default: continue;
            }
        } else if (!clock_app && event.type == GR_EVENT_TYPE_BUTTON_DOWN &&
                   (event.button.changebuttons & GR_BUTTON_L)) {
            int x = desk_dp(event.button.x), y = desk_dp(event.button.y);
            if (y < 226 || y >= 256)
                continue;
            if (x >= 24 && x < 96 && month_offset > -1200)
                --month_offset;
            else if (x >= 132 && x < 204)
                month_offset = 0;
            else if (x >= 240 && x < 312 && month_offset < 1200)
                ++month_offset;
        } else if (event.type == GR_EVENT_TYPE_TIMER) {
            if (desk_sync_appearance())
                desk_resize(window, WIDTH, HEIGHT);
        } else if (event.type != GR_EVENT_TYPE_EXPOSURE) {
            continue;
        }
        paint();
    }
    GrDestroyWindow(window);
    GrClose();
    return 0;
}
