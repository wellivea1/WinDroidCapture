#ifndef AWM_APP_UI_H
#define AWM_APP_UI_H
#include "../manager.h"
#include "../preview_worker.h"
#include "qrcodegen.h"
#include <commctrl.h>

#define UI_ICON_REFRESH L"\uE72C"  /* Segoe Fluent Icons */

/* Control IDs (1..255). Static field labels use (id + 128) where paired. */
enum {
    /* Global shell */
    UI_TABS = 10,
    UI_STATUS = 11,
    UI_OUTPUT_STRIP = 12,
    UI_ACTION_BAND = 13,
    UI_NOTICE = 14,
    UI_DETAILS_BTN = 15,
    UI_START = 16,
    UI_OUT_COPY_CAM = 17,
    UI_OUT_COPY_MIC = 18,
    UI_OUT_MUTE = 19,
    UI_OUT_TEST = 20,

    /* Capture page toolbar, preview HUD, inspector */
    UI_DEVICE_BTN = 21,
    UI_CAPTURE_REFRESH = 22,
    UI_SRC_CAMERA = 23,
    UI_SRC_SCREEN = 24,
    UI_ZOOM_OUT = 25,
    UI_ZOOM_MENU = 26,
    UI_ZOOM_IN = 27,
    UI_HIDE = 28,
    UI_SHOW_PREVIEW = 29,
    UI_SELECTOR = 30,
    UI_PRESET = 31,
    UI_ORIENTATION = 32,
    UI_AUDIO = 33,
    UI_AUDIO_METER = 34,
    UI_AUDIO_MUTE = 35,
    UI_ROTATION = 36,
    UI_FRAMING = 37,
    UI_MIRROR = 38,
    UI_RESET_VIEW = 39,
    UI_ADVANCED = 40,
    UI_WIDTH = 41,
    UI_HEIGHT = 42,
    UI_FPS = 43,
    UI_BITRATE = 44,
    UI_CODEC = 45,
    UI_ENCODER = 46,
    UI_ZOOM = 47,
    UI_APPLY_ADVANCED = 48,
    UI_PROPERTY_SCROLL = 49,
    UI_VALIDATION_HINT = 50,
    UI_SCREEN_HINT = 51,
    UI_SOURCE_TITLE = 52,
    UI_AUDIO_TITLE = 53,
    UI_TRANSFORM_TITLE = 54,

    /* Devices page */
    UI_DEV_REFRESH = 60,
    UI_DEV_LIST_VIEW = 61,
    UI_DEV_DETAILS_CARD = 62,
    UI_DEV_DETAILS_TOGGLE = 63,
    UI_DEV_USB_TOGGLE = 64,
    UI_DEV_USB_TEXT = 65,
    UI_DEV_WL_REFRESH = 66,
    UI_DEV_WL_QR = 67,
    UI_DEV_WL_LIST = 68,
    UI_DEV_MANUAL_TOGGLE = 69,
    UI_PAIR_ADDRESS = 70,
    UI_PAIR_CODE = 71,
    UI_CONNECT_ADDRESS = 72,
    UI_PAIR = 73,
    UI_CONNECT = 74,
    UI_DISCONNECT = 75,
    UI_DEV_SCROLL = 76,
    UI_DEV_PIN_EDIT = 77,
    UI_DEV_PIN_SUBMIT = 78,
    UI_DEV_PIN_CANCEL = 79,

    /* Settings page (unified 860 DIP centered cards + sticky footer) */
    UI_SET_SCROLL = 80,
    UI_INSTALL_CAMERA = 81,
    UI_REGISTER_CAMERA = 82,
    UI_INSTALL_MIC = 83,
    UI_DRIVER_LINK = 84,
    UI_OUTPUT_FORMAT = 85,
    UI_VIDEO_PACING = 86,
    UI_PREVIEW_SCALE = 87,
    UI_PIPELINE_SCALE = 88,
    UI_THEME = 89,
    UI_AUTO_SELECT = 90,
    UI_SELECT_WIRELESS = 91,
    UI_RECONNECT = 92,
    UI_ADB = 93,
    UI_BROWSE_ADB = 94,
    UI_SCRCPY = 95,
    UI_BROWSE_SCRCPY = 96,
    UI_APPLY_PATHS = 97,
    UI_ADB_LINK = 98,
    UI_SCRCPY_LINK = 99,
    UI_SET_SAVE = 100,
    UI_SET_SAVE_STATUS = 101,
    UI_VERSIONS = 102,

