#include "app_ui.h"
#include "../device_profile.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const float zoom_presets[] = {1.0f, 1.25f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 6.0f, 8.0f};

/* Strict numeric parsing (Issue #11.3: NEVER coerce invalid text to 0). */
static bool parse_strict_int(HWND h, int min_v, int max_v, int *out) {
    wchar_t s[64] = L"", *end = NULL;
    GetWindowTextW(h, s, 64);
    const wchar_t *p = s; while (*p == L' ' || *p == L'\t') p++;
    if (!*p) return false;
    long v = wcstol(p, &end, 10);
    while (end && (*end == L' ' || *end == L'\t')) end++;
    if (!end || *end != 0 || v < min_v || v > max_v) return false;
    *out = (int)v; return true;
}

static bool parse_strict_float(HWND h, float min_v, float max_v, float *out) {
    wchar_t s[64] = L"", *end = NULL;
    GetWindowTextW(h, s, 64);
    const wchar_t *p = s; while (*p == L' ' || *p == L'\t') p++;
    if (!*p) return false;
    double v = wcstod(p, &end);
    while (end && (*end == L' ' || *end == L'\t')) end++;
    if (!end || *end != 0 || !isfinite(v) || v < (double)min_v || v > (double)max_v) return false;
    *out = (float)v; return true;
}

static void set_int(HWND h, int v) { wchar_t s[32]; swprintf(s, 32, L"%d", v); ui_set(h, s); }

static void field_lbl(AppUI *a, HWND p, int id, const wchar_t *text) {
    ui_control(a, p, L"STATIC", text, SS_LEFT | SS_NOPREFIX, id + 128);
}

void capture_page_sync_zoom(AppUI *a) {
    if (!a || !a->controls[UI_ZOOM_MENU]) return;
    int pct = (int)(a->active_zoom * 100.0f + 0.5f);
    wchar_t txt[32]; swprintf(txt, 32, L"%d%%", pct);
    ui_set(a->controls[UI_ZOOM_MENU], txt);
    ui_enable(a->controls[UI_ZOOM_OUT], a->active_zoom > 1.005f);
    ui_enable(a->controls[UI_ZOOM_IN], a->active_zoom < 7.995f);
}

void capture_toggle_preview(AppUI *a) {
    if (!a) return;
    a->hide_preview = !a->hide_preview;
    ui_layout(a);
}

