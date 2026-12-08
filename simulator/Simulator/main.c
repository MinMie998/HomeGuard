#include <SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"

#define WIDTH 240
#define HEIGHT 320
#define CONTENT_HEIGHT 276
#define BUZZ_MS 120
#define SWIPE_LIMIT 18
#define DOOR_TRAVEL_MS 900U
#define RANGE_SAMPLE_MS 120U
#define RANGE_IDLE_TENTHS 680U
#define INK 0x141b24
#define CARD 0x202a35
#define LINE 0x3c4856
#define IVORY 0xf1e4cd
#define MUTED 0xa9b5bf
#define AMBER 0xfab378
#define GREEN 0x9ed6a6

extern const lv_image_dsc_t validation_home_art;
extern const lv_image_dsc_t validation_door_art[];
extern const lv_point_t validation_door_origin;
extern const unsigned validation_door_count;

typedef enum { HOME, SENSORS, SETTINGS, TOP_COUNT } TopPage;
typedef enum { MAIN, TOUCH_TEST, TOUCH_CAL, RFID_TEST, BUZZ_TEST, PAGE_COUNT } Page;
typedef struct { lv_point_t origin; bool dragged; } TapGesture;

static lv_display_t *display;
static lv_indev_t *mouse;
static lv_obj_t *screens[PAGE_COUNT], *tiles[TOP_COUNT], *nav[TOP_COUNT], *nav_icons[TOP_COUNT];
static lv_obj_t *tile_view, *nav_needle;
static lv_obj_t *home_title, *door_image, *range_label, *range_dot;
static uint32_t demo_started;
static unsigned demo_frame, demo_distance = RANGE_IDLE_TENTHS;
static int range_dot_x = 147;
static lv_timer_t *demo_timer;
static SDL_atomic_t replay_requested;

static lv_obj_t *perf_button, *perf_panel, *perf_label;
static lv_timer_t *perf_timer;
static bool perf_visible, perf_sampling;
static uint64_t perf_render_start, perf_render_ticks;
static uint64_t perf_flush_start, perf_flush_ticks;
static uint32_t perf_frames, perf_pixels, perf_window_start;

static bool audit_active, audit_escaped;
static unsigned audit_bytes;
static lv_area_t audit_bounds, audit_actual;
static void set_perf_active(bool active);
static void sync_perf_sampling(void);
static Page page = MAIN;
static const Page destinations[] = { TOUCH_TEST, TOUCH_CAL, RFID_TEST, BUZZ_TEST };
static lv_obj_t *door_angle, *gauge, *zero_button_label;
static bool imu_zeroed;

static lv_obj_t *touch_grid, *touch_marker, *touch_xy, *touch_cell;
static lv_point_t last_touch = {-1, -1};

static lv_obj_t *cal_marker, *cal_step, *cal_hint, *cal_done;
static unsigned cal_points;
static const lv_point_t cal_targets[] = {{48, 151}, {192, 151}};

static bool reader_online = true;
static unsigned card_count;
static lv_obj_t *reader_state, *reader_version, *reader_prompt, *last_uid, *card_button;
static const char *uids[] = {"A1 2B 7C 09", "43 82 D1 1E"};

static lv_obj_t *buzzer_icon, *buzzer_state;
static bool buzzer_on;
static lv_timer_t *buzzer_timer;

static lv_obj_t *rectangle(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    return obj;
}

static lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_font(obj, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), LV_PART_MAIN);
    return obj;
}

static lv_obj_t *at(lv_obj_t *parent, int x, int y, const char *text,
                    const lv_font_t *font, uint32_t color)
{
    lv_obj_t *obj = label(parent, text, font, color);
    lv_obj_set_pos(obj, x, y);
    return obj;
}

static lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *obj = rectangle(parent, x, y, w, h, CARD);
    lv_obj_set_style_radius(obj, 6, LV_PART_MAIN);
    lv_obj_set_style_bg_color(obj, lv_color_hex(LINE), LV_STATE_PRESSED);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

static lv_obj_t *button_label(lv_obj_t *parent, const char *text)
{
    lv_obj_t *obj = label(parent, text, &lv_font_montserrat_16, IVORY);
    lv_obj_center(obj);
    return obj;
}

static lv_obj_t *screen(void)
{
    lv_obj_t *obj = lv_obj_create(NULL);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, WIDTH, HEIGHT);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(obj, lv_color_hex(INK), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    return obj;
}

static void open_page(Page next)
{
    page = next;
    lv_screen_load(screens[next]);
    sync_perf_sampling();
}

static void go_back(lv_event_t *event)
{
    LV_UNUSED(event);
    open_page(MAIN);
}

static void base_header(lv_obj_t *root, const char *title)
{
    at(root, 14, 12, title, &lv_font_montserrat_20, IVORY);
    at(root, 206, 12, LV_SYMBOL_WIFI, &lv_font_montserrat_16, GREEN);
}

static void detail_header(lv_obj_t *root, const char *title)
{
    lv_obj_t *back = button(root, 8, 6, 40, 36);
    button_label(back, LV_SYMBOL_LEFT);
    lv_obj_add_event_cb(back, go_back, LV_EVENT_CLICKED, NULL);
    at(root, 56, 13, title, &lv_font_montserrat_20, IVORY);
    rectangle(root, 14, 49, 212, 1, LINE);
}

