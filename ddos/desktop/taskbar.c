#include "desk_ui.h"
#include <edos/desktop_status.h>
#include "wallpaper.h"

#include <ctype.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum {
    BAR_H = 38, START_W = 104, TILE_W = 116, TILE_H = 94,
    MENU_W = 304, MENU_H = 500, SEARCH_Y = 16, TILE_RADIUS = 12, MENU_RADIUS = 14,
    ROW_TOP = 72, ROW_H = 44, POWER_Y = 436,
};

struct app {
    const char *title, *path, *keywords;
    enum desk_icon icon;
    GR_WINDOW_ID tile;
    pid_t child;
};

static struct app apps[] = {
    {"Calculator", "/bin/calculator", "calc arithmetic", ICON_CALCULATOR, 0, 0},
    {"Settings", "/bin/settings", "system info about", ICON_SETTINGS, 0, 0},
    {"Task Manager", "/bin/task_mgr", "ram memory processes", ICON_TASKS, 0, 0},
    {"File Manager", "/bin/file_manager", "files explorer drives", ICON_FILES, 0, 0},
    {"Notepad", "/bin/notepad", "notes text editor", ICON_NOTES, 0, 0},
    {"Calendar", "/bin/calendar", "date month today", ICON_CALENDAR, 0, 0},
    {"Clock", "/bin/clock", "time utc seconds", ICON_CLOCK, 0, 0},
    {"Snake", "/bin/snake", "game arcade", ICON_SNAKE, 0, 0},
};

enum { APP_COUNT = sizeof(apps) / sizeof(apps[0]) };

static GR_WINDOW_ID bar, menu;
static GR_GC_ID gc;
static bool menu_open, launcher;
static char query[28];
static unsigned selected;
static const char *notice;

static void paint_bar(int width)
{
    GrDdosFrame(GR_TRUE);
    char clock[24] = "Clock unavailable", date[32] = "";
    struct timespec now;
    struct tm calendar;
    if (!clock_gettime(CLOCK_REALTIME, &now) && gmtime_r(&now.tv_sec, &calendar)) {
        strftime(clock, sizeof(clock), "%H:%M UTC", &calendar);
        strftime(date, sizeof(date), "%a, %d %b %Y", &calendar);
    }
    if (!desk_glass_fill(bar, gc, width, BAR_H))
        desk_fill(bar, gc, 0, 0, width, BAR_H, DESK_SURFACE);
    desk_fill(bar, gc, 0, 0, width, 1, DESK_OUTLINE);
    desk_round(bar, gc, 8, 5, START_W - 16, 28, 12, menu_open ? DESK_HIGH : DESK_CONTAINER);
    desk_icon(bar, gc, ICON_DDOS, 16, 7, 3);
    desk_text(bar, gc, 47, 13, "DDOS", DESK_ON_SURFACE);
    desk_text(bar, gc, START_W + 12, 13, "Esc to return", DESK_MUTED);

    int clock_x = width - 14 - desk_text_width(gc, clock);
    int date_x = clock_x - 18 - desk_text_width(gc, date);
    desk_text(bar, gc, date_x, 13, date, DESK_MUTED);
    desk_text(bar, gc, clock_x, 13, clock, DESK_ON_SURFACE);
    GrDdosFrame(GR_FALSE);
}

static void paint_tile(const struct app *app)
{
    GrDdosFrame(GR_TRUE);
    desk_panel(app->tile, gc, TILE_W, TILE_H);
    desk_round(app->tile, gc, (TILE_W - 44) / 2, 9, 44, 44, 11, DESK_HIGH);
    desk_icon(app->tile, gc, app->icon, (TILE_W - 24) / 2, 19, 3);
    desk_text(app->tile, gc, (TILE_W - desk_text_width(gc, app->title)) / 2,
              app->icon == ICON_CALCULATOR ? 57 : 65, app->title, DESK_ON_SURFACE);
    if (app->icon == ICON_CALCULATOR)
        desk_text(app->tile, gc, (TILE_W - desk_text_width(gc, "F2")) / 2, 75, "F2", DESK_MUTED);
    GrDdosFrame(GR_FALSE);
}