void capture_page_create(AppUI *a) {
    HWND p = a->pages[0];

    /* Top 36 DIP single-row Capture toolbar: Device Chooser + Refresh + Source [Camera|Screen] */
    ui_button(a, p, L"No device selected", UI_DEVICE_BTN, BTN_CHOOSER);
    ui_button(a, p, L"Refresh devices", UI_CAPTURE_REFRESH, BTN_FLAT);
    ui_tooltip_set(a, a->controls[UI_CAPTURE_REFRESH], L"Refresh devices");
    ui_button(a, p, L"Camera", UI_SRC_CAMERA, BTN_SEGMENT_LEFT);
    ui_button(a, p, L"Screen", UI_SRC_SCREEN, BTN_SEGMENT_RIGHT);
    a->btn_checked[UI_SRC_CAMERA] = true;

    /* Preview Panel (bordered container with 34 DIP HUD header + #000000 canvas/placeholder) */
    a->preview_panel = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, p, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->preview_panel, GWLP_USERDATA, (LONG_PTR)a);
    a->preview_header = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, a->preview_panel, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->preview_header, GWLP_USERDATA, (LONG_PTR)a);
    ui_button(a, a->preview_header, L"−", UI_ZOOM_OUT, BTN_COMPACT);
    ui_button(a, a->preview_header, L"100%", UI_ZOOM_MENU, BTN_COMPACT);
    ui_button(a, a->preview_header, L"+", UI_ZOOM_IN, BTN_COMPACT);
    ui_button(a, a->preview_header, L"Hide", UI_HIDE, BTN_COMPACT);
    a->canvas = CreateWindowExW(0, L"AWMCompactCanvas", L"", WS_CHILD, 0, 0, 1, 1, a->preview_panel, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->canvas, GWLP_USERDATA, (LONG_PTR)a);
    a->placeholder = CreateWindowExW(0, L"AWMCompactPlaceholder", L"Output preview\nChoose a device and start capture.", WS_CHILD | WS_VISIBLE, 0, 0, 1, 1, a->preview_panel, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->placeholder, GWLP_USERDATA, (LONG_PTR)a);

    /* Collapsed Preview Bar (36 DIP when hidden, matching 04_capture_hidden_preview_1120x720.png) */
    a->preview_collapsed_bar = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 1, 1, p, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->preview_collapsed_bar, GWLP_USERDATA, (LONG_PTR)a);
    ui_button(a, a->preview_collapsed_bar, L"Show", UI_SHOW_PREVIEW, BTN_COMPACT);

    /* Scrollable Source Settings Inspector (288..360 DIP wide, zero horizontal scroll) */
    a->inspector_panel = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, p, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->inspector_panel, GWLP_USERDATA, (LONG_PTR)a);
    a->property_viewport = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, a->inspector_panel, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->property_viewport, GWLP_USERDATA, (LONG_PTR)a);
    a->property_content = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, a->property_viewport, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->property_content, GWLP_USERDATA, (LONG_PTR)a);
    ui_control(a, a->inspector_panel, L"SCROLLBAR", L"Inspector scroll", SBS_VERT | WS_TABSTOP, UI_PROPERTY_SCROLL);

    HWND ic = a->property_content;
    /* Subsection 1: Source settings */
    ui_control(a, ic, L"STATIC", L"Source settings", SS_LEFT | SS_NOPREFIX, UI_SOURCE_TITLE);
    field_lbl(a, ic, UI_SELECTOR, L"Camera"); ui_combo(a, ic, UI_SELECTOR);
    ui_control(a, ic, L"STATIC", L"The entire phone display, including notifications, can be captured.", SS_LEFT | SS_NOPREFIX, UI_SCREEN_HINT);
    ui_show_mode(a->controls[UI_SCREEN_HINT], SW_HIDE);
    field_lbl(a, ic, UI_PRESET, L"Profile"); ui_combo(a, ic, UI_PRESET);
    field_lbl(a, ic, UI_ORIENTATION, L"Orientation"); ui_combo(a, ic, UI_ORIENTATION);

    /* Subsection 2: Audio */
    ui_control(a, ic, L"STATIC", L"Audio", SS_LEFT | SS_NOPREFIX, UI_AUDIO_TITLE);
    field_lbl(a, ic, UI_AUDIO, L"Source"); ui_combo(a, ic, UI_AUDIO);
    ui_item(a->controls[UI_AUDIO], L"Off");
    ui_item(a->controls[UI_AUDIO], L"Phone microphone");
    field_lbl(a, ic, UI_AUDIO_METER, L"Input level");
    ui_control(a, ic, L"STATIC", L"", SS_LEFT, UI_AUDIO_METER);
    ui_control(a, ic, L"BUTTON", L"Mute output", BS_AUTOCHECKBOX | WS_TABSTOP, UI_AUDIO_MUTE);

    /* Subsection 3: Live Transform (IDENTICAL in Camera & Screen modes!) */
    ui_control(a, ic, L"STATIC", L"Live Transform", SS_LEFT | SS_NOPREFIX, UI_TRANSFORM_TITLE);
    field_lbl(a, ic, UI_ROTATION, L"Rotation"); ui_combo(a, ic, UI_ROTATION);
    const wchar_t *rots[] = {L"0°", L"90°", L"180°", L"270°"};
    for (int i = 0; i < 4; i++) ui_item(a->controls[UI_ROTATION], rots[i]);
    field_lbl(a, ic, UI_FRAMING, L"Framing"); ui_combo(a, ic, UI_FRAMING);
    ui_item(a->controls[UI_FRAMING], L"Fit");
    ui_item(a->controls[UI_FRAMING], L"Fill");
    ui_control(a, ic, L"BUTTON", L"Horizontal Mirror", BS_AUTOCHECKBOX | WS_TABSTOP, UI_MIRROR);
    ui_button(a, ic, L"Reset View", UI_RESET_VIEW, BTN_STANDARD);

    /* Subsection 4: Collapsed Advanced disclosure */
    ui_button(a, ic, L"Advanced", UI_ADVANCED, BTN_DISCLOSURE);
    const int edit_ids[] = {UI_WIDTH, UI_HEIGHT, UI_FPS, UI_BITRATE, UI_ENCODER, UI_ZOOM};
    const wchar_t *edit_lbls[] = {L"Camera width", L"Camera height", L"Requested FPS", L"Bitrate (Mbps)", L"Encoder (blank = auto)", L"Hardware zoom"};
    for (int i = 0; i < 6; i++) { field_lbl(a, ic, edit_ids[i], edit_lbls[i]); ui_edit(a, ic, edit_ids[i], 0); }
    field_lbl(a, ic, UI_CODEC, L"Codec"); ui_combo(a, ic, UI_CODEC);
    ui_item(a->controls[UI_CODEC], L"H.264"); ui_item(a->controls[UI_CODEC], L"H.265"); ui_item(a->controls[UI_CODEC], L"AV1");
    ui_control(a, ic, L"STATIC", L"", SS_LEFT | SS_NOPREFIX, UI_VALIDATION_HINT);
    ui_button(a, ic, L"Apply advanced", UI_APPLY_ADVANCED, BTN_STANDARD);

    ui_profile_controls(a);
    capture_page_sync_zoom(a);
}