    /* Diagnostics page */
    UI_DIAG_TRACE = 110,
    UI_DIAG_COPY = 111,
    UI_DIAG_SAVE = 112,
    UI_DIAG_SUMMARY = 113,
    UI_DIAG_STAGES = 114,
    UI_DIAG_SPLITTER = 115,
    UI_DIAG_FOLLOW = 116,
    UI_DIAG_CLEAR = 117,
    UI_LOG = 118,
    UI_DIAG_HSCROLL = 119,
    UI_DIAG_VSCROLL = 120,

    /* Receiver dialog controls */
    UI_RCV_TEST_CAM = 121,
    UI_RCV_TEST_MIC = 122,
    UI_RCV_CANCEL = 123,
    UI_RCV_CLOSE = 124
};

/* Semantic button styling roles for owner-draw theme.c */
typedef enum {
    BTN_STANDARD = 0,
    BTN_PRIMARY,
    BTN_FLAT,
    BTN_SEGMENT_LEFT,
    BTN_SEGMENT_RIGHT,
    BTN_CHOOSER,
    BTN_DISCLOSURE,
    BTN_COMPACT,
    BTN_DESTRUCTIVE
} UiButtonKind;

typedef enum { UI_TONE_NEUTRAL, UI_TONE_READY, UI_TONE_PENDING, UI_TONE_WARNING, UI_TONE_FAILURE } UIStatusTone;
typedef struct UIStatusItem { wchar_t label[20], value[48]; UIStatusTone tone; RECT hit; } UIStatusItem;

/* Complete 22-token palette matching specs/style.css verbatim */
typedef struct ThemePalette {
    COLORREF bg, surface, surface_alt, nav;
    COLORREF text, muted;
    COLORREF border, control_border;
    COLORREF accent, on_accent, accent_hover, accent_pressed;
    COLORREF hover, pressed, focus;
    COLORREF warning, success, info, error;
    COLORREF preview, preview_text, meter_track;
} ThemePalette;

/* Local receiver verification evidence (10 rows, Camera & Microphone independently) */
typedef struct ReceiverEvidence {
    bool ran, ok;
    wchar_t endpoint_opened[48];
    wchar_t format_negotiated[64];
    wchar_t buffers_received[48];
    wchar_t stopped_slate[48];
    wchar_t live_video[48];
    wchar_t pcm_verified[48];
    wchar_t muted_silence[48];
    wchar_t stopped_silence[48];
    wchar_t buffer_count[48];
    wchar_t duration_us[48];
} ReceiverEvidence;

/* Per-stage live timing trace circular buffer (Diagnostics Timing trace) */
typedef struct StageTrace {
    uint64_t ring[128];
    uint32_t head, ring_count;
    uint64_t total_samples, max_us, dropped, errors;
    double rate_hz;
} StageTrace;