static unsigned match(const char *text)
{
    if (!*query)
        return 1;
    unsigned best = 0, matched = 0, gap = 0;
    for (unsigned at = 0; text[at]; ++at) {
        unsigned len = 0;
        while (query[len] && text[at + len] &&
               tolower((unsigned char)text[at + len]) == tolower((unsigned char)query[len]))
            ++len;
        if (!query[len]) {
            unsigned score = at == 0 ? 300 : text[at - 1] == ' ' ? 280 : 250;
            if (score > best)
                best = score;
        }
        if (query[matched] &&
            tolower((unsigned char)text[at]) == tolower((unsigned char)query[matched]))
            ++matched;
        else if (matched && query[matched])
            ++gap;
    }
    return best ? best : query[matched] ? 0 : 100 - (gap > 90 ? 90 : gap);
}

static unsigned visible_apps(struct app *visible[APP_COUNT])
{
    unsigned count = 0, ranks[APP_COUNT];
    for (unsigned i = 0; i < APP_COUNT; ++i) {
        unsigned rank = match(apps[i].title), other = match(apps[i].keywords);
        if (other && other - 1 > rank)
            rank = other - 1;
        if (!rank)
            continue;
        unsigned slot = count++;
        while (slot && ranks[slot - 1] < rank) {
            visible[slot] = visible[slot - 1];
            ranks[slot] = ranks[slot - 1];
            --slot;
        }
        visible[slot] = &apps[i];
        ranks[slot] = rank;
    }
    return count;
}

static void paint_menu(void)
{
    GrDdosFrame(GR_TRUE);
    struct app *visible[APP_COUNT];
    unsigned count = visible_apps(visible);
    desk_panel(menu, gc, MENU_W, launcher ? POWER_Y : MENU_H);
    desk_round(menu, gc, 16, SEARCH_Y, MENU_W - 32, 40, 12, DESK_SURFACE);
    GrSetGCForeground(gc, DESK_PRIMARY);
    GrEllipse(menu, gc, desk_px(33), desk_px(SEARCH_Y + 18), desk_px(5), desk_px(5));
    GrLine(menu, gc, desk_px(37), desk_px(SEARCH_Y + 22), desk_px(41), desk_px(SEARCH_Y + 26));
    desk_text(menu, gc, 51, SEARCH_Y + 13, *query ? query : launcher ? "Type to find an app" : "Search apps",
              *query ? DESK_ON_SURFACE : DESK_MUTED);

    for (unsigned i = 0; i < count; ++i) {
        int y = ROW_TOP + i * ROW_H;
        desk_round(menu, gc, 16, y, MENU_W - 32, 40, 10,
                   i == selected ? DESK_HIGH : DESK_CONTAINER);
        desk_icon(menu, gc, visible[i]->icon, 27, y + 8, 3);
        desk_text(menu, gc, 60, y + 13, visible[i]->title, DESK_ON_SURFACE);
    }
    if (!count)
        desk_text(menu, gc, 26, ROW_TOP + 12, "No matching apps", DESK_MUTED);

    if (!launcher) {
        desk_fill(menu, gc, 16, POWER_Y - 12, MENU_W - 32, 1, DESK_OUTLINE);
        desk_round(menu, gc, 16, POWER_Y, 130, 40, 12, DESK_CONTAINER);
        desk_round(menu, gc, MENU_W - 146, POWER_Y, 130, 40, 12, DESK_CONTAINER);
        desk_text(menu, gc, 43, POWER_Y + 13, "Restart", DESK_PRIMARY);
        desk_text(menu, gc, MENU_W - 119, POWER_Y + 13, "Shutdown", DESK_ERROR);
        if (notice)
            desk_text(menu, gc, 18, MENU_H - 20, notice, DESK_ERROR);
    }
    GrDdosFrame(GR_FALSE);
}