static void build_home(lv_obj_t *root)
{
    home_title = at(root, 14, 12, "Armed", &lv_font_montserrat_20, IVORY);
    at(root, 206, 12, LV_SYMBOL_WIFI, &lv_font_montserrat_16, GREEN);
    lv_obj_t *art = lv_image_create(root);
    lv_image_set_src(art, &validation_home_art);
    lv_obj_set_pos(art, 35, 42);
    door_image = lv_image_create(root);
    lv_image_set_src(door_image, &validation_door_art[0]);
    lv_obj_set_pos(door_image, 35 + validation_door_origin.x, 42 + validation_door_origin.y);
    at(root, 201, 200, LV_SYMBOL_MUTE, &lv_font_montserrat_16, MUTED);
    range_label = at(root, 14, 216, "68.0 cm", &lv_font_montserrat_20, IVORY);
    rectangle(root, 14, 246, 66, 13, CARD);
    for (int i = 0; i <= 20; ++i) {
        int h = i % 5 == 0 || i == 6 ? 9 : 5;
        rectangle(root, 15 + 10 * i, 252 - h / 2, 1, h, i <= 6 ? AMBER : MUTED);
    }
    range_dot = rectangle(root, range_dot_x, 248, 8, 8, IVORY);
    lv_obj_set_style_radius(range_dot, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    at(root, 14, 261, "0", &lv_font_montserrat_12, MUTED);
    at(root, 69, 261, "30", &lv_font_montserrat_12, AMBER);
    at(root, 199, 261, "100", &lv_font_montserrat_12, MUTED);
}

static void zero_confirmed(lv_event_t *event)
{
    LV_UNUSED(event);
    if (strcmp(lv_label_get_text(zero_button_label), "Zero IMU") == 0) {
        lv_label_set_text(zero_button_label, "Confirm door closed");
        return;
    }
    imu_zeroed = true;
    lv_arc_set_value(gauge, 0);
    lv_label_set_text(door_angle, "0.0°");
    lv_label_set_text(zero_button_label, "Zero IMU");
}

static void build_sensors(lv_obj_t *root)
{
    base_header(root, "Sensors");
    gauge = lv_arc_create(root);
    lv_obj_set_pos(gauge, 38, 58);
    lv_obj_set_size(gauge, 164, 164);
    lv_arc_set_rotation(gauge, 0);
    lv_arc_set_bg_angles(gauge, 180, 360);
    lv_arc_set_range(gauge, 0, 90);
    lv_arc_set_value(gauge, 12);
    lv_obj_set_style_arc_color(gauge, lv_color_hex(LINE), LV_PART_MAIN);
    lv_obj_set_style_arc_color(gauge, lv_color_hex(AMBER), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(gauge, 3, LV_PART_MAIN);
    lv_obj_set_style_arc_width(gauge, 4, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(gauge, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_remove_flag(gauge, LV_OBJ_FLAG_CLICKABLE);
    door_angle = label(root, "12.4°", &lv_font_montserrat_32, IVORY);
    lv_obj_align(door_angle, LV_ALIGN_TOP_MID, 0, 99);
    lv_obj_t *subtitle = label(root, "Door angle", &lv_font_montserrat_12, MUTED);
    lv_obj_align(subtitle, LV_ALIGN_TOP_MID, 0, 140);
    rectangle(root, 24, 162, 192, 1, LINE);
    at(root, 48, 178, "Roll", &lv_font_montserrat_12, MUTED);
    at(root, 48, 196, "1.2°", &lv_font_montserrat_16, IVORY);
    at(root, 151, 178, "Pitch", &lv_font_montserrat_12, MUTED);
    at(root, 151, 196, "0.4°", &lv_font_montserrat_16, IVORY);
    lv_obj_t *zero = button(root, 16, 228, 208, 38);
    zero_button_label = button_label(zero, "Zero IMU");
    lv_obj_add_event_cb(zero, zero_confirmed, LV_EVENT_CLICKED, NULL);
}

static void update_cal(void)
{
    if (cal_points < 2) {
        lv_label_set_text_fmt(cal_step, "%u / 2", cal_points + 1);
        lv_label_set_text(cal_hint, "Tap the crosshair");
        lv_obj_set_pos(cal_marker, cal_targets[cal_points].x - 18,
                       cal_targets[cal_points].y - 20);
        lv_obj_remove_flag(cal_marker, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cal_done, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_label_set_text(cal_step, "2 / 2");
        lv_label_set_text(cal_hint, "Calibration complete");
        lv_obj_add_flag(cal_marker, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(cal_done, LV_OBJ_FLAG_HIDDEN);
    }
}

static bool valid_tap(lv_event_t *event, TapGesture *gesture)
{
    const lv_event_code_t code = lv_event_get_code(event);
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING && code != LV_EVENT_CLICKED) return false;

    lv_point_t point;
    lv_indev_get_point(mouse, &point);
    if (code == LV_EVENT_PRESSED) {
        gesture->origin = point;
        gesture->dragged = false;
        return false;
    }
    if (abs(point.x - gesture->origin.x) >= SWIPE_LIMIT ||
        abs(point.y - gesture->origin.y) >= SWIPE_LIMIT) {
        gesture->dragged = true;
    }
    return code == LV_EVENT_CLICKED && !gesture->dragged;
}

static void select_detail(lv_event_t *event)
{
    /* A drag on the last tile can stay over one row without scrolling. */
    static TapGesture gesture;
    if (!valid_tap(event, &gesture)) return;

    Page next = *(const Page *)lv_event_get_user_data(event);
    if (next == TOUCH_CAL) {
        cal_points = 0;
        update_cal();
    }
    open_page(next);
}

static lv_obj_t *icon_arc(lv_obj_t *parent, int x, int y, int size,
                          int start, int end, uint32_t ink)
{
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_remove_style_all(arc);
    lv_obj_set_pos(arc, x, y);
    lv_obj_set_size(arc, size, size);
    lv_arc_set_rotation(arc, 0);
    lv_arc_set_bg_angles(arc, start, end);
    lv_obj_set_style_arc_width(arc, 2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, lv_color_hex(ink), LV_PART_MAIN);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    return arc;
}

static void card_icon(lv_obj_t *parent, int x, int y, int width)
{
    int height = 2 * width / 3;
    lv_obj_t *card = rectangle(parent, x, y, width, height, CARD);
    lv_obj_set_style_radius(card, 3, LV_PART_MAIN);
    lv_obj_set_style_border_width(card, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(card, lv_color_hex(AMBER), LV_PART_MAIN);
    for (int i = 1; i <= 3; ++i) {
        int size = (height * i) / 4;
        icon_arc(card, width / 2 - size / 2, height / 2 - size / 2, size, 305, 55, AMBER);
    }
}

static void build_settings(lv_obj_t *root)
{
    static const char *const names[] = {"Touch test", "Touch calibration", "RFID test", "Buzzer test"};
    static const char *const icons[] = {LV_SYMBOL_EYE_OPEN, LV_SYMBOL_GPS,
                                        NULL, LV_SYMBOL_VOLUME_MAX};
    base_header(root, "Settings");
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *row = button(root, 13, 50 + i * 51, 214, 43);
        if (icons[i]) at(row, 12, 12, icons[i], &lv_font_montserrat_16, AMBER);
        else card_icon(row, 9, 15, 22);
        at(row, 42, 13, names[i], &lv_font_montserrat_16, IVORY);
        at(row, 192, 14, LV_SYMBOL_RIGHT, &lv_font_montserrat_12, MUTED);
        lv_obj_add_event_cb(row, select_detail, LV_EVENT_ALL, (void *)&destinations[i]);
    }
}

static void touch_sample(lv_event_t *event)
{
    LV_UNUSED(event);
    lv_point_t p;
    lv_area_t area;
    lv_indev_get_point(mouse, &p);
    lv_obj_get_coords(touch_grid, &area);
    int x = p.x - area.x1, y = p.y - area.y1;
    if (x < 0 || x >= 210 || y < 0 || y >= 198) return;

    last_touch = p;
    lv_obj_set_pos(touch_cell, (x / 70) * 70 + 1, (y / 66) * 66 + 1);
    lv_obj_set_pos(touch_marker, x - 9, y - 11);
    lv_obj_remove_flag(touch_cell, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(touch_marker, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text_fmt(touch_xy, "X %d     Y %d", (int)p.x, (int)p.y);
}

static void build_touch_test(lv_obj_t *root)
{
    detail_header(root, "Touch test");
    touch_grid = rectangle(root, 15, 62, 210, 198, CARD);
    lv_obj_add_flag(touch_grid, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_width(touch_grid, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(touch_grid, lv_color_hex(LINE), LV_PART_MAIN);
    for (int i = 1; i <= 2; ++i) {
        rectangle(touch_grid, i * 70, 0, 1, 198, LINE);
        rectangle(touch_grid, 0, i * 66, 210, 1, LINE);
    }
    touch_cell = rectangle(touch_grid, 0, 0, 69, 65, 0x564436);
    touch_marker = at(touch_grid, 0, 0, "+", &lv_font_montserrat_20, AMBER);
    lv_obj_add_flag(touch_cell, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(touch_marker, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(touch_grid, touch_sample, LV_EVENT_PRESSING, NULL);
    touch_xy = label(root, "X --     Y --", &lv_font_montserrat_16, IVORY);
    lv_obj_align(touch_xy, LV_ALIGN_BOTTOM_MID, 0, -24);
}

static void calibration_press(lv_event_t *event)
{
    static TapGesture gesture;
    if (cal_points >= 2 || !valid_tap(event, &gesture)) return;
    lv_point_t p;
    lv_indev_get_point(mouse, &p);
    const lv_point_t *target = &cal_targets[cal_points];
    int dx = p.x - target->x;
    int dy = p.y - target->y;
    if (dx * dx + dy * dy <= 24 * 24) {
        ++cal_points;
        update_cal();
    }
}

static void build_touch_cal(lv_obj_t *root)
{
    detail_header(root, "Calibrate");
    cal_step = at(root, 191, 19, "1 / 2", &lv_font_montserrat_12, MUTED);
    lv_obj_t *field = rectangle(root, 0, 56, WIDTH, 190, INK);
    lv_obj_add_flag(field, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(field, calibration_press, LV_EVENT_ALL, NULL);
    cal_marker = rectangle(root, 0, 0, 36, 40, INK);
    rectangle(cal_marker, 17, 3, 2, 34, AMBER);
    rectangle(cal_marker, 2, 19, 32, 2, AMBER);
    cal_hint = label(root, "", &lv_font_montserrat_16, IVORY);
    lv_obj_align(cal_hint, LV_ALIGN_BOTTOM_MID, 0, -65);
    cal_done = button(root, 40, 270, 160, 37);
    button_label(cal_done, "Done");
    lv_obj_add_event_cb(cal_done, go_back, LV_EVENT_CLICKED, NULL);
    update_cal();
}

static void reader_toggle(lv_event_t *event)
{
    LV_UNUSED(event);
    reader_online = !reader_online;
    lv_label_set_text(reader_state, reader_online ? "Online" : "Offline");
    lv_obj_set_style_text_color(reader_state, lv_color_hex(reader_online ? GREEN : AMBER), LV_PART_MAIN);
    lv_label_set_text(reader_version, reader_online ? "Version 0x92" : "Version --");
    lv_label_set_text(reader_prompt, reader_online ? "Tap to simulate" : "Reader offline");
}

static void read_demo_card(lv_event_t *event)
{
    LV_UNUSED(event);
    if (!reader_online) return;
    lv_label_set_text(last_uid, uids[card_count % 2]);
    ++card_count;
    lv_label_set_text(reader_prompt, "Card read");
}

static void build_rfid(lv_obj_t *root)
{
    detail_header(root, "RFID test");
    lv_obj_t *status = button(root, 14, 62, 212, 52);
    at(status, 9, 7, "RC522", &lv_font_montserrat_16, IVORY);
    reader_version = at(status, 9, 28, "Version 0x92", &lv_font_montserrat_12, MUTED);
    reader_state = label(status, "Online", &lv_font_montserrat_12, GREEN);
    lv_obj_align(reader_state, LV_ALIGN_TOP_RIGHT, -9, 10);
    lv_obj_add_event_cb(status, reader_toggle, LV_EVENT_CLICKED, NULL);
    card_button = button(root, 43, 135, 154, 78);
    card_icon(card_button, 55, 10, 44);
    reader_prompt = label(card_button, "Tap to simulate", &lv_font_montserrat_12, IVORY);
    lv_obj_align(reader_prompt, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_add_event_cb(card_button, read_demo_card, LV_EVENT_CLICKED, NULL);
    rectangle(root, 20, 237, 200, 1, LINE);
    lv_obj_t *hint = label(root, "Last UID", &lv_font_montserrat_12, MUTED);
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 249);
    last_uid = label(root, "--", &lv_font_montserrat_20, IVORY);
    lv_obj_align(last_uid, LV_ALIGN_TOP_MID, 0, 271);
}

static void stop_beep(lv_timer_t *timer)
{
    lv_timer_pause(timer);
    buzzer_on = false;
    lv_label_set_text(buzzer_icon, LV_SYMBOL_MUTE);
    lv_obj_set_style_text_color(buzzer_icon, lv_color_hex(MUTED), LV_PART_MAIN);
    lv_label_set_text(buzzer_state, "Last pulse: 120 ms");
}

static void start_beep(lv_event_t *event)
{
    LV_UNUSED(event);
    buzzer_on = true;
    lv_label_set_text(buzzer_icon, LV_SYMBOL_VOLUME_MAX);
    lv_obj_set_style_text_color(buzzer_icon, lv_color_hex(AMBER), LV_PART_MAIN);
    lv_label_set_text(buzzer_state, "BEEP");
    lv_timer_reset(buzzer_timer);
    lv_timer_resume(buzzer_timer);
}

static void build_buzzer(lv_obj_t *root)
{
    detail_header(root, "Buzzer test");
    buzzer_icon = label(root, LV_SYMBOL_MUTE, &lv_font_montserrat_32, MUTED);
    lv_obj_align(buzzer_icon, LV_ALIGN_TOP_MID, 0, 107);
    buzzer_state = label(root, "Ready", &lv_font_montserrat_16, IVORY);
    lv_obj_align(buzzer_state, LV_ALIGN_TOP_MID, 0, 151);
    lv_obj_t *play = button(root, 33, 210, 174, 41);
    button_label(play, "Test beep");
    lv_obj_add_event_cb(play, start_beep, LV_EVENT_CLICKED, NULL);
    buzzer_timer = lv_timer_create(stop_beep, BUZZ_MS, NULL);
    lv_timer_pause(buzzer_timer);
}

static void select_tab(TopPage selected)
{
    for (int i = 0; i < TOP_COUNT; ++i) {
        lv_obj_set_style_bg_color(nav[i], lv_color_hex(i == selected ? IVORY : CARD), LV_PART_MAIN);
        lv_color_t fg = lv_color_hex(i == selected ? INK : IVORY);
        if (i == SENSORS) {
            lv_obj_set_style_arc_color(nav_icons[i], fg, LV_PART_MAIN);
            lv_obj_set_style_line_color(nav_needle, fg, LV_PART_MAIN);
        } else {
            lv_obj_set_style_text_color(nav_icons[i], fg, LV_PART_MAIN);
        }
    }
}

static void tab_scrolled(lv_event_t *event)
{
    LV_UNUSED(event);
    for (int i = 0; i < TOP_COUNT; ++i) {
        if (tiles[i] == lv_tileview_get_tile_active(tile_view)) select_tab((TopPage)i);
    }
}

static void scroll_performance(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_SCROLL_BEGIN) set_perf_active(false);
    else sync_perf_sampling();
}

static void tab_clicked(lv_event_t *event)
{
    TopPage selected = (TopPage)(uintptr_t)lv_event_get_user_data(event);
    lv_tileview_set_tile(tile_view, tiles[selected], LV_ANIM_ON);
    select_tab(selected);
}

static void set_range_tenths(unsigned distance)
{
    if (distance == demo_distance) return;
    bool crossed_threshold = (distance <= 300) != (demo_distance <= 300);
    demo_distance = distance;
    lv_label_set_text_fmt(range_label, "%u.%u cm", distance / 10, distance % 10);
    if (crossed_threshold) {
        lv_color_t color = lv_color_hex(distance <= 300 ? AMBER : IVORY);
        lv_obj_set_style_text_color(range_label, color, LV_PART_MAIN);
        lv_obj_set_style_bg_color(range_dot, color, LV_PART_MAIN);
    }
}

static void move_range_dot(unsigned distance)
{
    int x = 11 + (int)((200 * distance + 500) / 1000);
    if (x == range_dot_x) return;
    range_dot_x = x;
    lv_obj_set_x(range_dot, x);
}

static void set_door_frame(unsigned frame)
{
    if (frame == demo_frame) return;
    demo_frame = frame;
    lv_image_set_src(door_image, &validation_door_art[frame]);
}

static unsigned demo_range_sample(uint32_t ms)
{
    if (ms < 1200) return RANGE_IDLE_TENTHS - ms * 500 / 1200;
    if (ms < 2800) return 180;
    if (ms < 4000) return 180 + (ms - 2800) * 500 / 1200;
    return RANGE_IDLE_TENTHS;
}

static void demo_tick(lv_timer_t *timer)
{
    uint32_t elapsed = lv_tick_elaps(demo_started);
    if (elapsed >= 4200 || page != MAIN) {
        lv_timer_pause(timer);
        set_door_frame(0);
        set_range_tenths(RANGE_IDLE_TENTHS);
        move_range_dot(RANGE_IDLE_TENTHS);
        lv_label_set_text(home_title, "Armed");
        return;
    }

    uint32_t door_elapsed = 0;
    if (elapsed > 750 && elapsed < 2400) {
        door_elapsed = elapsed - 750;
    } else if (elapsed >= 2400 && elapsed < 3300) {
        door_elapsed = 3300 - elapsed;
    }
    unsigned frame = LV_MIN(door_elapsed, DOOR_TRAVEL_MS) * (validation_door_count - 1);
    frame = (frame + DOOR_TRAVEL_MS / 2) / DOOR_TRAVEL_MS;
    set_door_frame(frame);

    uint32_t phase = elapsed % RANGE_SAMPLE_MS;
    uint32_t sample_ms = elapsed - phase;
    unsigned current = demo_range_sample(sample_ms);
    unsigned previous = demo_range_sample(sample_ms >= RANGE_SAMPLE_MS ? sample_ms - RANGE_SAMPLE_MS : 0);
    set_range_tenths(current);
    /* 数字按采样更新，圆点在已收到的两个读数之间移动。 */
    move_range_dot((previous * (RANGE_SAMPLE_MS - phase) + current * phase) / RANGE_SAMPLE_MS);
}

static void replay_demo(void)
{
    if (page != MAIN) return;
    lv_tileview_set_tile(tile_view, tiles[HOME], LV_ANIM_OFF);
    select_tab(HOME);
    set_door_frame(0);
    set_range_tenths(RANGE_IDLE_TENTHS);
    move_range_dot(RANGE_IDLE_TENTHS);
    lv_label_set_text(home_title, "Preview");
    demo_started = lv_tick_get();
    lv_timer_reset(demo_timer);
    lv_timer_resume(demo_timer);
}

static int watch_keys(void *context, SDL_Event *event)
{
    LV_UNUSED(context);
    if (event->type == SDL_KEYDOWN && !event->key.repeat && event->key.keysym.sym == SDLK_SPACE) {
        SDL_AtomicSet(&replay_requested, 1);
    }
    return 1;
}

static void display_stats(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    bool showing = perf_sampling;
    if (code == LV_EVENT_FLUSH_START) {
        if (!showing && !audit_active) return;
        const lv_area_t *area = lv_event_get_param(event);
        if (!area) return;
        unsigned pixels = (unsigned)lv_area_get_size(area);
        if (showing) {
            perf_pixels += pixels;
            if (perf_render_start) perf_flush_start = SDL_GetPerformanceCounter();
        }
        if (audit_active) {
            if (audit_bytes == 0) audit_actual = *area;
            else {
                audit_actual.x1 = LV_MIN(audit_actual.x1, area->x1);
                audit_actual.y1 = LV_MIN(audit_actual.y1, area->y1);
                audit_actual.x2 = LV_MAX(audit_actual.x2, area->x2);
                audit_actual.y2 = LV_MAX(audit_actual.y2, area->y2);
            }
            audit_bytes += pixels * 2;
            if (area->x1 < audit_bounds.x1 || area->x2 > audit_bounds.x2 ||
                area->y1 < audit_bounds.y1 || area->y2 > audit_bounds.y2) {
                audit_escaped = true;
            }
        }
    } else if (showing && code == LV_EVENT_RENDER_START) {
        perf_render_start = SDL_GetPerformanceCounter();
        perf_flush_start = perf_flush_ticks = 0;
    } else if (showing && code == LV_EVENT_FLUSH_FINISH && perf_flush_start) {
        perf_flush_ticks += SDL_GetPerformanceCounter() - perf_flush_start;
        perf_flush_start = 0;
    } else if (showing && code == LV_EVENT_RENDER_READY && perf_render_start != 0) {
        uint64_t total = SDL_GetPerformanceCounter() - perf_render_start;
        perf_render_ticks += total - perf_flush_ticks;
        ++perf_frames;
        perf_render_start = 0;
    }
}

static void perf_report(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    uint32_t now = lv_tick_get();
    uint32_t elapsed = now - perf_window_start;
    if (!elapsed) return;
    unsigned fps = (unsigned)((uint64_t)perf_frames * 1000 / elapsed);
    unsigned flow = (unsigned)((uint64_t)perf_pixels * 2000 / (1024U * elapsed));
    unsigned tenths = perf_frames ? (unsigned)(perf_render_ticks * 10000 /
                             (SDL_GetPerformanceFrequency() * perf_frames)) : 0;
    char text[96];
    snprintf(text, sizeof text, "%u FPS   LVGL %u%%\nDraw  %u.%u ms\nFlush %u KiB/s",
             fps, (unsigned)(100U - lv_timer_get_idle()), tenths / 10, tenths % 10, flow);
    if (strcmp(text, lv_label_get_text(perf_label)) != 0) lv_label_set_text(perf_label, text);
    perf_window_start = now;
    perf_frames = perf_pixels = 0;
    perf_render_ticks = 0;
}

static void set_perf_active(bool active)
{
    if (active == perf_sampling) return;
    perf_sampling = active;
    if (active) {
        perf_frames = perf_pixels = 0;
        perf_render_ticks = perf_render_start = 0;
        perf_window_start = lv_tick_get();
        lv_label_set_text(perf_label, "Sampling...");
        lv_timer_reset(perf_timer);
        lv_timer_resume(perf_timer);
    } else {
        lv_timer_pause(perf_timer);
    }
}

static void sync_perf_sampling(void)
{
    set_perf_active(perf_visible && page == MAIN && lv_obj_get_scroll_x(tile_view) == 0 &&
                    lv_tileview_get_tile_active(tile_view) == tiles[HOME]);
}

static void toggle_performance(lv_event_t *event)
{
    static TapGesture gesture;
    if (!valid_tap(event, &gesture)) return;
    perf_visible = !perf_visible;
    if (perf_visible) lv_obj_remove_flag(perf_panel, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(perf_panel, LV_OBJ_FLAG_HIDDEN);
    sync_perf_sampling();
    lv_obj_set_style_bg_color(perf_button, lv_color_hex(perf_visible ? LINE : INK), LV_PART_MAIN);
}

static void build_performance(lv_obj_t *home)
{
    perf_button = button(home, 163, 5, 33, 32);
    lv_obj_set_style_bg_color(perf_button, lv_color_hex(INK), LV_PART_MAIN);
    for (int i = 0; i < 3; ++i) {
        int height = 5 + 4 * i;
        rectangle(perf_button, 9 + i * 6, 22 - height, 3, height, IVORY);
    }
    lv_obj_add_event_cb(perf_button, toggle_performance, LV_EVENT_ALL, NULL);
    perf_panel = rectangle(home, 107, 43, 121, 62, CARD);
    lv_obj_set_style_radius(perf_panel, 5, LV_PART_MAIN);
    lv_obj_set_style_border_color(perf_panel, lv_color_hex(LINE), LV_PART_MAIN);
    lv_obj_set_style_border_width(perf_panel, 1, LV_PART_MAIN);
    perf_label = at(perf_panel, 7, 7, "Sampling...", &lv_font_montserrat_12, IVORY);
    lv_obj_add_flag(perf_panel, LV_OBJ_FLAG_HIDDEN);
    perf_timer = lv_timer_create(perf_report, 1000, NULL);
    lv_timer_pause(perf_timer);
    lv_display_add_event_cb(display, display_stats, LV_EVENT_RENDER_START, NULL);
    lv_display_add_event_cb(display, display_stats, LV_EVENT_RENDER_READY, NULL);
    lv_display_add_event_cb(display, display_stats, LV_EVENT_FLUSH_START, NULL);
    lv_display_add_event_cb(display, display_stats, LV_EVENT_FLUSH_FINISH, NULL);
}


static void build_ui(void)
{
    for (int i = 0; i < PAGE_COUNT; ++i) screens[i] = screen();
    tile_view = lv_tileview_create(screens[MAIN]);
    lv_obj_set_size(tile_view, WIDTH, CONTENT_HEIGHT);
    lv_obj_set_scrollbar_mode(tile_view, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scroll_dir(tile_view, LV_DIR_HOR);
    lv_obj_set_style_bg_opa(tile_view, LV_OPA_TRANSP, LV_PART_MAIN);
    tiles[HOME] = lv_tileview_add_tile(tile_view, 0, 0, LV_DIR_RIGHT);
    tiles[SENSORS] = lv_tileview_add_tile(tile_view, 1, 0, LV_DIR_HOR);
    tiles[SETTINGS] = lv_tileview_add_tile(tile_view, 2, 0, LV_DIR_LEFT);
    build_home(tiles[HOME]);
    build_sensors(tiles[SENSORS]);
    build_settings(tiles[SETTINGS]);
    build_performance(tiles[HOME]);

    static const char *const symbols[] = {LV_SYMBOL_HOME, NULL, LV_SYMBOL_SETTINGS};
    rectangle(screens[MAIN], 0, CONTENT_HEIGHT + 1, WIDTH, 1, LINE);
    for (int i = 0; i < TOP_COUNT; ++i) {
        nav[i] = button(screens[MAIN], i * 80 + 5, CONTENT_HEIGHT + 6, 70, 33);
        if (i == SENSORS) {
            static const lv_point_precise_t needle[] = {{0, 6}, {6, 0}};
            nav_icons[i] = icon_arc(nav[i], 25, 12, 20, 180, 360, IVORY);
            nav_needle = lv_line_create(nav[i]);
            lv_line_set_points(nav_needle, needle, 2);
            lv_obj_set_pos(nav_needle, 34, 15);
            lv_obj_set_style_line_width(nav_needle, 2, LV_PART_MAIN);
        } else {
            nav_icons[i] = button_label(nav[i], symbols[i]);
        }
        lv_obj_add_event_cb(nav[i], tab_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    }
    lv_obj_add_event_cb(tile_view, tab_scrolled, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(tile_view, scroll_performance, LV_EVENT_SCROLL_BEGIN, NULL);
    lv_obj_add_event_cb(tile_view, scroll_performance, LV_EVENT_SCROLL_END, NULL);
    lv_tileview_set_tile(tile_view, tiles[HOME], LV_ANIM_OFF);
    select_tab(HOME);
    build_touch_test(screens[TOUCH_TEST]);
    build_touch_cal(screens[TOUCH_CAL]);
    build_rfid(screens[RFID_TEST]);
    build_buzzer(screens[BUZZ_TEST]);
    demo_timer = lv_timer_create(demo_tick, LV_DEF_REFR_PERIOD, NULL);
    lv_timer_pause(demo_timer);
    open_page(MAIN);
}

static void pump(uint32_t ms)
{
    uint32_t start = SDL_GetTicks();
    do {
        if (SDL_AtomicSet(&replay_requested, 0)) replay_demo();
        lv_timer_handler();
        SDL_Delay(2);
    } while (SDL_GetTicks() - start < ms);
}

static void mouse_event(uint32_t type, int x, int y)
{
    SDL_Event event = {0};
    const uint32_t id = SDL_GetWindowID(SDL_RenderGetWindow(lv_sdl_window_get_renderer(display)));
    event.type = type;
    if (type == SDL_MOUSEMOTION) {
        event.motion.windowID = id;
        event.motion.state = SDL_BUTTON_LMASK;
        event.motion.x = x;
        event.motion.y = y;
    } else {
        event.button.windowID = id;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
        event.button.x = x;
        event.button.y = y;
    }
    SDL_PushEvent(&event);
    pump(17);
}

static void tap(int x, int y)
{
    mouse_event(SDL_MOUSEBUTTONDOWN, x, y);
    mouse_event(SDL_MOUSEBUTTONUP, x, y);
}

static void swipe(int from, int to, int y)
{
    mouse_event(SDL_MOUSEBUTTONDOWN, from, y);
    for (int i = 1; i <= 10; ++i) {
        mouse_event(SDL_MOUSEMOTION, from + (to - from) * i / 10, y);
    }
    mouse_event(SDL_MOUSEBUTTONUP, to, y);
    pump(460);
}

static bool capture(const char *path)
{
    lv_refr_now(display);
    lv_draw_buf_t *snapshot = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_ARGB8888);
    if (snapshot == NULL) return false;
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormatFrom(
        snapshot->data, snapshot->header.w, snapshot->header.h, 32,
        snapshot->header.stride, SDL_PIXELFORMAT_ARGB8888);
    bool success = surface && SDL_SaveBMP(surface, path) == 0;
    if (surface) SDL_FreeSurface(surface);
    lv_draw_buf_destroy(snapshot);
    return success;
}

static int verify(void)
{
    FILE *report = fopen("validation.txt", "w");
    if (!report) return 2;
    unsigned failures = 0;
#define CHECK(condition, name) do { \
    bool ok = (condition); fprintf(report, "%s %s\n", ok ? "PASS" : "FAIL", name); \
    failures += !ok; \
} while (0)

    pump(80);
    CHECK(page == MAIN && lv_tileview_get_tile_active(tile_view) == tiles[HOME], "initial Home");
    CHECK(capture("01-home.bmp"), "capture Home");
    swipe(211, 28, 174);
    CHECK(lv_tileview_get_tile_active(tile_view) == tiles[SENSORS], "swipe Home to Sensors");
    CHECK(capture("02-sensors.bmp"), "capture Sensors");
    tap(113, 245);
    CHECK(!imu_zeroed, "IMU zero waits for confirmation");
    tap(113, 245);
    CHECK(imu_zeroed && strcmp(lv_label_get_text(door_angle), "0.0°") == 0, "confirm simulated zero");
    swipe(212, 27, 169);
    CHECK(page == MAIN && lv_tileview_get_tile_active(tile_view) == tiles[SETTINGS], "swipe Sensors to Settings");
    CHECK(capture("03-settings.bmp"), "capture Settings");
    swipe(212, 28, 75);
    CHECK(page == MAIN && lv_tileview_get_tile_active(tile_view) == tiles[SETTINGS], "edge swipe cancels click");
    tap(116, 68);
    CHECK(page == TOUCH_TEST, "open touch test");
    tap(169, 166);
    CHECK(last_touch.x == 169 && last_touch.y == 166, "touch position");
    CHECK(capture("04-touch.bmp"), "capture Touch test");
    swipe(200, 30, 141);
    CHECK(page == TOUCH_TEST, "touch test does not turn page");
    tap(26, 23);
    CHECK(page == MAIN, "return to Settings");
    tap(111, 123);
    CHECK(page == TOUCH_CAL && cal_points == 0, "open calibration");
    CHECK(capture("05-calibration.bmp"), "capture Calibration");
    tap(118, 151);
    CHECK(cal_points == 0, "wrong calibration point ignored");
    swipe(204, 48, 151);
    CHECK(page == TOUCH_CAL && cal_points == 0, "drag ending on crosshair cannot calibrate");
    tap(48, 151);
    CHECK(cal_points == 1 && strcmp(lv_label_get_text(cal_step), "2 / 2") == 0, "first calibration point");
    tap(192, 151);
    CHECK(cal_points == 2 && !lv_obj_has_flag(cal_done, LV_OBJ_FLAG_HIDDEN), "second calibration point");
    tap(113, 289);
    CHECK(page == MAIN, "calibration returns to Settings");
    tap(113, 175);
    CHECK(page == RFID_TEST && reader_online, "open RFID test");
    tap(119, 171);
    CHECK(card_count == 1 && strcmp(lv_label_get_text(last_uid), uids[0]) == 0, "simulated RFID UID");
    CHECK(capture("06-rfid.bmp"), "capture RFID test");
    tap(190, 82);
    tap(119, 171);
    CHECK(!reader_online && card_count == 1, "offline reader does not report a fresh UID");
    tap(190, 82);
    tap(119, 171);
    CHECK(reader_online && strcmp(lv_label_get_text(last_uid), uids[1]) == 0, "reader reconnect and new UID");
    tap(26, 23);
    tap(111, 226);
    CHECK(page == BUZZ_TEST, "open Buzzer test");
    tap(115, 229);
    CHECK(buzzer_on, "buzzer pulse visible");
    pump(140);
    CHECK(!buzzer_on && strcmp(lv_label_get_text(buzzer_state), "Last pulse: 120 ms") == 0, "buzzer pulse ends");
    CHECK(capture("07-buzzer.bmp"), "capture Buzzer test");
    tap(26, 23);
    tap(41, 300);
    pump(460);
    CHECK(page == MAIN && lv_tileview_get_tile_active(tile_view) == tiles[HOME], "tap dock to return Home");
    tap(201, 300);
    pump(460);
    CHECK(lv_tileview_get_tile_active(tile_view) == tiles[SETTINGS], "dock can jump directly to Settings");
    swipe(25, 205, 169);
    CHECK(lv_tileview_get_tile_active(tile_view) == tiles[SENSORS], "swipe back to Sensors");
    swipe(26, 209, 171);
    CHECK(lv_tileview_get_tile_active(tile_view) == tiles[HOME], "swipe back to Home");
    CHECK(!perf_visible && lv_obj_has_flag(perf_panel, LV_OBJ_FLAG_HIDDEN), "performance panel defaults to hidden");
    lv_area_t door_area;
    lv_obj_get_coords(door_image, &door_area);
    /* Image drawing has a one-pixel margin for the edge. */
    audit_bounds = door_area;
    ++audit_bounds.x2;
    ++audit_bounds.y2;
    audit_bytes = 0;
    audit_escaped = false;
    audit_active = true;
    set_door_frame(validation_door_count - 1);
    lv_refr_now(display);
    audit_active = false;
    CHECK(!audit_escaped && audit_bytes > 0 && audit_bytes < 40000, "door flush stays inside its patch and edge margin");
    fprintf(report, "Door flush span: (%d,%d)-(%d,%d)\n", (int)audit_actual.x1, (int)audit_actual.y1,
            (int)audit_actual.x2, (int)audit_actual.y2);
    fprintf(report, "Door patch: %d x %d, %u RGB565 bytes submitted\n",
            (int)lv_area_get_width(&door_area), (int)lv_area_get_height(&door_area), audit_bytes);

    audit_bounds = (lv_area_t){ .x1 = 0, .y1 = 209, .x2 = WIDTH - 1, .y2 = 270 };
    audit_bytes = 0;
    audit_escaped = false;
    audit_active = true;
    set_range_tenths(180);
    move_range_dot(180);
    lv_refr_now(display);
    audit_active = false;
    CHECK(!audit_escaped && audit_bytes > 0 && audit_bytes < 10000, "distance flush stays inside its ruler area");
    fprintf(report, "Range flush span: (%d,%d)-(%d,%d)\n", (int)audit_actual.x1, (int)audit_actual.y1,
            (int)audit_actual.x2, (int)audit_actual.y2);
    fprintf(report, "Distance (68.0 to 18.0 cm): %u RGB565 bytes submitted\n", audit_bytes);
    CHECK(capture("08-local-motion.bmp"), "capture local door and ruler update");
    set_door_frame(0);
    set_range_tenths(RANGE_IDLE_TENTHS);
    move_range_dot(RANGE_IDLE_TENTHS);
    pump(40);

    tap(179, 20);
    CHECK(perf_visible && perf_sampling && lv_obj_is_visible(perf_panel), "top button shows performance panel");
    mouse_event(SDL_MOUSEBUTTONDOWN, 179, 20);
    mouse_event(SDL_MOUSEMOTION, 150, 20);
    mouse_event(SDL_MOUSEMOTION, 124, 20);
    CHECK(lv_obj_get_scroll_x(tile_view) > 0 && !perf_sampling && perf_visible &&
          lv_obj_get_x(perf_button) == 163 && lv_obj_get_x(perf_panel) == 107,
          "monitor follows Home while swiping from its button and pauses sampling");
    for (int x = 108; x >= 12; x -= 16) mouse_event(SDL_MOUSEMOTION, x, 20);
    mouse_event(SDL_MOUSEBUTTONUP, 12, 20);
    pump(460);
    CHECK(lv_tileview_get_tile_active(tile_view) == tiles[SENSORS] && !perf_sampling && perf_visible &&
          !lv_obj_is_visible(perf_button) && !lv_obj_is_visible(perf_panel), "monitor is absent on Sensors");
    CHECK(capture("10-sensors-no-monitor.bmp"), "capture Sensors with Home monitor enabled");
    tap(201, 300);
    pump(460);
    CHECK(lv_tileview_get_tile_active(tile_view) == tiles[SETTINGS] && !perf_sampling &&
          !lv_obj_is_visible(perf_button) && !lv_obj_is_visible(perf_panel), "monitor is absent on Settings");
    CHECK(capture("11-settings-no-monitor.bmp"), "capture Settings with Home monitor enabled");
    tap(116, 68);
    CHECK(page == TOUCH_TEST && !perf_sampling && !lv_obj_is_visible(perf_button), "monitor stays off in a test screen");
    tap(26, 23);
    tap(41, 300);
    pump(460);
    CHECK(lv_tileview_get_tile_active(tile_view) == tiles[HOME] && perf_sampling &&
          lv_obj_is_visible(perf_panel), "returning Home restores the open monitor");

    SDL_Event replay = {0};
    replay.type = SDL_KEYDOWN;
    replay.key.keysym.sym = SDLK_SPACE;
    SDL_PushEvent(&replay);
    pump(10);
    unsigned door_updates = 0, range_updates = 0, range_samples = 0;
    bool performance_captured = false;
    while (lv_tick_elaps(demo_started) < 1665) {
        unsigned last_frame = demo_frame, last_sample = demo_distance;
        int last_x = range_dot_x;
        pump(10);
        door_updates += demo_frame != last_frame;
        range_updates += range_dot_x != last_x;
        range_samples += demo_distance != last_sample;
        if (!performance_captured && lv_tick_elaps(demo_started) >= 1200) {
            performance_captured = capture("09-performance.bmp");
        }
    }
    CHECK(demo_distance == 180 && demo_frame == validation_door_count - 1, "demo reaches full open and near range");
    CHECK(door_updates >= 22 && range_updates > 2 * range_samples, "door and range move in more steps than before");
    fprintf(report, "Opening demo: %u distinct door updates, %u dot updates, %u numeric updates\n",
            door_updates, range_updates, range_samples);
    CHECK(strstr(lv_label_get_text(perf_label), "Flush") != NULL, "performance panel reports sampled display work");
    CHECK(performance_captured, "capture performance panel");
    tap(179, 20);
    CHECK(!perf_visible && !perf_sampling && lv_obj_has_flag(perf_panel, LV_OBJ_FLAG_HIDDEN), "top button hides performance panel");
    pump(2600);
    CHECK(demo_frame == 0 && demo_distance == RANGE_IDLE_TENTHS && range_dot_x == 147 &&
          strcmp(lv_label_get_text(home_title), "Armed") == 0, "demo returns to idle");

    fprintf(report, "%u failure(s)\n", failures);
    fclose(report);
#undef CHECK
    return failures != 0;
}

int main(int argc, char **argv)
{
    const bool testing = argc == 2 && strcmp(argv[1], "--verify") == 0;
    if (testing) {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        SDL_setenv("SDL_RENDER_DRIVER", "software", 1);
    }
    lv_init();
    display = lv_sdl_window_create(WIDTH, HEIGHT);
    if (!display) return 1;
    lv_sdl_window_set_title(display, "HomeGuard UI Validation | 240 x 320");
    lv_sdl_window_set_resizeable(display, false);
    mouse = lv_sdl_mouse_create();
    if (!mouse) return 1;
    lv_indev_set_scroll_limit(mouse, SWIPE_LIMIT);
    build_ui();
    SDL_AddEventWatch(watch_keys, NULL);
    if (testing) {
        int result = verify();
        SDL_DelEventWatch(watch_keys, NULL);
        return result;
    }

    while (lv_display_get_next(NULL) != NULL) pump(5);
    SDL_DelEventWatch(watch_keys, NULL);
    return 0;
}