typedef struct AppUI {
    HINSTANCE instance;
    HWND window, pages[4], controls[256], tooltip;
    HWND preview_panel, preview_header, preview_collapsed_bar, canvas, placeholder;
    HWND inspector_panel, property_viewport, property_content;
    HWND devices_viewport, devices_content;
    HWND settings_viewport, settings_content, settings_footer;
    HWND chooser_popup, qr_popup, receiver_dialog;

    HFONT font, font_med, heading, font_small, font_title, mono, icons;
    HBRUSH bg_brush, surface_brush, surface_alt_brush, nav_brush;
    ThemePalette pal;
    UINT dpi;
    bool dark, high_contrast, theme_ready, compact_layout;
    unsigned theme_mode;

    int page; /* 0 Capture, 1 Devices, 2 Settings, 3 Diagnostics */
    int property_scroll, property_content_height, property_fields_width;
    int devices_scroll, devices_content_height;
    int settings_scroll, settings_content_height;
    int diag_split_pct; /* default 58 */
    int diag_stage_sel, diag_stage_scroll_x, diag_stage_scroll_y, diag_wheel_rem;
    int wheel_remainder;
    int hot_tab, hot_status;
    HWND last_focus;
    HDWP layout_batch;

    /* Owner-draw metadata */
    UiButtonKind btn_kind[256];
    bool btn_checked[256];
    bool ctrl_invalid[256];
    HWND hot_ctrl;

    /* Shell status & notice */
    UIStatusItem status[4];
    UIStatusTone notice_tone;
    wchar_t notice_text[1024];

    /* Authoritative controller/view state */
    NativeManager *manager;
    NativeView *view;
    NativeCaptureProfile profile;
    Device selected, inspected;
    PreviewWorker *renderer;
    bool fixture_mode; /* true inside awm-ui-layout-tests.exe */

    /* UI interaction state */
    bool loading, closing, settings_loaded, probing, user_deselected;
    bool hide_preview, advanced_open, dev_details_open, dev_usb_open, dev_manual_open;
    bool settings_dirty, settings_pending, settings_saving, settings_save_failed, advanced_dirty;
    uint32_t settings_save_req;
    unsigned pending_preview, pending_pipeline, pending_width, pending_fps, pending_theme, pending_pacing, pending_sflags;
    unsigned probe_revision, last_rejected_rev;
    int last_phone_count;
    uint32_t last_log_gen;
    size_t last_log_len;
    bool diag_follow, timing_trace_on, trace_has_rows;
    StageTrace diag_trace[10];
    ULONGLONG trace_last_sample_ms;
    uint64_t trace_prev_frames, trace_prev_cam_reqs, trace_prev_audio, trace_prev_presented;
    uint32_t trace_video_epoch;
    char device_key[24576], caps_key[1024];
    unsigned active_framing;
    uint64_t view_revision;
    ULONGLONG last_mdns_poll;

    /* Live zoom & pan */
    float active_zoom, active_pan_x, active_pan_y;
    bool dragging_preview, drag_zoom_mode;
    POINT drag_start;
    float drag_start_zoom, drag_start_pan_x, drag_start_pan_y, drag_anchor_u, drag_anchor_v;

    /* Inline wireless PIN pairing state (Devices page & Chooser) */
    int pin_target_phone; /* -1 = none */
    char pin_phone_id[128], chooser_pin_id[128];
    char pin_pair_addr[128], pin_connect_addr[128];
    wchar_t pin_error[128];

    /* Pair with QR popup state */
    AwmQrCode qr_code;
    char qr_service[64], qr_password[64];
    ULONGLONG qr_expires_at;
    int qr_last_sec;
    wchar_t qr_status_text[256];
    UIStatusTone qr_status_tone;
    bool qr_active;
    uint32_t qr_session_id, qr_next_session;
    HBITMAP qr_dib;
    void *qr_dib_bits;
    size_t qr_dib_bytes;

    /* Local receiver verification dialog state */
    Process rcv_proc;
    bool rcv_running, rcv_testing_cam;
    char rcv_output[8192];
    ReceiverEvidence rcv_cam, rcv_mic;
    wchar_t receiver_summary[128];

    /* Stored layout rectangles for custom painting & automated geometry tests */
    RECT nav_rect, output_strip_rect, action_band_rect;
    RECT preview_rect, preview_header_rect, preview_body_rect, inspector_rect;
    RECT dev_left_card, dev_right_card, dev_details_rect;
    RECT set_cards[4];
    RECT diag_summary_rect, diag_stages_rect, diag_stage_header_rect, diag_log_frame_rect;
    int chooser_scroll;
    bool chooser_manual_open;
    int chooser_pin_phone;
    int rcv_scroll;
} AppUI;

/* Main lifecycle & fixture entrypoints */
int app_ui_run(HINSTANCE instance, int show);
AppUI *app_ui_create_fixture(HINSTANCE instance, int client_w, int client_h, unsigned dpi, unsigned theme_mode);
void app_ui_destroy_fixture(AppUI *a);
void app_ui_refresh_fixture(AppUI *a);

/* Shared UI utilities */
int ui_px(const AppUI *a, int dip);
int ui_dip(const AppUI *a, int pixels);
HWND ui_control(AppUI *a, HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int id);
HWND ui_button(AppUI *a, HWND parent, const wchar_t *text, int id, UiButtonKind kind);
HWND ui_combo(AppUI *a, HWND parent, int id);
HWND ui_edit(AppUI *a, HWND parent, int id, DWORD style);
void ui_item(HWND h, const wchar_t *text);
void ui_select(HWND h, int index);
void ui_check(HWND h, bool checked);
void ui_enable(HWND h, bool enabled);
void ui_show_mode(HWND h, int mode);
void ui_set(HWND h, const wchar_t *text);
void ui_text(HWND h, const char *text);
void ui_move(AppUI *a, HWND h, int x, int y, int w, int height);
void ui_tooltip_set(AppUI *a, HWND ctrl, const wchar_t *text);
void ui_copy(AppUI *a, const wchar_t *text);
void ui_send(AppUI *a, NativeAction action);
void ui_save_profile(AppUI *a);
void ui_select_device(AppUI *a, const Device *d);
void ui_switch_page(AppUI *a, int page);
void ui_set_notice(AppUI *a, const wchar_t *text, UIStatusTone tone);
void ui_set_zoom(AppUI *a, float zoom, float pan_x, float pan_y);
void ui_set_mute(AppUI *a, bool muted);
void ui_set_invalid(AppUI *a, int id, bool invalid);
void ui_layout(AppUI *a);
void ui_preview_state(AppUI *a);