static GR_WINDOW_ID find_window(GR_WINDOW_ID root, const char *title)
{
    GR_WINDOW_ID parent, *children;
    GR_COUNT count;
    GR_WINDOW_ID found = 0;
    GrQueryTree(root, &parent, &children, &count);
    for (GR_COUNT i = 0; children && i < count; ++i) {
        GR_WM_PROPERTIES properties;
        GrGetWMProperties(children[i], &properties);
        if (properties.title && !strcmp(properties.title, title))
            found = children[i];
        free(properties.title);
        /* NanoWM reparents the application window into a top-level frame. */
        if (!found && root == GR_ROOT_WINDOW_ID)
            found = find_window(children[i], title);
        if (found)
            break;
    }
    free(children);
    return found;
}

static void open_app(struct app *app)
{
    GR_WINDOW_ID window = find_window(GR_ROOT_WINDOW_ID, app->title);
    if (window) {
        GR_WINDOW_INFO info;
        GrGetWindowInfo(window, &info);
        GrRaiseWindow(info.parent == GR_ROOT_WINDOW_ID ? window : info.parent);
        GrSetFocus(window);
        GrFlush();
    } else if (app->child <= 0) {
        app->child = fork();
        if (!app->child) {
            execl(app->path, app->path, (char *)0);
            _exit(127);
        }
    }
}

static void toggle_menu(int width)
{
    menu_open = !menu_open;
    if (menu_open) {
        query[0] = 0;
        selected = 0;
        notice = 0;
        desk_capture_glass(menu, gc);
        GrMapWindow(menu);
        GrRaiseWindow(menu);
        GrSetFocus(menu);
        paint_menu();
    } else {
        GrUnmapWindow(menu);
    }
    paint_bar(width);
}

static void menu_click(int x, int y, int width)
{
    if (!launcher && y >= POWER_Y && y < POWER_Y + 40) {
        unsigned action = x >= 16 && x < 146 ? DDOS_RESTART :
                          x >= MENU_W - 146 && x < MENU_W - 16 ? DDOS_POWER_OFF : 0;
        if (action && syscall(DDOS_DESKTOP_POWER, action) < 0) {
            notice = "Power action unavailable";
            paint_menu();
        }
        return;
    }
    if (x < 16 || x >= MENU_W - 16 || y < ROW_TOP)
        return;
    struct app *visible[APP_COUNT];
    unsigned row = (y - ROW_TOP) / ROW_H;
    if (row < visible_apps(visible) && (y - ROW_TOP) % ROW_H < 40) {
        toggle_menu(width);
        open_app(visible[row]);
    }
}

static void menu_key(unsigned key, int width)
{
    struct app *visible[APP_COUNT];
    unsigned count = visible_apps(visible);
    size_t length = strlen(query);
    if (key == MWKEY_ENTER && count) {
        toggle_menu(width);
        open_app(visible[selected]);
        return;
    }
    if ((key == '\t' || key == MWKEY_DOWN || key == MWKEY_UP) && count) {
        selected = (selected + (key == MWKEY_UP ? count - 1 : 1)) % count;
    } else if (key == MWKEY_BACKSPACE && length) {
        query[length - 1] = 0;
        selected = 0;
    } else if (key >= 32 && key <= 126 && length + 1 < sizeof(query)) {
        query[length] = key;
        query[length + 1] = 0;
        selected = 0;
    } else {
        return;
    }
    paint_menu();
}

static void install_wallpaper(void)
{
    GR_WINDOW_ID pixmap = desk_wallpaper_load("D:/wallpaper.bmp", gc);
    if (!pixmap)
        pixmap = desk_wallpaper_load("B:/wallpaper.bmp", gc);
    if (pixmap) {
        GrSetBackgroundPixmap(GR_ROOT_WINDOW_ID, pixmap, GR_BACKGROUND_STRETCH);
        GrClearWindow(GR_ROOT_WINDOW_ID, GR_FALSE);
        return;
    }

    enum { COLS = 112, ROWS = 64 };
    static GR_COLOR pixels[COLS * ROWS];
    for (int y = 0; y < ROWS; ++y) {
        for (int x = 0; x < COLS; ++x) {
            /* Two broad pools of color and a soft diagonal band. */
            int u = x - 82, v = y - 18;
            int teal = 54 - (u * u + v * v) / 29;
            u = x - 34;
            v = y - 57;
            int indigo = 65 - (u * u + v * v) / 30;
            int distance = 4 * y - 2 * x - 5;
            int ribbon = 34 - (distance * distance) / 120;
            teal = teal > 0 ? teal : 0;
            indigo = indigo > 0 ? indigo : 0;
            ribbon = ribbon > 0 ? ribbon : 0;
            pixels[y * COLS + x] = GR_RGB(5 + indigo / 3, 13 + teal + ribbon,
                                            33 + indigo + teal + ribbon * 2);
        }
    }
    pixmap = GrNewPixmap(COLS, ROWS, 0);
    if (pixmap) {
        GrArea(pixmap, gc, 0, 0, COLS, ROWS, pixels, MWPF_RGB);
        GrSetBackgroundPixmap(GR_ROOT_WINDOW_ID, pixmap, GR_BACKGROUND_STRETCH);
        GrClearWindow(GR_ROOT_WINDOW_ID, GR_FALSE);
    }
}

