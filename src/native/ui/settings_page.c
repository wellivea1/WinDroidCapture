#include "app_ui.h"
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Unified scrolled Settings page matching 11_settings_1120x720.png & 12_settings_compact_800x540.png:
   860 DIP max-width card stack centered relative to FULL usable page width w (x=130..989 at 1120x720),
   13 DIP effective card padding, 180 DIP label column, 230 DIP Video dropdown width, exact 40/78/142/180
   offsets, 30 DIP output buttons, plus full-width 57 DIP sticky footer with real Save confirmation. */

typedef struct SettingsGeo {
    int card_x, card_w;
    int y[4], h[4];
    int total_h;
} SettingsGeo;

static SettingsGeo g_sgeo;

static void browse_exe(AppUI *a, int id) {
    wchar_t file[AWM_PATH] = L"";
    OPENFILENAMEW f = {0};
    f.lStructSize = sizeof(f); f.hwndOwner = a->window;
    f.lpstrFilter = L"Executables\0*.exe\0\0"; f.lpstrFile = file; f.nMaxFile = AWM_PATH;
    f.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&f)) ui_set(a->controls[id], file);
}

static void compute_settings_geo(int page_w, int viewport_w) {
    int card_w = viewport_w > 860 ? 860 : viewport_w;
    /* Center stack relative to FULL page_w (matching x=130..989 at 1120x720), clamped inside viewport_w */
    int card_x = (page_w - card_w) / 2;
    if (card_x + card_w > viewport_w) card_x = viewport_w - card_w;
    if (card_x < 0) card_x = 0;
    g_sgeo.card_x = card_x;
    g_sgeo.card_w = card_w;

    int y = 0;
    g_sgeo.y[0] = y; g_sgeo.h[0] = 192; y += g_sgeo.h[0] + 12; /* Outputs */
    g_sgeo.y[1] = y; g_sgeo.h[1] = 228; y += g_sgeo.h[1] + 12; /* Video */
    g_sgeo.y[2] = y; g_sgeo.h[2] = 210; y += g_sgeo.h[2] + 12; /* Appearance & Session */
    g_sgeo.y[3] = y; g_sgeo.h[3] = 248; y += g_sgeo.h[3] + 12; /* Dependencies */
    g_sgeo.total_h = y;
}