/* Theme & painting primitives (theme.c) */
void ui_palette_fill(ThemePalette *pal, bool dark, bool high_contrast);
void ui_theme_attach(AppUI *a, HWND control, const wchar_t *cls, DWORD style);
void ui_scrollbar_update(HWND bar, int extent, int page, int position);
void ui_theme_update(AppUI *a, unsigned mode, bool force);
bool ui_theme_message(AppUI *a, HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *result);
bool ui_heading_id(int id);
void ui_fill_rect(HDC dc, const RECT *r, COLORREF color);
void ui_draw_border(const AppUI *a, HDC dc, RECT r, COLORREF color);
void ui_draw_round_rect(const AppUI *a, HDC dc, RECT r, COLORREF fill, COLORREF border, COLORREF outer_bg);
void ui_draw_rule(HDC dc, int x, int y, int end, COLORREF color, bool vertical);
void ui_draw_text(HDC dc, HFONT font, RECT r, const wchar_t *text, COLORREF color, UINT flags);
void ui_draw_dot(HDC dc, int x, int y, int diameter, COLORREF color);
void ui_draw_dot_on(HDC dc, int x, int y, int diameter, COLORREF color, COLORREF bg);
void ui_draw_badge(const AppUI *a, HDC dc, RECT r, const wchar_t *text, COLORREF fg, COLORREF bg, COLORREF border);
void ui_draw_chevron(const AppUI *a, HDC dc, RECT bounds, int dir, COLORREF color); /* 0=down,1=up,2=right */
COLORREF ui_tone_color(const AppUI *a, UIStatusTone tone);
bool ui_capture_locked(const AppUI *a);
bool ui_mute_available(const AppUI *a);

/* Pages, popups & dialogs */
void capture_page_create(AppUI *a);
void capture_page_layout(AppUI *a, int w, int h);
void capture_property_layout(AppUI *a, int body_height);
void capture_property_scroll(AppUI *a);
void capture_page_update(AppUI *a);
void capture_page_sync_zoom(AppUI *a);
void ui_profile_controls(AppUI *a);
bool capture_page_command(AppUI *a, int id, int code);
void capture_toggle_preview(AppUI *a);

void device_chooser_open(AppUI *a);
void device_chooser_close(AppUI *a);
void device_chooser_refresh(AppUI *a);

void devices_page_create(AppUI *a);
void devices_page_layout(AppUI *a, int w, int h);
void devices_page_scroll(AppUI *a);
void devices_page_update(AppUI *a, bool devices_changed);
bool devices_page_command(AppUI *a, int id, int code);
void devices_page_paint(AppUI *a, HDC dc);
bool devices_page_mouse(AppUI *a, HWND h, UINT m, WPARAM w, LPARAM l);

void qr_popup_open(AppUI *a, HWND anchor);
void qr_popup_close(AppUI *a);
void qr_popup_tick(AppUI *a);

void settings_page_create(AppUI *a);
void settings_page_layout(AppUI *a, int w, int h);
void settings_page_scroll(AppUI *a);
void settings_page_update(AppUI *a);
bool settings_page_command(AppUI *a, int id, int code);
void settings_page_paint(AppUI *a, HDC dc);

void diagnostics_page_create(AppUI *a);
void diagnostics_page_layout(AppUI *a, int w, int h);
void diagnostics_page_update(AppUI *a);
void diagnostics_page_sample(AppUI *a);
bool diagnostics_page_command(AppUI *a, int id, int code);
void diagnostics_page_paint_summary(AppUI *a, HDC dc, RECT r);
void diagnostics_page_paint_stages(AppUI *a, HDC dc, RECT r);
bool diagnostics_page_stages_input(AppUI *a, HWND h, UINT m, WPARAM w, LPARAM l);

void receiver_dialog_open(AppUI *a);
void receiver_dialog_close(AppUI *a);
void receiver_dialog_tick(AppUI *a);
#endif