static void place_menu(const GR_SCREEN_INFO *screen)
{
    int height = launcher ? POWER_Y : MENU_H;
    GrMoveWindow(menu, launcher ? (screen->cols - desk_px(MENU_W)) / 2 : desk_px(8),
                 launcher ? (screen->rows - desk_px(height + BAR_H)) / 2
                          : screen->rows - desk_px(BAR_H + height + 8));
    GrResizeWindow(menu, desk_px(MENU_W), desk_px(height));
    desk_round_window(menu, MENU_W, height, MENU_RADIUS);
}

static void place_windows(const GR_SCREEN_INFO *screen)
{
    GrMoveWindow(bar, 0, screen->rows - desk_px(BAR_H));
    GrResizeWindow(bar, screen->cols, desk_px(BAR_H));
    place_menu(screen);
    for (unsigned i = 0; i < APP_COUNT; ++i) {
        GrMoveWindow(apps[i].tile, desk_px(24 + i / 4 * (TILE_W + 12)),
                     desk_px(24 + i % 4 * (TILE_H + 12)));
        GrResizeWindow(apps[i].tile, desk_px(TILE_W), desk_px(TILE_H));
        desk_round_window(apps[i].tile, TILE_W, TILE_H, TILE_RADIUS);
        paint_tile(&apps[i]);
    }
}