void settings_page_create(AppUI *a) {
    HWND p = a->pages[2];
    a->settings_viewport = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, p, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->settings_viewport, GWLP_USERDATA, (LONG_PTR)a);
    a->settings_content = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, a->settings_viewport, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->settings_content, GWLP_USERDATA, (LONG_PTR)a);
    a->settings_footer = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 1, 1, a->window, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->settings_footer, GWLP_USERDATA, (LONG_PTR)a);
    ui_control(a, p, L"SCROLLBAR", L"", SBS_VERT, UI_SET_SCROLL);
    ui_show_mode(a->controls[UI_SET_SCROLL], SW_HIDE);

    HWND c = a->settings_content;
    ui_button(a, c, L"Install camera", UI_INSTALL_CAMERA, BTN_STANDARD);
    ui_button(a, c, L"Register", UI_REGISTER_CAMERA, BTN_STANDARD);
    ui_button(a, c, L"Mic setup", UI_INSTALL_MIC, BTN_STANDARD);
    ui_button(a, c, L"Driver signing", UI_DRIVER_LINK, BTN_STANDARD);

    ui_combo(a, c, UI_OUTPUT_FORMAT);
    const wchar_t *formats[] = {L"1920 × 1080 / 30 fps", L"1280 × 720 / 30 fps", L"3840 × 2160 / 30 fps", L"1920 × 1080 / 60 fps"};
    for (int i = 0; i < 4; i++) ui_item(a->controls[UI_OUTPUT_FORMAT], formats[i]);

    ui_combo(a, c, UI_VIDEO_PACING);
    ui_item(a->controls[UI_VIDEO_PACING], L"Smooth");
    ui_item(a->controls[UI_VIDEO_PACING], L"Minimum latency");

    ui_combo(a, c, UI_PREVIEW_SCALE);
    ui_combo(a, c, UI_PIPELINE_SCALE);
    const wchar_t *scalers[] = {L"EWA Lanczos Sharp", L"Lanczos 3", L"Bilinear", L"Nearest — pixel crisp"};
    for (int i = 0; i < 4; i++) {
        ui_item(a->controls[UI_PREVIEW_SCALE], scalers[i]);
        ui_item(a->controls[UI_PIPELINE_SCALE], scalers[i]);
    }

    ui_combo(a, c, UI_THEME);
    ui_item(a->controls[UI_THEME], L"System");
    ui_item(a->controls[UI_THEME], L"Light");
    ui_item(a->controls[UI_THEME], L"Dark");
    ui_control(a, c, L"BUTTON", L"Auto-select single authorized or uniquely saved device", BS_AUTOCHECKBOX | WS_TABSTOP, UI_AUTO_SELECT);
    ui_control(a, c, L"BUTTON", L"Select newly connected wireless device", BS_AUTOCHECKBOX | WS_TABSTOP, UI_SELECT_WIRELESS);
    ui_control(a, c, L"BUTTON", L"Reconnect the same selected transport (up to 3 retries)", BS_AUTOCHECKBOX | WS_TABSTOP, UI_RECONNECT);

    ui_edit(a, c, UI_ADB, 0);
    ui_button(a, c, L"Browse…", UI_BROWSE_ADB, BTN_STANDARD);
    ui_edit(a, c, UI_SCRCPY, 0);
    ui_button(a, c, L"Browse…", UI_BROWSE_SCRCPY, BTN_STANDARD);
    ui_button(a, c, L"Validate and Apply", UI_APPLY_PATHS, BTN_STANDARD);
    ui_button(a, c, L"Official ADB setup", UI_ADB_LINK, BTN_STANDARD);
    ui_button(a, c, L"Official scrcpy releases", UI_SCRCPY_LINK, BTN_STANDARD);
    ui_control(a, c, L"STATIC", L"Exact versions appear after validation.", SS_LEFT, UI_VERSIONS);

    ui_control(a, a->settings_footer, L"STATIC", L"All changes saved", SS_LEFT | SS_NOPREFIX, UI_SET_SAVE_STATUS);
    ui_button(a, a->settings_footer, L"Save settings", UI_SET_SAVE, BTN_PRIMARY);
    a->btn_checked[UI_SET_SAVE] = true;
}

void settings_page_scroll(AppUI *a) {
    if (!a->settings_viewport || !a->settings_content) return;
    RECT vr; GetClientRect(a->settings_viewport, &vr);
    int vh = ui_dip(a, vr.bottom);
    int max_s = a->settings_content_height - vh;
    if (max_s < 0) max_s = 0;
    if (a->settings_scroll < 0) a->settings_scroll = 0;
    if (a->settings_scroll > max_s) a->settings_scroll = max_s;
    SCROLLINFO si = {sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS, 0, a->settings_content_height > 0 ? a->settings_content_height - 1 : 0, (UINT)(vh > 0 ? vh : 1), a->settings_scroll, 0};
    SetScrollInfo(a->controls[UI_SET_SCROLL], SB_CTL, &si, TRUE);
    ui_move(a, a->settings_content, 0, -a->settings_scroll, ui_dip(a, vr.right), a->settings_content_height > vh ? a->settings_content_height : vh);
    InvalidateRect(a->settings_content, NULL, FALSE);
}