void capture_property_layout(AppUI *a, int body_height) {
    if (!a->inspector_panel) return;
    RECT ir; GetClientRect(a->inspector_panel, &ir);
    int inner_w = ui_dip(a, ir.right) - 2; if (inner_w < 200) inner_w = 200;
    int pad = a->compact_layout ? 8 : 10;
    int sb_w = 10;
    int fw = inner_w - 2 * pad - sb_w;
    if (a->compact_layout && fw > 258) fw = 258;
    if (fw < 160) fw = 160;
    /* Subtract BOTH 1px frame borders so viewport height never bleeds a 1px sliver */
    int vh = body_height - 2 - 2 * pad; if (vh < 60) vh = 60;

    bool is_screen = (a->profile.kind == CAPTURE_SCREEN);
    int y = 0;
    /* Source settings — exact pixel alignment matching 01_capture & 06_capture_compact */
    ui_move(a, a->controls[UI_SOURCE_TITLE], 0, y, fw, 20); y += 27;
    ui_move(a, a->controls[UI_SELECTOR + 128], 0, y, fw - 64, 18); y += 22;
    ui_move(a, a->controls[UI_SELECTOR], 0, y, fw, 220); y += 36;
    ui_show_mode(a->controls[UI_SCREEN_HINT], is_screen ? SW_SHOW : SW_HIDE);
    if (is_screen) { ui_move(a, a->controls[UI_SCREEN_HINT], 0, y - 2, fw, 32); y += 34; }
    ui_move(a, a->controls[UI_PRESET + 128], 0, y, fw - 64, 18); y += 22;
    ui_move(a, a->controls[UI_PRESET], 0, y, fw, 220); y += 36;
    ui_show_mode(a->controls[UI_ORIENTATION + 128], is_screen ? SW_SHOW : SW_HIDE);
    ui_show_mode(a->controls[UI_ORIENTATION], is_screen ? SW_SHOW : SW_HIDE);
    if (is_screen) {
        ui_move(a, a->controls[UI_ORIENTATION + 128], 0, y, fw - 64, 18); y += 22;
        ui_move(a, a->controls[UI_ORIENTATION], 0, y, fw, 220); y += 36;
    }

    /* Audio */
    y += 13;
    ui_move(a, a->controls[UI_AUDIO_TITLE], 0, y, fw, 20); y += 25;
    ui_move(a, a->controls[UI_AUDIO + 128], 0, y, fw - 64, 18); y += 22;
    ui_move(a, a->controls[UI_AUDIO], 0, y, fw, 160); y += 41;
    bool show_meter = a->profile.audio;
    ui_show_mode(a->controls[UI_AUDIO_METER + 128], show_meter ? SW_SHOW : SW_HIDE);
    ui_show_mode(a->controls[UI_AUDIO_METER], show_meter ? SW_SHOW : SW_HIDE);
    ui_show_mode(a->controls[UI_AUDIO_MUTE], show_meter ? SW_SHOW : SW_HIDE);
    if (show_meter) {
        ui_move(a, a->controls[UI_AUDIO_METER + 128], 0, y, fw, 18); y += 20;
        ui_move(a, a->controls[UI_AUDIO_METER], 0, y, fw, 20); y += 30;
        ui_move(a, a->controls[UI_AUDIO_MUTE], 0, y, fw - 56, 24); y += 28;
    }

    /* Live Transform */
    y += 12;
    ui_move(a, a->controls[UI_TRANSFORM_TITLE], 0, y, fw, 20); y += 25;
    ui_move(a, a->controls[UI_ROTATION + 128], 0, y, fw - 56, 18); y += 22;
    ui_move(a, a->controls[UI_ROTATION], 0, y, fw, 200); y += 38;
    ui_move(a, a->controls[UI_FRAMING + 128], 0, y, fw - 56, 18); y += 22;
    ui_move(a, a->controls[UI_FRAMING], 0, y, fw, 160); y += 39;
    ui_move(a, a->controls[UI_MIRROR], 0, y, fw - 56, 24); y += 30;
    ui_move(a, a->controls[UI_RESET_VIEW], 0, y, 96, 28); y += 38;

    /* Advanced disclosure */
    a->btn_checked[UI_ADVANCED] = a->advanced_open;
    ui_move(a, a->controls[UI_ADVANCED], 0, y, fw, 26); y += 30;

    bool has_hw_zoom = !is_screen && a->view->features.zoom;
    Camera *cam = NULL;
    for (int i = 0; i < a->view->capabilities.camera_count; i++)
        if (!strcmp(a->view->capabilities.cameras[i].id, a->profile.camera.id)) cam = &a->view->capabilities.cameras[i];
    has_hw_zoom = has_hw_zoom && cam && !cam->physical && cam->zoom_min > 0 && cam->zoom_max > cam->zoom_min;

    const int adv_ids[] = {UI_WIDTH, UI_HEIGHT, UI_FPS, UI_CODEC, UI_BITRATE, UI_ENCODER, UI_ZOOM};
    for (unsigned i = 0; i < ARRAYSIZE(adv_ids); i++) {
        int id = adv_ids[i];
        bool vis = a->advanced_open && !(id == UI_HEIGHT && is_screen) && !(id == UI_ZOOM && !has_hw_zoom);
        ui_show_mode(a->controls[id], vis ? SW_SHOW : SW_HIDE);
        ui_show_mode(a->controls[id + 128], vis ? SW_SHOW : SW_HIDE);
        if (vis) {
            ui_move(a, a->controls[id + 128], 0, y, fw, 18); y += 20;
            ui_move(a, a->controls[id], 0, y, fw, id == UI_CODEC ? 160 : 28); y += 34;
        }
    }
    bool show_hint = a->advanced_open && GetWindowTextLengthW(a->controls[UI_VALIDATION_HINT]) > 0;
    ui_show_mode(a->controls[UI_VALIDATION_HINT], show_hint ? SW_SHOW : SW_HIDE);
    if (show_hint) { ui_move(a, a->controls[UI_VALIDATION_HINT], 0, y, fw, 30); y += 32; }
    ui_show_mode(a->controls[UI_APPLY_ADVANCED], a->advanced_open ? SW_SHOW : SW_HIDE);
    if (a->advanced_open) { ui_move(a, a->controls[UI_APPLY_ADVANCED], 0, y, 128, 28); y += 36; }

    int max_scroll = y - vh; if (max_scroll < 0) max_scroll = 0;
    if (a->property_scroll > max_scroll) a->property_scroll = max_scroll;
    a->property_fields_width = fw;
    a->property_content_height = y;
    ui_move(a, a->property_viewport, 1 + pad, 1 + pad, fw, vh);
    ui_move(a, a->property_content, 0, -a->property_scroll, fw, y > vh ? y : vh);

    SCROLLINFO info = {sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS, 0, y > 0 ? y - 1 : 0, (UINT)vh, a->property_scroll, 0};
    SetScrollInfo(a->controls[UI_PROPERTY_SCROLL], SB_CTL, &info, FALSE);
    ui_show_mode(a->controls[UI_PROPERTY_SCROLL], y > vh ? SW_SHOW : SW_HIDE);
    ui_move(a, a->controls[UI_PROPERTY_SCROLL], 1 + inner_w - sb_w - 3, 1 + pad, sb_w, vh);
}