int main(void)
{
    int connection = GrOpen();
    if (connection < 0)
        return 1;
    if (fcntl(connection, F_SETFD, FD_CLOEXEC) < 0) {
        GrClose();
        return 1;
    }
    desk_sync_appearance();
    GR_SCREEN_INFO screen;
    GrGetScreenInfo(&screen);
    GR_WM_PROPERTIES wallpaper = {.flags = GR_WM_FLAGS_BACKGROUND, .background = DESK_WALL};
    GrSetWMProperties(GR_ROOT_WINDOW_ID, &wallpaper);
    GrClearWindow(GR_ROOT_WINDOW_ID, GR_FALSE);

    GR_WM_PROPS fixed = GR_WM_PROPS_NODECORATE | GR_WM_PROPS_NOMOVE |
                        GR_WM_PROPS_NORESIZE | GR_WM_PROPS_NOAUTOMOVE;
    bar = GrNewWindowEx(fixed | GR_WM_PROPS_NOFOCUS, "DDOS taskbar", GR_ROOT_WINDOW_ID,
                       0, screen.rows - desk_px(BAR_H), screen.cols, desk_px(BAR_H), DESK_SURFACE);
    menu = GrNewWindowEx(fixed, "DDOS app menu", GR_ROOT_WINDOW_ID,
                        desk_px(8), screen.rows - desk_px(BAR_H + MENU_H + 8),
                        desk_px(MENU_W), desk_px(MENU_H), DESK_CONTAINER);
    gc = GrNewGC();
    GrSetGCUseBackground(gc, GR_FALSE);
    desk_install_font(gc);
    install_wallpaper();
    desk_capture_glass(bar, gc);
    GrSelectEvents(bar, GR_EVENT_MASK_EXPOSURE | GR_EVENT_MASK_TIMER |
                         GR_EVENT_MASK_BUTTON_DOWN | GR_EVENT_MASK_KEY_DOWN);
    GrSelectEvents(menu, GR_EVENT_MASK_EXPOSURE | GR_EVENT_MASK_BUTTON_DOWN |
                          GR_EVENT_MASK_KEY_DOWN | GR_EVENT_MASK_FOCUS_OUT);
    GrGrabKey(bar, MWKEY_F2, GR_GRAB_HOTKEY_EXCLUSIVE);
    GrGrabKey(bar, MWKEY_F3, GR_GRAB_HOTKEY_EXCLUSIVE);

    for (unsigned i = 0; i < APP_COUNT; ++i) {
        apps[i].tile = GrNewWindowEx(fixed | GR_WM_PROPS_NOFOCUS, "Desktop shortcut",
                                     GR_ROOT_WINDOW_ID, desk_px(24 + i / 4 * (TILE_W + 12)),
                                     desk_px(24 + i % 4 * (TILE_H + 12)),
                                     desk_px(TILE_W), desk_px(TILE_H), DESK_CONTAINER);
        GrSelectEvents(apps[i].tile, GR_EVENT_MASK_EXPOSURE | GR_EVENT_MASK_BUTTON_DOWN);
        desk_round_window(apps[i].tile, TILE_W, TILE_H, TILE_RADIUS);
        desk_capture_glass(apps[i].tile, gc);
        GrMapWindow(apps[i].tile);
    }
    GrMapWindow(bar);
    GrRaiseWindow(bar);
    GrCreateTimer(bar, 500);
    time_t displayed_minute = -1;
    for (;;) {
        GR_EVENT event;
        GrGetNextEvent(&event);
        bool timer = event.type == GR_EVENT_TYPE_TIMER;
        bool rescaled = timer && desk_sync_appearance();
        time_t minute = timer ? time(0) / 60 : displayed_minute;
        if (rescaled) {
            place_windows(&screen);
            if (menu_open)
                paint_menu();
        }
        int width = desk_dp(screen.cols - 1) + 1;
        for (unsigned i = 0; i < APP_COUNT; ++i) {
            if (apps[i].child > 0 && waitpid(apps[i].child, 0, WNOHANG) == apps[i].child)
                apps[i].child = 0;
            if (event.type == GR_EVENT_TYPE_EXPOSURE && event.exposure.wid == apps[i].tile)
                paint_tile(&apps[i]);
            if (event.type == GR_EVENT_TYPE_BUTTON_DOWN && event.button.wid == apps[i].tile &&
                (event.button.changebuttons & GR_BUTTON_L)) {
                if (menu_open)
                    toggle_menu(width);
                open_app(&apps[i]);
            }
        }
        if ((timer && (rescaled || minute != displayed_minute)) ||
            (event.type == GR_EVENT_TYPE_EXPOSURE && event.exposure.wid == bar)) {
            displayed_minute = minute;
            paint_bar(width);
        } else if (event.type == GR_EVENT_TYPE_EXPOSURE && event.exposure.wid == menu && menu_open)
            paint_menu();
        else if (event.type == GR_EVENT_TYPE_BUTTON_DOWN && (event.button.changebuttons & GR_BUTTON_L)) {
            if (event.button.wid == bar && desk_dp(event.button.x) < START_W) {
                if (!menu_open) {
                    launcher = false;
                    place_menu(&screen);
                }
                toggle_menu(width);
            } else if (event.button.wid == menu && menu_open)
                menu_click(desk_dp(event.button.x), desk_dp(event.button.y), width);
        } else if (event.type == GR_EVENT_TYPE_FOCUS_OUT && event.general.wid == menu && menu_open) {
            toggle_menu(width);
        } else if (event.type == GR_EVENT_TYPE_KEY_DOWN) {
            if (event.keystroke.ch == MWKEY_F3) {
                if (menu_open && !launcher)
                    toggle_menu(width);
                if (!menu_open) {
                    launcher = true;
                    place_menu(&screen);
                }
                toggle_menu(width);
            } else if (event.keystroke.ch == MWKEY_F2) {
                if (menu_open)
                    toggle_menu(width);
                open_app(&apps[0]);
            } else if (event.keystroke.wid == menu && menu_open) {
                menu_key(event.keystroke.ch, width);
            }
        }
    }
}