void settings_page_layout(AppUI *a, int w, int h) {
    if (!a->settings_viewport) return;
    int body_h = h;
    if (body_h < 80) body_h = 80;

    compute_settings_geo(w, w);
    bool need_scroll = g_sgeo.total_h > body_h;
    int sb_w = need_scroll ? 10 : 0;
    int cw = w - (need_scroll ? 12 : 0);
    if (need_scroll) compute_settings_geo(w, cw);

    a->settings_content_height = g_sgeo.total_h;
    ui_move(a, a->settings_viewport, 0, 0, cw, body_h);
    ui_show_mode(a->controls[UI_SET_SCROLL], need_scroll ? SW_SHOW : SW_HIDE);
    if (need_scroll) ui_move(a, a->controls[UI_SET_SCROLL], w - sb_w, 0, sb_w, body_h);

    for (int i = 0; i < 4; i++) {
        a->set_cards[i] = (RECT){ui_px(a, g_sgeo.card_x), ui_px(a, g_sgeo.y[i]), ui_px(a, g_sgeo.card_x + g_sgeo.card_w), ui_px(a, g_sgeo.y[i] + g_sgeo.h[i])};
    }

    int pad = 13; /* 1px border + 12px padding */
    int cx = g_sgeo.card_x + pad;
    int cr = g_sgeo.card_x + g_sgeo.card_w - pad;
    int iw = cr - cx;

    /* Card 1: Outputs (30 DIP action button heights, crisp 47 DIP row rhythm) */
    int y0 = g_sgeo.y[0];
    ui_move(a, a->controls[UI_REGISTER_CAMERA], cr - 84, y0 + 40, 84, 30);
    ui_move(a, a->controls[UI_INSTALL_CAMERA], cr - 84 - 8 - 110, y0 + 40, 110, 30);
    ui_move(a, a->controls[UI_DRIVER_LINK], cr - 106, y0 + 88, 106, 30);
    ui_move(a, a->controls[UI_INSTALL_MIC], cr - 106 - 8 - 88, y0 + 88, 88, 30);

    /* Card 2: Video (180 DIP label column, exact 230 DIP dropdown width, 40/78/142/180 offsets) */
    int y1 = g_sgeo.y[1];
    int ctrl_x = cx + 180;
    int ctrl_w = iw - 180 - 80;
    if (ctrl_w > 230) ctrl_w = 230;
    if (ctrl_w < 140) ctrl_w = 140;
    ui_move(a, a->controls[UI_OUTPUT_FORMAT], ctrl_x, y1 + 40, ctrl_w, 30);
    ui_move(a, a->controls[UI_VIDEO_PACING], ctrl_x, y1 + 78, ctrl_w, 30);
    ui_move(a, a->controls[UI_PREVIEW_SCALE], ctrl_x, y1 + 142, ctrl_w, 30);
    ui_move(a, a->controls[UI_PIPELINE_SCALE], ctrl_x, y1 + 180, ctrl_w, 30);

    /* Card 3: Appearance & Session */
    int y2 = g_sgeo.y[2];
    ui_move(a, a->controls[UI_THEME], ctrl_x, y2 + 40, ctrl_w, 30);
    ui_move(a, a->controls[UI_AUTO_SELECT], cx, y2 + 80, iw, 24);
    ui_move(a, a->controls[UI_SELECT_WIRELESS], cx, y2 + 108, iw, 24);
    ui_move(a, a->controls[UI_RECONNECT], cx, y2 + 136, iw, 24);

    /* Card 4: Dependencies */
    int y3 = g_sgeo.y[3];
    int browse_w = 88;
    int edit_w = iw - 150 - browse_w - 8;
    if (edit_w < 120) edit_w = 120;
    ui_move(a, a->controls[UI_ADB], cx + 150, y3 + 40, edit_w, 30);
    ui_move(a, a->controls[UI_BROWSE_ADB], cr - browse_w, y3 + 40, browse_w, 30);
    ui_move(a, a->controls[UI_SCRCPY], cx + 150, y3 + 78, edit_w, 30);
    ui_move(a, a->controls[UI_BROWSE_SCRCPY], cr - browse_w, y3 + 78, browse_w, 30);
    ui_move(a, a->controls[UI_APPLY_PATHS], cx, y3 + 118, 144, 30);
    ui_move(a, a->controls[UI_ADB_LINK], cx + 152, y3 + 118, 138, 30);
    ui_move(a, a->controls[UI_SCRCPY_LINK], cx + 298, y3 + 118, 158, 30);
    ui_move(a, a->controls[UI_VERSIONS], cx, y3 + 158, iw, 78);

    settings_page_scroll(a);
}