void capture_property_scroll(AppUI *a) {
    SetWindowPos(a->property_content, NULL, 0, -ui_px(a, a->property_scroll), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_DEFERERASE);
    SCROLLINFO info = {sizeof(info), SIF_POS, 0, 0, 0, a->property_scroll, 0};
    SetScrollInfo(a->controls[UI_PROPERTY_SCROLL], SB_CTL, &info, FALSE);
    RedrawWindow(a->inspector_panel, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
}

void capture_page_layout(AppUI *a, int w, int h) {
    /* Deterministic layout formula (docs/WINDOWS_UI_TEMPLATE.md §3):
       compact (<900): gutter=8, inspector=288, preview=488 (at 800x540)
       default (1120): gutter=12, inspector=328, preview=756 (at 1120x720)
       wide (1440):    gutter=12, inspector=360, preview=1044 (at 1440x900) */
    int gutter = a->compact_layout ? 8 : 12;
    int tb_h = 38;
    int cam_w = 72, scr_w = 64, src_total = cam_w + scr_w;
    int src_x = w - src_total;
    int ref_x = src_x - 62 - 30;
    int dev_x = 50;
    int dev_w = ref_x - dev_x - 12; if (dev_w < 140) dev_w = 140;
    ui_move(a, a->controls[UI_DEVICE_BTN], dev_x, 0, dev_w, 30);
    ui_move(a, a->controls[UI_CAPTURE_REFRESH], ref_x, 0, 30, 30);
    ui_move(a, a->controls[UI_SRC_CAMERA], src_x, 0, cam_w, 30);
    ui_move(a, a->controls[UI_SRC_SCREEN], src_x + cam_w, 0, scr_w, 30);

    int ws_y = tb_h;
    int ws_h = h - ws_y; if (ws_h < 120) ws_h = 120;

    if (a->hide_preview) {
        /* UI-G08: Collapse preview into a 36 DIP bar and center inspector (<=680 DIP) */
        ui_show_mode(a->preview_panel, SW_HIDE);
        ui_show_mode(a->preview_collapsed_bar, SW_SHOW);
        ui_move(a, a->preview_collapsed_bar, 0, ws_y, w, 36);
        ui_move(a, a->controls[UI_SHOW_PREVIEW], w - 64, 5, 56, 26);
        a->preview_rect = (RECT){0, ui_px(a, ws_y), ui_px(a, w), ui_px(a, ws_y + 36)};

        int insp_y = ws_y + 36 + gutter;
        int insp_h = h - insp_y; if (insp_h < 100) insp_h = 100;
        int insp_w = w < 680 ? w : 680;
        int insp_x = (w - insp_w) / 2;
        ui_move(a, a->inspector_panel, insp_x, insp_y, insp_w, insp_h);
        a->inspector_rect = (RECT){ui_px(a, insp_x), ui_px(a, insp_y), ui_px(a, insp_x + insp_w), ui_px(a, insp_y + insp_h)};
        capture_property_layout(a, insp_h);
        return;
    }

    ui_show_mode(a->preview_collapsed_bar, SW_HIDE);
    ui_show_mode(a->preview_panel, SW_SHOW);
    int insp_w = 8 * ((3 * w + 40) / 80);
    if (insp_w < 288) insp_w = 288;
    if (insp_w > 360) insp_w = 360;
    int prev_w = w - gutter - insp_w;
    if (prev_w < 260) { prev_w = 260; insp_w = w - gutter - prev_w; }

    ui_move(a, a->preview_panel, 0, ws_y, prev_w, ws_h);
    a->preview_rect = (RECT){0, ui_px(a, ws_y), ui_px(a, prev_w), ui_px(a, ws_y + ws_h)};

    /* 41 DIP Preview HUD header inside preview_panel (UI-G07: 42x26, 74x26, 42x26, 43x26) */
    int hdr_h = 41;
    ui_move(a, a->preview_header, 1, 1, prev_w - 2, hdr_h);
    int hud_y = (hdr_h - 26) / 2;
    int hx = prev_w - 2 - 8;
    ui_move(a, a->controls[UI_HIDE], hx - 43, hud_y, 43, 26); hx -= 47;
    ui_move(a, a->controls[UI_ZOOM_IN], hx - 42, hud_y, 42, 26); hx -= 46;
    ui_move(a, a->controls[UI_ZOOM_MENU], hx - 74, hud_y, 74, 26); hx -= 78;
    ui_move(a, a->controls[UI_ZOOM_OUT], hx - 42, hud_y, 42, 26);
    a->preview_header_rect = (RECT){ui_px(a, 1), ui_px(a, 1), ui_px(a, prev_w - 1), ui_px(a, 1 + hdr_h)};

    /* Full-height letterboxed preview canvas/placeholder (Issue #11.8 fixed!) */
    int body_y = 1 + hdr_h, body_h = ws_h - hdr_h - 2; if (body_h < 40) body_h = 40;
    ui_move(a, a->canvas, 1, body_y, prev_w - 2, body_h);
    ui_move(a, a->placeholder, 1, body_y, prev_w - 2, body_h);
    a->preview_body_rect = (RECT){ui_px(a, 1), ui_px(a, body_y), ui_px(a, prev_w - 1), ui_px(a, body_y + body_h)};

    int insp_x = prev_w + gutter;
    ui_move(a, a->inspector_panel, insp_x, ws_y, insp_w, ws_h);
    a->inspector_rect = (RECT){ui_px(a, insp_x), ui_px(a, ws_y), ui_px(a, insp_x + insp_w), ui_px(a, ws_y + ws_h)};
    capture_property_layout(a, ws_h);
}

void ui_profile_controls(AppUI *a) {
    a->loading = true;
    NativeCaptureProfile *p = &a->profile;
    bool is_screen = (p->kind == CAPTURE_SCREEN);
    a->btn_checked[UI_SRC_CAMERA] = !is_screen;
    a->btn_checked[UI_SRC_SCREEN] = is_screen;
    if (a->controls[UI_SRC_CAMERA]) InvalidateRect(a->controls[UI_SRC_CAMERA], NULL, FALSE);
    if (a->controls[UI_SRC_SCREEN]) InvalidateRect(a->controls[UI_SRC_SCREEN], NULL, FALSE);

    ui_set(a->controls[UI_SELECTOR + 128], is_screen ? L"Display" : L"Camera");
    ui_set(a->controls[UI_WIDTH + 128], is_screen ? L"Long-edge limit (0 = Native)" : L"Camera width");
    ui_set(a->controls[UI_FPS + 128], is_screen ? L"Frame-rate limit" : L"Requested FPS");

    if (!SendMessageW(a->controls[UI_PRESET], CB_GETDROPPEDSTATE, 0, 0)) {
        SendMessageW(a->controls[UI_PRESET], CB_RESETCONTENT, 0, 0);
        const wchar_t *cam_p[] = {L"Auto", L"Detail · 4K / 30", L"Motion · 1080p / 60", L"Custom"};
        const wchar_t *scr_p[] = {L"Auto", L"Native · display / 30", L"Motion · 1920 / 60", L"Custom"};
        for (int i = 0; i < 4; i++) ui_item(a->controls[UI_PRESET], is_screen ? scr_p[i] : cam_p[i]);
        int preset = 3;
        for (int i = 0; i < 3; i++) {
            NativeCaptureProfile cand; native_capture_default(&cand, p->kind, i);
            bool m = is_screen ? (cand.screen.max_size == p->screen.max_size && cand.screen.fps_limit == p->screen.fps_limit)
                               : (cand.camera.width == p->camera.width && cand.camera.height == p->camera.height && cand.camera.fps == p->camera.fps);
            if (m && cand.encoding.bitrate_mbps == p->encoding.bitrate_mbps && !strcmp(cand.encoding.codec, p->encoding.codec)) preset = i;
        }
        ui_select(a->controls[UI_PRESET], preset);
    }

    if (!SendMessageW(a->controls[UI_ORIENTATION], CB_GETDROPPEDSTATE, 0, 0)) {
        SendMessageW(a->controls[UI_ORIENTATION], CB_RESETCONTENT, 0, 0);
        ui_item(a->controls[UI_ORIENTATION], L"Follow phone");
        ui_item(a->controls[UI_ORIENTATION], L"Lock current orientation");
        ui_select(a->controls[UI_ORIENTATION], p->screen.lock_orientation ? 1 : 0);
    }

    ui_select(a->controls[UI_AUDIO], p->audio ? 1 : 0);
    ui_select(a->controls[UI_ROTATION], (p->rotation / 90) & 3);
    ui_select(a->controls[UI_FRAMING], (int)p->framing);
    ui_check(a->controls[UI_MIRROR], p->mirror);
    ui_check(a->controls[UI_AUDIO_MUTE], a->view ? a->view->muted : false);

    set_int(a->controls[UI_WIDTH], is_screen ? p->screen.max_size : p->camera.width);
    set_int(a->controls[UI_HEIGHT], p->camera.height);
    set_int(a->controls[UI_FPS], is_screen ? p->screen.fps_limit : p->camera.fps);
    set_int(a->controls[UI_BITRATE], p->encoding.bitrate_mbps);
    ui_select(a->controls[UI_CODEC], !strcmp(p->encoding.codec, "h265") ? 1 : !strcmp(p->encoding.codec, "av1") ? 2 : 0);
    ui_text(a->controls[UI_ENCODER], p->encoding.encoder);
    wchar_t zbuf[32]; swprintf(zbuf, 32, L"%.2f", p->camera.zoom); ui_set(a->controls[UI_ZOOM], zbuf);
    ui_set(a->controls[UI_VALIDATION_HINT], L"");
    int clear_inv[] = {UI_WIDTH, UI_HEIGHT, UI_FPS, UI_BITRATE, UI_ZOOM};
    for (unsigned i = 0; i < ARRAYSIZE(clear_inv); i++) ui_set_invalid(a, clear_inv[i], false);
    a->loading = false;
    capture_page_sync_zoom(a);
}

void capture_page_update(AppUI *a) {
    /* Session lock honesty (Issue #11.5): lock Device & Source throughout active capture states */
    bool locked = ui_capture_locked(a);
    bool has_dev = a->selected.serial[0] != 0;
    bool idle_edit = !locked && !a->view->op_probe;
    bool live_edit = a->view->active && a->view->phase == N_RUNNING;

    /* Device chooser button label (inline left-aligned, zero 500px gap!) */
    if (has_dev) {
        char label[512];
        snprintf(label, sizeof(label), "%s · %s · %s", a->selected.model[0] ? a->selected.model : "Android device",
                 a->selected.transport == TRANSPORT_WIRELESS ? "Wi-Fi" : transport_name(a->selected.transport),
                 device_state_name(a->selected.state));
        ui_text(a->controls[UI_DEVICE_BTN], label);
    } else {
        ui_set(a->controls[UI_DEVICE_BTN], L"No device selected");
    }
    ui_enable(a->controls[UI_DEVICE_BTN], !locked);
    ui_enable(a->controls[UI_CAPTURE_REFRESH], !a->view->op_discover);
    ui_enable(a->controls[UI_SRC_CAMERA], !locked);
    ui_enable(a->controls[UI_SRC_SCREEN], !locked);

    bool ctrl_en = has_dev && (idle_edit || live_edit);
    int src_ctrls[] = {UI_SELECTOR, UI_PRESET, UI_ORIENTATION, UI_AUDIO, UI_WIDTH, UI_HEIGHT, UI_FPS, UI_BITRATE, UI_CODEC, UI_ENCODER, UI_ZOOM, UI_APPLY_ADVANCED};
    for (unsigned i = 0; i < ARRAYSIZE(src_ctrls); i++) ui_enable(a->controls[src_ctrls[i]], ctrl_en);
    int live_ctrls[] = {UI_ROTATION, UI_FRAMING, UI_MIRROR, UI_RESET_VIEW};
    for (unsigned i = 0; i < ARRAYSIZE(live_ctrls); i++) ui_enable(a->controls[live_ctrls[i]], has_dev || live_edit);
    ui_enable(a->controls[UI_AUDIO_MUTE], ui_mute_available(a));

    /* Populate Camera/Display selector — NEVER CB_RESETCONTENT while dropdown is open (Issue #3)! */
    bool source_ok = a->profile.kind == CAPTURE_CAMERA ? a->view->capabilities_camera_ok : a->view->capabilities_screen_ok;
    bool match = has_dev && !strcmp(a->view->capabilities_serial, a->selected.serial) &&
                 !strcmp(a->view->capabilities_transport, a->selected.transport_id) && source_ok;
    char key[1024];
    snprintf(key, sizeof(key), "%.255s/%.31s/%d/%d/%d/%d", match ? a->view->capabilities_serial : "",
             a->view->capabilities_transport, a->profile.kind, a->view->capabilities.camera_count, a->view->displays.count, source_ok ? 1 : 0);
    if (strcmp(key, a->caps_key) && !SendMessageW(a->controls[UI_SELECTOR], CB_GETDROPPEDSTATE, 0, 0)) {
        awm_copy(a->caps_key, sizeof(a->caps_key), key);
        a->loading = true;
        SendMessageW(a->controls[UI_SELECTOR], CB_RESETCONTENT, 0, 0);
        int sel = 0;
        if (match && a->profile.kind == CAPTURE_SCREEN) {
            for (int i = 0; i < a->view->displays.count; i++) {
                PhoneDisplay *d = &a->view->displays.items[i]; wchar_t lbl[256];
                if (d->size_known) swprintf(lbl, 256, L"Built-in display · ID %d · %d × %d", d->id, d->width, d->height);
                else swprintf(lbl, 256, L"Display %d · size unknown", d->id);
                ui_item(a->controls[UI_SELECTOR], lbl);
                if (d->id == a->profile.screen.display_id) sel = i;
                if (a->profile.screen.display_id < 0 && i == 0) { a->profile.screen.display_id = d->id; sel = 0; }
            }
            if (!a->view->displays.count) ui_item(a->controls[UI_SELECTOR], L"Automatic");
        } else if (match) {
            /* Issue #11.6: auto-select first camera on first connect just like Screen mode */
            for (int i = 0; i < a->view->capabilities.camera_count; i++) {
                Camera *c = &a->view->capabilities.cameras[i]; char txt[256]; wchar_t lbl[256];
                native_camera_label(&a->selected, &a->view->capabilities, c, txt, sizeof(txt));
                utf8_to_wide(txt, lbl, 256);
                ui_item(a->controls[UI_SELECTOR], lbl);
                if (!strcmp(c->id, a->profile.camera.id)) sel = i;
                if (!a->profile.camera.id[0] && i == 0) { awm_copy(a->profile.camera.id, 80, c->id); sel = 0; }
            }
            if (!a->view->capabilities.camera_count) ui_item(a->controls[UI_SELECTOR], L"Automatic");
        } else {
            ui_item(a->controls[UI_SELECTOR], L"Automatic");
        }
        ui_select(a->controls[UI_SELECTOR], sel);
        a->loading = false;
        if (match && !a->view->active && !a->fixture_mode) ui_save_profile(a);
    }
    if (a->controls[UI_AUDIO_METER]) InvalidateRect(a->controls[UI_AUDIO_METER], NULL, FALSE);
}

static bool combo_accepted(AppUI *a, int id, int code) {
    return code == CBN_SELENDOK || (code == CBN_SELCHANGE && !SendMessageW(a->controls[id], CB_GETDROPPEDSTATE, 0, 0));
}

static void apply_capture_change(AppUI *a, bool live_only) {
    if (a->view->active && a->view->phase == N_RUNNING) {
        a->active_framing = a->profile.framing;
        if (live_only) { ui_preview_state(a); ui_send(a, N_LIVE_TRANSFORM); }
        else ui_send(a, N_RESTART);
    } else {
        ui_save_profile(a);
    }
}

static void show_zoom_menu(AppUI *a) {
    HMENU menu = CreatePopupMenu(); if (!menu) return;
    for (unsigned i = 0; i < ARRAYSIZE(zoom_presets); i++) {
        wchar_t lbl[32]; swprintf(lbl, 32, L"%d%%", (int)(zoom_presets[i] * 100.0f + 0.5f));
        UINT flags = MF_STRING | (fabsf(a->active_zoom - zoom_presets[i]) < 0.02f ? MF_CHECKED : 0);
        AppendMenuW(menu, flags, 100 + i, lbl);
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, 199, L"Reset view");
    RECT r; GetWindowRect(a->controls[UI_ZOOM_MENU], &r);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, r.left, r.bottom + 2, 0, a->window, NULL);
    DestroyMenu(menu);
    if (cmd >= 100 && cmd < 100 + (int)ARRAYSIZE(zoom_presets)) {
        float z = zoom_presets[cmd - 100];
        ui_set_zoom(a, z, z <= 1.001f ? 0.5f : a->active_pan_x, z <= 1.001f ? 0.5f : a->active_pan_y);
    } else if (cmd == 199) {
        ui_set_zoom(a, 1.0f, 0.5f, 0.5f);
    }
}

static bool validate_and_apply_advanced(AppUI *a) {
    bool is_screen = (a->profile.kind == CAPTURE_SCREEN);
    NativeCaptureProfile cand = a->profile;
    bool ok = true;
    int wv = 0, hv = 0, fv = 0, bv = 0; float zv = 1.0f;
    if (is_screen) {
        if (!parse_strict_int(a->controls[UI_WIDTH], 0, 3840, &wv)) { ui_set_invalid(a, UI_WIDTH, true); ok = false; }
        else { ui_set_invalid(a, UI_WIDTH, false); cand.screen.max_size = wv; }
    } else {
        if (!parse_strict_int(a->controls[UI_WIDTH], 160, 3840, &wv) || (wv & 1)) { ui_set_invalid(a, UI_WIDTH, true); ok = false; }
        else { ui_set_invalid(a, UI_WIDTH, false); cand.camera.width = wv; }
        if (!parse_strict_int(a->controls[UI_HEIGHT], 120, 2160, &hv) || (hv & 1)) { ui_set_invalid(a, UI_HEIGHT, true); ok = false; }
        else { ui_set_invalid(a, UI_HEIGHT, false); cand.camera.height = hv; }
    }
    if (!parse_strict_int(a->controls[UI_FPS], 1, 120, &fv)) { ui_set_invalid(a, UI_FPS, true); ok = false; }
    else { ui_set_invalid(a, UI_FPS, false); if (is_screen) cand.screen.fps_limit = fv; else cand.camera.fps = fv; }
    if (!parse_strict_int(a->controls[UI_BITRATE], 1, 120, &bv)) { ui_set_invalid(a, UI_BITRATE, true); ok = false; }
    else { ui_set_invalid(a, UI_BITRATE, false); cand.encoding.bitrate_mbps = bv; }
    if (IsWindowVisible(a->controls[UI_ZOOM])) {
        if (!parse_strict_float(a->controls[UI_ZOOM], 0.5f, 20.0f, &zv)) { ui_set_invalid(a, UI_ZOOM, true); ok = false; }
        else { ui_set_invalid(a, UI_ZOOM, false); cand.camera.zoom = zv; }
    }
    int cidx = (int)SendMessageW(a->controls[UI_CODEC], CB_GETCURSEL, 0, 0);
    awm_copy(cand.encoding.codec, 32, cidx == 1 ? "h265" : cidx == 2 ? "av1" : "h264");
    wchar_t enc[256] = L""; GetWindowTextW(a->controls[UI_ENCODER], enc, 256);
    wide_to_utf8(enc, cand.encoding.encoder, 256);

    if (!ok) {
        ui_set(a->controls[UI_VALIDATION_HINT], L"Enter valid numeric values in highlighted fields.");
        ui_layout(a);
        return false;
    }
    ui_set(a->controls[UI_VALIDATION_HINT], L"");
    if (memcmp(&cand, &a->profile, sizeof(cand))) {
        a->profile = cand;
        apply_capture_change(a, false);
    }
    ui_layout(a);
    return true;
}