void settings_page_paint(AppUI *a, HDC dc) {
    RECT cr; GetClientRect(a->settings_content, &cr);
    ui_fill_rect(dc, &cr, a->pal.bg);

    int pad = ui_px(a, 13);
    int lbl_w = ui_px(a, 174);

    for (int i = 0; i < 4; i++) {
        ui_fill_rect(dc, &a->set_cards[i], a->pal.surface);
        ui_draw_border(a, dc, a->set_cards[i], a->pal.border);
    }

    /* Card 1: Outputs */
    RECT c0 = a->set_cards[0];
    int x0 = c0.left + pad, r0 = c0.right - pad;
    ui_draw_text(dc, a->heading, (RECT){x0, c0.top + ui_px(a, 12), r0, c0.top + ui_px(a, 32)}, L"Outputs", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    int cam_btn_l = r0 - ui_px(a, 208);
    ui_draw_text(dc, a->heading, (RECT){x0, c0.top + ui_px(a, 36), cam_btn_l - ui_px(a, 146), c0.top + ui_px(a, 56)}, L"WinDroid Camera", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->font_small, (RECT){x0, c0.top + ui_px(a, 56), cam_btn_l - ui_px(a, 146), c0.top + ui_px(a, 74)}, L"Media Foundation · Virtual Camera", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    const wchar_t *cam_st = (a->view && a->view->camera_registered) ? L"Available · Enumerated" : L"Not registered";
    ui_draw_text(dc, a->font, (RECT){cam_btn_l - ui_px(a, 160), c0.top + ui_px(a, 40), cam_btn_l - ui_px(a, 8), c0.top + ui_px(a, 70)}, cam_st, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);

    int mic_btn_l = r0 - ui_px(a, 208);
    ui_draw_text(dc, a->heading, (RECT){x0, c0.top + ui_px(a, 84), mic_btn_l - ui_px(a, 146), c0.top + ui_px(a, 104)}, L"WinDroid Microphone", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->font_small, (RECT){x0, c0.top + ui_px(a, 104), mic_btn_l - ui_px(a, 146), c0.top + ui_px(a, 122)}, L"WaveRT · Virtual Microphone", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    const wchar_t *mic_st = (a->view && a->view->microphone_installed) ? L"Available" : L"Unsigned driver";
    ui_draw_text(dc, a->font, (RECT){mic_btn_l - ui_px(a, 160), c0.top + ui_px(a, 88), mic_btn_l - ui_px(a, 8), c0.top + ui_px(a, 118)}, mic_st, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);

    ui_draw_rule(dc, x0, c0.top + ui_px(a, 134), r0, a->pal.border, false);
    ui_draw_text(dc, a->font, (RECT){x0, c0.top + ui_px(a, 146), r0, c0.bottom - ui_px(a, 10)},
                 L"A listed Windows input still needs a receiving-app test. Use Test input on the Capture page to verify local reception.",
                 a->pal.muted, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

    /* Card 2: Video */
    RECT c1 = a->set_cards[1];
    int x1 = c1.left + pad, r1 = c1.right - pad;
    ui_draw_text(dc, a->heading, (RECT){x1, c1.top + ui_px(a, 12), r1, c1.top + ui_px(a, 32)}, L"Video", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    struct { int dy; const wchar_t *label, *tag; } vrows[] = {
        {40,  L"Preferred output format", L"Next start"},
        {78,  L"Presentation pacing",     L"Next start"},
        {142, L"Preview scaler",          L"Live"},
        {180, L"Output scaler",           L"Live"}
    };
    for (int i = 0; i < 4; i++) {
        int ry = c1.top + ui_px(a, vrows[i].dy);
        ui_draw_text(dc, a->font, (RECT){x1, ry, x1 + lbl_w, ry + ui_px(a, 30)}, vrows[i].label, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        ui_draw_text(dc, a->font_small, (RECT){r1 - ui_px(a, 76), ry, r1, ry + ui_px(a, 30)}, vrows[i].tag, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
    }
    ui_draw_text(dc, a->font, (RECT){x1, c1.top + ui_px(a, 114), r1, c1.top + ui_px(a, 136)},
                 L"Smooth buffers one frame before presentation. Minimum latency presents frames on arrival.",
                 a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

    /* Card 3: Appearance & Session */
    RECT c2 = a->set_cards[2];
    int x2 = c2.left + pad, r2 = c2.right - pad;
    ui_draw_text(dc, a->heading, (RECT){x2, c2.top + ui_px(a, 12), r2, c2.top + ui_px(a, 32)}, L"Appearance & Session", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->font, (RECT){x2, c2.top + ui_px(a, 40), x2 + lbl_w, c2.top + ui_px(a, 70)}, L"Appearance", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->font_small, (RECT){r2 - ui_px(a, 76), c2.top + ui_px(a, 40), r2, c2.top + ui_px(a, 70)}, L"Live", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
    ui_draw_text(dc, a->font_small, (RECT){x2, c2.top + ui_px(a, 168), r2, c2.bottom - ui_px(a, 8)},
                 L"Audio defaults to Off while the microphone driver is unsigned. Capture never starts automatically.",
                 a->pal.muted, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

    /* Card 4: Dependencies */
    RECT c3 = a->set_cards[3];
    int x3 = c3.left + pad, r3 = c3.right - pad;
    ui_draw_text(dc, a->heading, (RECT){x3, c3.top + ui_px(a, 12), r3, c3.top + ui_px(a, 32)}, L"Dependencies", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->font, (RECT){x3, c3.top + ui_px(a, 40), x3 + ui_px(a, 144), c3.top + ui_px(a, 70)}, L"ADB executable", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->font, (RECT){x3, c3.top + ui_px(a, 78), x3 + ui_px(a, 144), c3.top + ui_px(a, 108)}, L"Stock scrcpy client", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
}

static const NativeSettings *authoritative_persisted(const AppUI *a) {
    return a->view->persisted_settings.magic ? &a->view->persisted_settings : &a->view->settings;
}

static bool staged_matches_persisted(const AppUI *a) {
    const NativeSettings *s = authoritative_persisted(a);
    return a->pending_preview == s->preview_scaler &&
           a->pending_pipeline == s->pipeline_scaler &&
           a->pending_width == s->output_width &&
           a->pending_fps == s->output_fps &&
           a->pending_theme == s->ui_theme &&
           a->pending_pacing == s->video_buffer &&
           a->pending_sflags == (s->session_flags & ~AWM_SFLAG_TIMING_TRACE);
}

static void sync_dirty_footer(AppUI *a) {
    const wchar_t *msg = a->settings_saving ? L"Saving…"
                       : a->settings_save_failed ? L"Save failed — changes unsaved"
                       : a->settings_dirty ? L"Unsaved changes"
                       : (!a->view->settings_writable ? L"Settings read-only" : L"All changes saved");
    ui_set(a->controls[UI_SET_SAVE_STATUS], msg);
    a->btn_checked[UI_SET_SAVE] = true;
    ui_enable(a->controls[UI_SET_SAVE], (!a->settings_saving && a->settings_dirty) || a->fixture_mode);
    if (a->settings_footer) InvalidateRect(a->settings_footer, NULL, FALSE);
}

void settings_page_update(AppUI *a) {
    const NativeSettings *ps = authoritative_persisted(a);
    if (!a->settings_loaded && (a->view->outputs_checked || a->view->adb_version[0] || ps->adb[0] || ps->scrcpy[0])) {
        a->loading = true;
        ui_set(a->controls[UI_ADB], ps->adb);
        ui_set(a->controls[UI_SCRCPY], ps->scrcpy);
        a->settings_loaded = true;
        a->loading = false;
    }
    if (a->settings_saving && a->view->settings_save_rev >= a->settings_save_req) {
        /* Resolve in-flight save deterministically by revision regardless of subsequent user edits */
        a->settings_saving = false;
        a->settings_save_failed = !a->view->settings_save_ok;
        a->settings_dirty = !staged_matches_persisted(a);
        a->settings_pending = a->settings_dirty;
    }
    if (!a->settings_dirty && !a->settings_pending && !a->settings_saving) {
        a->loading = true;
        ui_select(a->controls[UI_THEME], (int)ps->ui_theme);
        ui_select(a->controls[UI_VIDEO_PACING], ps->video_buffer ? 0 : 1);
        ui_select(a->controls[UI_PREVIEW_SCALE], (int)ps->preview_scaler);
        ui_select(a->controls[UI_PIPELINE_SCALE], (int)ps->pipeline_scaler);
        int fmt = ps->output_width == 1280 ? 1 : ps->output_width == 3840 ? 2 : ps->output_fps == 60 ? 3 : 0;
        ui_select(a->controls[UI_OUTPUT_FORMAT], fmt);
        ui_check(a->controls[UI_AUTO_SELECT], !(ps->session_flags & AWM_SFLAG_NO_AUTO_SELECT));
        ui_check(a->controls[UI_SELECT_WIRELESS], (ps->session_flags & AWM_SFLAG_SELECT_NEW_WIRELESS) != 0);
        ui_check(a->controls[UI_RECONNECT], a->profile.reconnect);
        a->loading = false;
    }
    wchar_t vers[1024];
    swprintf(vers, 1024, L"ADB: %hs\nscrcpy probe client: %hs\nManaged client: %hs",
             a->view->adb_version[0] ? a->view->adb_version : "Not validated",
             a->view->scrcpy_version[0] ? a->view->scrcpy_version : "Not validated",
             a->view->capture_version[0] ? a->view->capture_version : "Not validated");
    ui_set(a->controls[UI_VERSIONS], vers);

    bool busy_deps = ui_capture_locked(a) || a->view->op_deps;
    bool busy_inst = ui_capture_locked(a) || a->view->op_install;
    ui_enable(a->controls[UI_APPLY_PATHS], !busy_deps);
    ui_enable(a->controls[UI_REGISTER_CAMERA], !busy_inst);
    ui_enable(a->controls[UI_INSTALL_CAMERA], !busy_inst);
    ui_enable(a->controls[UI_RECONNECT], !ui_capture_locked(a) && a->selected.serial[0]);
    sync_dirty_footer(a);
    if (a->settings_content) InvalidateRect(a->settings_content, NULL, FALSE);
}

static void stage_settings(AppUI *a) {
    unsigned preview = (unsigned)SendMessageW(a->controls[UI_PREVIEW_SCALE], CB_GETCURSEL, 0, 0);
    unsigned pipeline = (unsigned)SendMessageW(a->controls[UI_PIPELINE_SCALE], CB_GETCURSEL, 0, 0);
    unsigned theme = (unsigned)SendMessageW(a->controls[UI_THEME], CB_GETCURSEL, 0, 0);
    int fmt = (int)SendMessageW(a->controls[UI_OUTPUT_FORMAT], CB_GETCURSEL, 0, 0);
    int pacing = (int)SendMessageW(a->controls[UI_VIDEO_PACING], CB_GETCURSEL, 0, 0);
    if (preview > 3 || pipeline > 3 || theme > 2 || fmt < 0 || fmt > 3 || pacing < 0 || pacing > 1) return;

    unsigned width = fmt == 1 ? 1280 : fmt == 2 ? 3840 : 1920;
    unsigned fps = fmt == 3 ? 60 : 30;
    unsigned buffer = pacing == 0 ? 1 : 0;
    unsigned sflags = 0;
    if (SendMessageW(a->controls[UI_AUTO_SELECT], BM_GETCHECK, 0, 0) != BST_CHECKED) sflags |= AWM_SFLAG_NO_AUTO_SELECT;
    if (SendMessageW(a->controls[UI_SELECT_WIRELESS], BM_GETCHECK, 0, 0) == BST_CHECKED) sflags |= AWM_SFLAG_SELECT_NEW_WIRELESS;

    a->pending_preview = preview;
    a->pending_pipeline = pipeline;
    a->pending_width = width;
    a->pending_fps = fps;
    a->pending_theme = theme;
    a->pending_pacing = buffer;
    a->pending_sflags = sflags;
    a->settings_save_failed = false;
    /* Compute true dirty state strictly against persisted_settings */
    a->settings_dirty = !staged_matches_persisted(a);
    a->settings_pending = a->settings_dirty;

    ui_theme_update(a, theme, false);
    ui_preview_state(a);
    sync_dirty_footer(a);
}

bool settings_page_command(AppUI *a, int id, int code) {
    bool is_combo = (id == UI_PREVIEW_SCALE || id == UI_PIPELINE_SCALE || id == UI_OUTPUT_FORMAT || id == UI_THEME || id == UI_VIDEO_PACING);
    if (is_combo && (code == CBN_SELENDOK || (code == CBN_SELCHANGE && !SendMessageW(a->controls[id], CB_GETDROPPEDSTATE, 0, 0)))) {
        stage_settings(a);
        /* Live output scaler updates the running pipeline ONLY — never persists before explicit Save */
        if (id == UI_PIPELINE_SCALE && a->view->active && a->manager) {
            NativeCommand *c = calloc(1, sizeof(*c));
            if (c) {
                c->action = N_LIVE_SCALER;
                c->settings.pipeline_scaler = a->pending_pipeline;
                native_manager_send(a->manager, c);
                free(c);
            }
        }
        return true;
    }
    if (id == UI_AUTO_SELECT || id == UI_SELECT_WIRELESS) {
        stage_settings(a);
        return true;
    }
    if (id == UI_SET_SAVE) {
        stage_settings(a);
        if (!a->manager) { a->settings_dirty = false; sync_dirty_footer(a); return true; }
        NativeCommand *c = calloc(1, sizeof(*c));
        if (!c) { ui_set_notice(a, L"Out of memory while saving settings.", UI_TONE_FAILURE); return true; }
        uint32_t rev = ++a->settings_save_req;
        c->action = N_SCALERS;
        c->save_rev = rev;
        c->settings = *authoritative_persisted(a);
        c->settings.preview_scaler = a->pending_preview;
        c->settings.pipeline_scaler = a->pending_pipeline;
        c->settings.output_width = a->pending_width;
        c->settings.output_height = a->pending_width * 9 / 16;
        c->settings.output_fps = a->pending_fps;
        c->settings.ui_theme = a->pending_theme;
        c->settings.video_buffer = a->pending_pacing;
        c->settings.session_flags = a->pending_sflags;
        if (native_manager_send(a->manager, c)) {
            a->settings_saving = true;
            a->settings_save_failed = false;
        } else {
            ui_set_notice(a, L"Operation queue full; settings not saved yet.", UI_TONE_WARNING);
        }
        free(c);
        sync_dirty_footer(a);
        return true;
    }
    if (id == UI_BROWSE_ADB || id == UI_BROWSE_SCRCPY) { browse_exe(a, id == UI_BROWSE_ADB ? UI_ADB : UI_SCRCPY); return true; }
    if (id == UI_APPLY_PATHS) {
        NativeCommand *c = calloc(1, sizeof(*c));
        if (c) {
            c->action = N_SETTINGS;
            c->settings = a->view->settings;
            GetWindowTextW(a->controls[UI_ADB], c->settings.adb, AWM_PATH);
            GetWindowTextW(a->controls[UI_SCRCPY], c->settings.scrcpy, AWM_PATH);
            if (a->manager) native_manager_send(a->manager, c);
            free(c);
        }
        return true;
    }
    if (id == UI_REGISTER_CAMERA) { ui_send(a, N_REGISTER); return true; }
    if (id == UI_INSTALL_CAMERA) { ui_send(a, N_INSTALL_CAMERA); return true; }
    if (id == UI_INSTALL_MIC) {
        ui_set_notice(a, L"WinDroid Microphone requires a signed Windows kernel driver; unsigned development binaries are not installed.", UI_TONE_WARNING);
        return true;
    }
    if (id == UI_RECONNECT) {
        a->profile.reconnect = (SendMessageW(a->controls[id], BM_GETCHECK, 0, 0) == BST_CHECKED);
        ui_save_profile(a);
        return true;
    }
    if (id == UI_ADB_LINK || id == UI_SCRCPY_LINK || id == UI_DRIVER_LINK) {
        const wchar_t *url = id == UI_ADB_LINK ? L"https://developer.android.com/tools/adb"
                           : id == UI_SCRCPY_LINK ? L"https://github.com/Genymobile/scrcpy/releases/latest"
                           : L"https://learn.microsoft.com/en-us/windows-hardware/drivers/install/driver-signing";
        ShellExecuteW(a->window, L"open", url, NULL, NULL, SW_SHOWNORMAL);
        return true;
    }
    return false;
}