bool capture_page_command(AppUI *a, int id, int code) {
    if (id == UI_DEVICE_BTN) { device_chooser_open(a); return true; }
    if (id == UI_CAPTURE_REFRESH) { ui_send(a, N_REFRESH); return true; }
    if (id == UI_HIDE || id == UI_SHOW_PREVIEW) { capture_toggle_preview(a); return true; }
    if (id == UI_ZOOM_OUT) {
        float next = a->active_zoom / 1.25f; if (next < 1.03f) next = 1.0f;
        ui_set_zoom(a, next, next <= 1.001f ? 0.5f : a->active_pan_x, next <= 1.001f ? 0.5f : a->active_pan_y);
        return true;
    }
    if (id == UI_ZOOM_IN) {
        float next = a->active_zoom * 1.25f; if (next > 8.0f) next = 8.0f;
        ui_set_zoom(a, next, a->active_pan_x, a->active_pan_y);
        return true;
    }
    if (id == UI_ZOOM_MENU) { show_zoom_menu(a); return true; }
    if (id == UI_RESET_VIEW) {
        a->profile.rotation = 0; a->profile.mirror = false; a->profile.framing = FRAME_FIT;
        ui_profile_controls(a);
        ui_set_zoom(a, 1.0f, 0.5f, 0.5f);
        apply_capture_change(a, true);
        return true;
    }
    if (id == UI_SRC_CAMERA || id == UI_SRC_SCREEN) {
        CaptureKind kind = (id == UI_SRC_SCREEN) ? CAPTURE_SCREEN : CAPTURE_CAMERA;
        if (kind != a->profile.kind && !a->view->active) {
            native_capture_get(&a->view->settings, a->selected.serial, kind, &a->profile);
            if (kind == CAPTURE_SCREEN && a->profile.screen.display_id < 0 && a->view->displays.count > 0) a->profile.screen.display_id = a->view->displays.items[0].id;
            if (kind == CAPTURE_CAMERA && !a->profile.camera.id[0] && a->view->capabilities.camera_count > 0) awm_copy(a->profile.camera.id, 80, a->view->capabilities.cameras[0].id);
            a->caps_key[0] = 0; a->property_scroll = 0;
            ui_profile_controls(a);
            capture_page_update(a);
            ui_layout(a);
        }
        return true;
    }
    /* Issue #3 & #11.10: On CBN_CLOSEUP flush deferred rebuild; on CBN_SELENDCANCEL restore ONLY that combo. */
    if (code == CBN_CLOSEUP && id == UI_SELECTOR) { capture_page_update(a); return true; }
    if (code == CBN_SELENDCANCEL && (id == UI_SELECTOR || id == UI_PRESET || id == UI_ORIENTATION || id == UI_AUDIO || id == UI_ROTATION || id == UI_FRAMING || id == UI_CODEC)) {
        a->loading = true;
        if (id == UI_AUDIO) ui_select(a->controls[id], a->profile.audio ? 1 : 0);
        else if (id == UI_ROTATION) ui_select(a->controls[id], (a->profile.rotation / 90) & 3);
        else if (id == UI_FRAMING) ui_select(a->controls[id], (int)a->profile.framing);
        else if (id == UI_ORIENTATION) ui_select(a->controls[id], a->profile.screen.lock_orientation ? 1 : 0);
        else if (id == UI_CODEC) ui_select(a->controls[id], !strcmp(a->profile.encoding.codec, "h265") ? 1 : !strcmp(a->profile.encoding.codec, "av1") ? 2 : 0);
        a->loading = false;
        return true;
    }
    if (id == UI_SELECTOR && combo_accepted(a, id, code)) {
        int i = (int)SendMessageW(a->controls[id], CB_GETCURSEL, 0, 0);
        if (i >= 0) {
            if (a->profile.kind == CAPTURE_SCREEN && i < a->view->displays.count) {
                if (a->profile.screen.display_id != a->view->displays.items[i].id) { a->profile.screen.display_id = a->view->displays.items[i].id; apply_capture_change(a, false); }
            } else if (a->profile.kind == CAPTURE_CAMERA && i < a->view->capabilities.camera_count) {
                Camera *c = &a->view->capabilities.cameras[i];
                if (strcmp(a->profile.camera.id, c->id)) {
                    awm_copy(a->profile.camera.id, 80, c->id);
                    if (c->physical) a->profile.camera.zoom = 1.0f;
                    ui_profile_controls(a); ui_layout(a);
                    apply_capture_change(a, false);
                }
            }
        }
        return true;
    }
    if (id == UI_PRESET && combo_accepted(a, id, code)) {
        int i = (int)SendMessageW(a->controls[id], CB_GETCURSEL, 0, 0);
        if (i >= 0 && i < 3) {
            NativeCaptureProfile old = a->profile, req;
            native_capture_default(&req, old.kind, i);
            if (old.kind == CAPTURE_CAMERA) { a->profile.camera.width = req.camera.width; a->profile.camera.height = req.camera.height; a->profile.camera.fps = req.camera.fps; }
            else { a->profile.screen.max_size = req.screen.max_size; a->profile.screen.fps_limit = req.screen.fps_limit; }
            a->profile.encoding = req.encoding;
            ui_profile_controls(a);
            if (memcmp(&old, &a->profile, sizeof(old))) apply_capture_change(a, false);
        }
        return true;
    }
    if (id == UI_ORIENTATION && combo_accepted(a, id, code)) {
        bool lock = SendMessageW(a->controls[id], CB_GETCURSEL, 0, 0) == 1;
        if (lock != a->profile.screen.lock_orientation) { a->profile.screen.lock_orientation = lock; apply_capture_change(a, false); }
        return true;
    }
    if (id == UI_AUDIO && combo_accepted(a, id, code)) {
        bool want = SendMessageW(a->controls[id], CB_GETCURSEL, 0, 0) == 1;
        if (want != a->profile.audio) { a->profile.audio = want; ui_layout(a); apply_capture_change(a, false); }
        return true;
    }
    if (id == UI_AUDIO_MUTE) { ui_set_mute(a, SendMessageW(a->controls[id], BM_GETCHECK, 0, 0) == BST_CHECKED); return true; }
    if (id == UI_ROTATION && combo_accepted(a, id, code)) {
        int rot = (int)SendMessageW(a->controls[id], CB_GETCURSEL, 0, 0) * 90;
        if (rot != a->profile.rotation) {
            a->profile.rotation = rot;
            /* Issue #11.2: re-clamp pan immediately on 90/270 degree rotation flips */
            ui_set_zoom(a, a->active_zoom, a->active_pan_x, a->active_pan_y);
            apply_capture_change(a, true);
        }
        return true;
    }
    if (id == UI_FRAMING && combo_accepted(a, id, code)) {
        CaptureFraming fr = (CaptureFraming)SendMessageW(a->controls[id], CB_GETCURSEL, 0, 0);
        if (fr != a->profile.framing) {
            a->profile.framing = fr;
            ui_set_zoom(a, a->active_zoom, a->active_pan_x, a->active_pan_y);
            apply_capture_change(a, true);
        }
        return true;
    }
    if (id == UI_MIRROR) {
        bool mir = SendMessageW(a->controls[id], BM_GETCHECK, 0, 0) == BST_CHECKED;
        if (mir != a->profile.mirror) { a->profile.mirror = mir; apply_capture_change(a, true); }
        return true;
    }
    if (id == UI_ADVANCED) { a->advanced_open = !a->advanced_open; ui_layout(a); return true; }
    if (id == UI_APPLY_ADVANCED) { validate_and_apply_advanced(a); return true; }
    return false;
}
