#include "app_ui.h"
#include "app_icon.h"
#include "../composition.h"
#include <math.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windowsx.h>

static AwmAppIcons window_icons;
static AppUI *ui;
static bool classes_registered;

static void status_item(UIStatusItem *item, const wchar_t *label, const wchar_t *value, UIStatusTone tone) {
    awm_wcopy(item->label, 20, label);
    awm_wcopy(item->value, 48, value);
    item->tone = tone;
}

static void status_update(AppUI *a) {
    NativeView *v = a->view;
    UIStatusItem next[4] = {0};
    const wchar_t *val = L"Not checked"; UIStatusTone tone = UI_TONE_NEUTRAL;
    if (a->selected.serial[0]) {
        switch (a->selected.state) {
        case DEV_AUTHORIZED: val = L"Connected"; tone = UI_TONE_READY; break;
        case DEV_UNAUTHORIZED: val = L"Unauthorized"; tone = UI_TONE_WARNING; break;
        case DEV_OFFLINE: val = L"Offline"; tone = UI_TONE_FAILURE; break;
        case DEV_DISCONNECTED: val = L"Disconnected"; tone = UI_TONE_FAILURE; break;
        case DEV_UNSUPPORTED: val = L"Unsupported"; tone = UI_TONE_WARNING; break;
        default: val = L"Unknown"; tone = UI_TONE_WARNING; break;
        }
    } else if (v->adb_version[0] || v->devices.count > 0) {
        val = L"Unselected"; tone = UI_TONE_NEUTRAL;
    }
    status_item(&next[0], L"ADB", val, tone);

    val = L"Stopped"; tone = UI_TONE_NEUTRAL;
    switch (v->phase) {
    case N_STARTING: val = L"Starting"; tone = UI_TONE_PENDING; break;
    case N_STOPPING: val = L"Stopping"; tone = UI_TONE_PENDING; break;
    case N_RECONNECTING: val = L"Retrying"; tone = UI_TONE_WARNING; break;
    case N_ERROR: val = L"Failed"; tone = UI_TONE_FAILURE; break;
    case N_RUNNING:
        val = v->active && v->source_live ? L"Live" : L"Waiting";
        tone = v->active && v->source_live ? UI_TONE_READY : UI_TONE_WARNING;
        break;
    default:
        if (a->selected.serial[0] && a->selected.state == DEV_AUTHORIZED) { val = L"Ready"; tone = UI_TONE_NEUTRAL; }
        break;
    }
    status_item(&next[1], L"Capture", val, tone);

    /* Intentional idle/unavailable states use neutral gray; reserve red strictly for failure. */
    status_item(&next[2], L"Camera", !v->outputs_checked ? L"Checking" : v->camera_registered ? L"Available" : L"Unavailable",
                !v->outputs_checked ? UI_TONE_PENDING : UI_TONE_NEUTRAL);

    val = L"Checking"; tone = UI_TONE_PENDING;
    if (v->outputs_checked) {
        if (!v->microphone_installed) { val = L"Unavailable"; tone = UI_TONE_NEUTRAL; }
        else if (v->active && a->profile.audio) {
            if (v->muted) { val = L"Muted"; tone = UI_TONE_WARNING; }
            else if (v->microphone_forwarding) { val = L"Live"; tone = UI_TONE_READY; }
            else { val = L"Waiting"; tone = UI_TONE_WARNING; }
        } else { val = L"Available"; tone = UI_TONE_NEUTRAL; }
    }
    status_item(&next[3], L"Mic", val, tone);

    if (memcmp(a->status, next, sizeof(next))) {
        for (int i = 0; i < 4; i++) next[i].hit = a->status[i].hit;
        memcpy(a->status, next, sizeof(next));
        if (a->controls[UI_STATUS]) InvalidateRect(a->controls[UI_STATUS], NULL, FALSE);
    }
}

void ui_tooltip_set(AppUI *a, HWND ctrl, const wchar_t *text) {
    if (!a || !a->tooltip || !ctrl) return;
    TOOLINFOW ti = {0}; ti.cbSize = sizeof(ti); ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = GetParent(ctrl); ti.uId = (UINT_PTR)ctrl; ti.lpszText = (LPWSTR)(text ? text : L"");
    if (!SendMessageW(a->tooltip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti)) SendMessageW(a->tooltip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

void ui_select(HWND h, int index) {
    if (h && !SendMessageW(h, CB_GETDROPPEDSTATE, 0, 0) && (int)SendMessageW(h, CB_GETCURSEL, 0, 0) != index) {
        SendMessageW(h, CB_SETCURSEL, (WPARAM)index, 0);
        InvalidateRect(h, NULL, FALSE);
    }
}
void ui_check(HWND h, bool checked) {
    if (h && (SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED) != checked) {
        SendMessageW(h, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
        InvalidateRect(h, NULL, FALSE);
    }
}
void ui_enable(HWND h, bool enabled) {
    if (h && (IsWindowEnabled(h) != FALSE) != enabled) {
        EnableWindow(h, enabled);
        InvalidateRect(h, NULL, FALSE);
    }
}
void ui_show_mode(HWND h, int mode) {
    if (!h) return;
    bool visible = (GetWindowLongPtrW(h, GWL_STYLE) & WS_VISIBLE) != 0;
    if ((mode == SW_SHOW && visible) || (mode == SW_HIDE && !visible)) return;
    ShowWindow(h, mode);
}
void ui_set(HWND h, const wchar_t *s) {
    if (!h || !s) return;
    int n = GetWindowTextLengthW(h);
    wchar_t stack_buf[512];
    wchar_t *old = n < 512 ? stack_buf : malloc(((size_t)n + 1) * sizeof(wchar_t));
    if (old) {
        GetWindowTextW(h, old, n + 1);
        if (wcscmp(old, s)) { SetWindowTextW(h, s); InvalidateRect(h, NULL, FALSE); }
        if (old != stack_buf) free(old);
    } else { SetWindowTextW(h, s); InvalidateRect(h, NULL, FALSE); }
}
void ui_text(HWND h, const char *s) {
    if (!h || !s) return;
    int needed = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    if (needed <= 0) { ui_set(h, L""); return; }
    wchar_t stack_buf[1024];
    wchar_t *w = needed <= 1024 ? stack_buf : malloc((size_t)needed * sizeof(wchar_t));
    if (w) {
        if (MultiByteToWideChar(CP_UTF8, 0, s, -1, w, needed) > 0) ui_set(h, w);
        else ui_set(h, L"");
        if (w != stack_buf) free(w);
    }
}
HWND ui_control(AppUI *a, HWND parent, const wchar_t *cls, const wchar_t *name, DWORD style, int id) {
    HWND h = CreateWindowExW(!wcscmp(cls, L"EDIT") ? WS_EX_CLIENTEDGE : 0, cls, name, WS_CHILD | WS_VISIBLE | style,
                             0, 0, 1, 1, parent, (HMENU)(INT_PTR)id, a->instance, NULL);
    HFONT f = ui_heading_id(id) ? a->heading : (id == UI_LOG ? a->mono : (id == UI_SCREEN_HINT || id == UI_VALIDATION_HINT || id == UI_SET_SAVE_STATUS ? a->font_small : a->font));
    SendMessageW(h, WM_SETFONT, (WPARAM)f, TRUE);
    ui_theme_attach(a, h, cls, style);
    if (id > 0 && id < 256) a->controls[id] = h;
    return h;
}
HWND ui_button(AppUI *a, HWND p, const wchar_t *s, int id, UiButtonKind kind) {
    if (id > 0 && id < 256) a->btn_kind[id] = kind;
    return ui_control(a, p, L"BUTTON", s, BS_OWNERDRAW | WS_TABSTOP, id);
}
HWND ui_combo(AppUI *a, HWND p, int id) {
    return ui_control(a, p, L"COMBOBOX", L"", CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL | WS_TABSTOP, id);
}
HWND ui_edit(AppUI *a, HWND p, int id, DWORD style) {
    return ui_control(a, p, L"EDIT", L"", (style & ES_MULTILINE ? 0 : ES_AUTOHSCROLL) | WS_TABSTOP | style, id);
}
void ui_item(HWND h, const wchar_t *s) { SendMessageW(h, CB_ADDSTRING, 0, (LPARAM)s); }

void ui_move(AppUI *a, HWND h, int x, int y, int w, int height) {
    if (!h) return;
    RECT r; GetWindowRect(h, &r); MapWindowPoints(NULL, GetParent(h), (POINT *)&r, 2);
    int left = ui_px(a, x), top = ui_px(a, y);
    int width = ui_px(a, x + w) - left, tall = ui_px(a, y + height) - top;
    if (width < 0) width = 0; if (tall < 0) tall = 0;
    wchar_t cls[32] = L""; GetClassNameW(h, cls, 32);
    bool combo = !_wcsicmp(cls, L"COMBOBOX");
    if (r.left == left && r.top == top && r.right - r.left == width && (combo || r.bottom - r.top == tall)) return;
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_DEFERERASE;
    if (a->layout_batch) a->layout_batch = DeferWindowPos(a->layout_batch, h, NULL, left, top, width, tall, flags | SWP_NOREDRAW);
    else SetWindowPos(h, NULL, left, top, width, tall, flags);
}

void ui_copy(AppUI *a, const wchar_t *s) {
    if (!s || !s[0]) return;
    size_t bytes = (wcslen(s) + 1) * sizeof(wchar_t);
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, bytes); if (!block) return;
    void *p = GlobalLock(block); if (!p) { GlobalFree(block); return; }
    memcpy(p, s, bytes); GlobalUnlock(block);
    if (OpenClipboard(a->window)) { EmptyClipboard(); if (!SetClipboardData(CF_UNICODETEXT, block)) GlobalFree(block); CloseClipboard(); }
    else GlobalFree(block);
}

void ui_set_invalid(AppUI *a, int id, bool invalid) {
    if (!a || id <= 0 || id >= 256) return;
    if (a->ctrl_invalid[id] != invalid) {
        a->ctrl_invalid[id] = invalid;
        if (a->controls[id]) RedrawWindow(a->controls[id], NULL, NULL, RDW_INVALIDATE | RDW_FRAME);
    }
}

bool ui_capture_locked(const AppUI *a) {
    return a && a->view && (a->view->active || a->view->phase == N_STARTING || a->view->phase == N_RECONNECTING || a->view->phase == N_STOPPING);
}

bool ui_mute_available(const AppUI *a) {
    return a && a->view && a->view->active && a->view->microphone_installed && a->profile.audio;
}

void ui_set_notice(AppUI *a, const wchar_t *text, UIStatusTone tone) {
    if (!a || !text) return;
    bool changed = wcscmp(a->notice_text, text) != 0 || a->notice_tone != tone;
    awm_wcopy(a->notice_text, 1024, text);
    a->notice_tone = tone;
    if (changed && a->controls[UI_NOTICE]) {
        ui_set(a->controls[UI_NOTICE], text);
        ui_tooltip_set(a, a->controls[UI_NOTICE], text);
        InvalidateRect(a->controls[UI_NOTICE], NULL, TRUE);
    }
    bool show_details = (tone == UI_TONE_FAILURE || tone == UI_TONE_WARNING) && a->page != 3 && a->selected.serial[0];
    if (a->controls[UI_DETAILS_BTN]) {
        bool was_vis = IsWindowVisible(a->controls[UI_DETAILS_BTN]) != FALSE;
        ui_show_mode(a->controls[UI_DETAILS_BTN], show_details ? SW_SHOW : SW_HIDE);
        if (was_vis != show_details) ui_layout(a);
    }
}

void ui_send(AppUI *a, NativeAction action) {
    if (a->fixture_mode || !a->manager) return;
    NativeCommand *c = calloc(1, sizeof(*c)); if (!c) return;
    c->action = action; c->device = a->selected; c->capture = a->profile; c->use_capture = true;
    if (!native_manager_send(a->manager, c)) ui_set_notice(a, L"The operation queue is full; retry after the current operation.", UI_TONE_WARNING);
    free(c);
}

void ui_save_profile(AppUI *a) {
    char error[1024];
    if (a->loading || !a->selected.serial[0]) return;
    if (native_capture_validate(&a->profile, &a->selected, &a->view->features, error, sizeof(error))) ui_send(a, N_PROFILE);
    else { wchar_t werr[512]; utf8_to_wide(error, werr, 512); ui_set_notice(a, werr, UI_TONE_FAILURE); }
}

void ui_switch_page(AppUI *a, int page) {
    if (!a || page < 0 || page > 3 || a->page == page) return;
    device_chooser_close(a); qr_popup_close(a);
    a->page = page;
    TabCtrl_SetCurSel(a->controls[UI_TABS], page);
    InvalidateRect(a->controls[UI_TABS], NULL, FALSE);
    if ((page == 0 || page == 1) && !a->fixture_mode && a->manager && !a->view->active && a->view->features.adb_mdns) {
        a->last_mdns_poll = GetTickCount64();
        ui_send(a, N_MDNS_QUIET);
    }
    ui_layout(a);
    if (page == 3) diagnostics_page_update(a);
}

void ui_select_device(AppUI *a, const Device *d) {
    if (!a || !d) return;
    if (a->view->active || a->view->phase == N_RECONNECTING) {
        ui_set_notice(a, L"Stop capture before changing device.", UI_TONE_WARNING);
        return;
    }
    a->user_deselected = false;
    a->selected = *d;
    CaptureKind kind = native_last_kind(&a->view->settings, d->serial);
    native_capture_get(&a->view->settings, d->serial, kind, &a->profile);
    a->caps_key[0] = 0;
    ui_profile_controls(a);
    bool cached = !strcmp(a->view->capabilities_serial, d->serial) && !strcmp(a->view->capabilities_transport, d->transport_id) &&
                  !strcmp(a->view->capabilities_version, a->view->scrcpy_version) &&
                  (kind == CAPTURE_CAMERA ? a->view->capabilities_camera_ok : a->view->capabilities_screen_ok);
    a->probe_revision = a->view->probe_revision;
    a->probing = d->state == DEV_AUTHORIZED && !cached && !a->fixture_mode;
    if (a->probing) ui_send(a, N_PROBE);
    capture_page_update(a);
    devices_page_update(a, false);
    status_update(a);
    ui_layout(a);
}

static void canvas_source_size(AppUI *a, uint32_t *sw, uint32_t *sh) {
    if (a->view && awm_frame_shape(a->view->width, a->view->height)) { *sw = a->view->width; *sh = a->view->height; }
    else { *sw = 1920; *sh = 1080; }
}

void ui_set_zoom(AppUI *a, float zoom, float pan_x, float pan_y) {
    if (!a) return;
    if (!(zoom >= 1.0f)) zoom = 1.0f; if (zoom > 8.0f) zoom = 8.0f;
    if (zoom < 1.015f) zoom = 1.0f;
    if (!(pan_x >= 0.0f && pan_x <= 1.0f)) pan_x = 0.5f;
    if (!(pan_y >= 0.0f && pan_y <= 1.0f)) pan_y = 0.5f;
    unsigned framing = a->view && a->view->active ? a->active_framing : (unsigned)a->profile.framing;
    if (zoom <= 1.0001f && framing == FRAME_FIT) { pan_x = 0.5f; pan_y = 0.5f; }
    else {
        uint32_t sw, sh; canvas_source_size(a, &sw, &sh);
        if (a->profile.rotation == 90 || a->profile.rotation == 270) { uint32_t t = sw; sw = sh; sh = t; }
        RECT r = {0}; if (a->canvas) GetClientRect(a->canvas, &r);
        uint32_t cw = r.right > 0 ? (uint32_t)r.right : 1920, ch = r.bottom > 0 ? (uint32_t)r.bottom : 1080;
        AwmComposition comp;
        if (awm_composition_zoom(sw, sh, cw, ch, framing, zoom, pan_x, pan_y, &comp)) {
            pan_x = comp.u + comp.uw * 0.5f; pan_y = comp.v + comp.vh * 0.5f;
        }
    }
    a->active_zoom = zoom; a->active_pan_x = pan_x; a->active_pan_y = pan_y;
    if (a->renderer) preview_worker_set_zoom(a->renderer, zoom, pan_x, pan_y);
    if (a->manager) native_manager_set_zoom(a->manager, zoom, pan_x, pan_y);
    capture_page_sync_zoom(a);
}

void ui_set_mute(AppUI *a, bool muted) {
    if (!a) return;
    a->view->muted = muted;
    if (a->manager) native_manager_set_mute(a->manager, muted);
    a->loading = true;
    ui_check(a->controls[UI_OUT_MUTE], muted);
    ui_check(a->controls[UI_AUDIO_MUTE], muted);
    a->loading = false;
    status_update(a);
}

void ui_preview_state(AppUI *a) {
    if (!a || !a->canvas || !a->placeholder) return;
    bool enabled = !a->fixture_mode && !a->closing && a->page == 0 && !a->hide_preview && !IsIconic(a->window) && a->view->active;
    if (a->renderer) {
        preview_worker_update(a->renderer, a->view->mapping_name, enabled, a->settings_pending ? a->pending_preview : a->view->settings.preview_scaler, a->active_framing);
        preview_worker_set_zoom(a->renderer, a->active_zoom, a->active_pan_x, a->active_pan_y);
    }
    bool live = enabled && a->renderer && preview_worker_live(a->renderer);
    if (a->hide_preview) {
        ui_show_mode(a->canvas, SW_HIDE);
        ui_show_mode(a->placeholder, SW_HIDE);
        return;
    }
    bool canvas_vis = (GetWindowLongPtrW(a->canvas, GWL_STYLE) & WS_VISIBLE) != 0;
    ui_show_mode(a->canvas, live ? SW_SHOW : SW_HIDE);
    ui_show_mode(a->placeholder, live ? SW_HIDE : SW_SHOW);
    if (live && !canvas_vis && a->renderer) preview_worker_redraw(a->renderer);
    const wchar_t *msg = (a->renderer && preview_worker_failed(a->renderer)) ? L"Output preview\nPreview rendering failed. Inspect Diagnostics."
                       : a->view->active ? L"Output preview\nWaiting for a valid source frame…"
                       : a->selected.serial[0] ? L"Output preview\nStart capture to see the output."
                       : L"Output preview\nChoose a device and start capture.";
    ui_set(a->placeholder, msg);
}

/* Global shell layout: matches docs/WINDOWS_UI_TEMPLATE.md exact pixel budgets. */
void ui_layout(AppUI *a) {
    if (!a || !a->controls[UI_TABS]) return;
    if (IsIconic(a->window)) { ui_preview_state(a); return; }
    RECT cr; GetClientRect(a->window, &cr);
    int w = ui_dip(a, cr.right), h = ui_dip(a, cr.bottom);
    if (w < 400) w = 400; if (h < 300) h = 300;
    a->compact_layout = (w < 900);

    int nav_h = a->compact_layout ? 57 : 43;
    int inset = a->compact_layout ? 8 : 12;
    /* Capture-only Outputs strip (65/63 DIP) or Settings-only sticky footer (57 DIP) */
    int out_h = a->compact_layout ? 63 : 65;
    int foot_h = (a->page == 0) ? out_h : (a->page == 2) ? 57 : 0;
    int act_h = a->compact_layout ? 55 : 57;
    int page_y = nav_h + inset;
    int page_h = h - nav_h - foot_h - act_h - 2 * inset;
    if (page_h < 120) page_h = 120;

    a->nav_rect = (RECT){0, 0, ui_px(a, w), ui_px(a, nav_h)};
    a->output_strip_rect = (RECT){0, ui_px(a, h - act_h - (a->page == 0 ? out_h : 0)), ui_px(a, w), ui_px(a, h - act_h)};
    a->action_band_rect = (RECT){0, ui_px(a, h - act_h), ui_px(a, w), ui_px(a, h)};

    /* Variable-width Navigation tabs (left) + 4 semantic status dots (right) */
    int tab_h = a->compact_layout ? 32 : 35;
    TabCtrl_SetPadding(a->controls[UI_TABS], ui_px(a, a->compact_layout ? 10 : 14), ui_px(a, 6));
    TabCtrl_SetMinTabWidth(a->controls[UI_TABS], ui_px(a, a->compact_layout ? 72 : 90));
    /* Give tab strip generous width so Win32 never spawns horizontal spin arrows */
    int tabs_total = a->compact_layout ? 328 : 404;
    ui_move(a, a->controls[UI_TABS], inset, nav_h - tab_h - 1, tabs_total, tab_h + 1);
    RECT last_tab = {0};
    if (TabCtrl_GetItemRect(a->controls[UI_TABS], 3, &last_tab) && last_tab.right > 0) {
        int actual_tabs = ui_dip(a, last_tab.right) + 4;
        if (actual_tabs < tabs_total) {
            tabs_total = actual_tabs;
            ui_move(a, a->controls[UI_TABS], inset, nav_h - tab_h - 1, tabs_total, tab_h + 1);
        }
    }
    int st_x = inset + tabs_total + 12;
    int st_w = w - st_x - inset; if (st_w < 120) st_w = 120;
    ui_move(a, a->controls[UI_STATUS], st_x, 4, st_w, nav_h - 8);

    /* Active page container */
    int pw = w - 2 * inset;
    for (int i = 0; i < 4; i++) {
        ui_move(a, a->pages[i], inset, page_y, pw, page_h);
        ui_show_mode(a->pages[i], a->page == i ? SW_SHOW : SW_HIDE);
    }

    /* Capture-only compact Outputs strip (UI-G05) */
    HWND os = a->controls[UI_OUTPUT_STRIP];
    ui_show_mode(os, a->page == 0 ? SW_SHOW : SW_HIDE);
    if (a->page == 0) {
        ui_move(a, os, 0, h - act_h - out_h, w, out_h);
        int pad_x = inset;
        int right_block = 166;
        /* Measure widest displayed output name so Copy sits immediately adjacent (10 DIP gap) */
        const wchar_t *cam_n = (a->view && a->view->camera_name[0]) ? a->view->camera_name : L"WinDroid Camera";
        const wchar_t *mic_n = (a->view && a->view->microphone_name[0]) ? a->view->microphone_name : L"WinDroid Microphone";
        int measured_dip = 126;
        HDC mdc = GetDC(a->window);
        if (mdc) {
            HFONT oldf = SelectObject(mdc, a->font);
            SIZE s1 = {0}, s2 = {0};
            GetTextExtentPoint32W(mdc, cam_n, (int)wcslen(cam_n), &s1);
            GetTextExtentPoint32W(mdc, mic_n, (int)wcslen(mic_n), &s2);
            SelectObject(mdc, oldf); ReleaseDC(a->window, mdc);
            int mx = s1.cx > s2.cx ? s1.cx : s2.cx;
            measured_dip = ui_dip(a, mx) + 12;
            if (measured_dip < 96) measured_dip = 96;
        }
        int name_col_x = pad_x + 60 + 6 + 10 + 118 + 6;
        int max_copy_x = w - pad_x - right_block - 54;
        int copy_x = name_col_x + measured_dip;
        if (copy_x > max_copy_x) copy_x = max_copy_x;
        if (copy_x < name_col_x + 76) copy_x = name_col_x + 76;
        int mic_btn_w = (a->view && a->view->microphone_installed) ? 46 : 54;
        ui_move(a, a->controls[UI_OUT_COPY_CAM], copy_x, 6, 46, 26);
        ui_move(a, a->controls[UI_OUT_COPY_MIC], copy_x, 34, mic_btn_w, 26);
        ui_move(a, a->controls[UI_OUT_TEST], w - pad_x - 74, 10, 74, 26);
        ui_move(a, a->controls[UI_OUT_MUTE], w - pad_x - 74 - 69, 20, 62, 24);
    }

    /* Settings-only full-width sticky footer (57 DIP above action band) */
    if (a->settings_footer) {
        ui_show_mode(a->settings_footer, a->page == 2 ? SW_SHOW : SW_HIDE);
        if (a->page == 2) {
            ui_move(a, a->settings_footer, 0, h - act_h - 57, w, 57);
            ui_move(a, a->controls[UI_SET_SAVE_STATUS], inset, 19, w - 2 * inset - 128, 20);
            ui_move(a, a->controls[UI_SET_SAVE], w - inset - 114, 14, 114, 30);
        }
    }

    /* Persistent Bottom Action Band (all 4 pages: 57/55 DIP, 154x34 primary CTA) */
    int act_y = h - act_h;
    int cta_w = 154, cta_h = 34;
    int cta_x = w - inset - cta_w;
    int det_w = 76;
    bool det_vis = a->controls[UI_DETAILS_BTN] && IsWindowVisible(a->controls[UI_DETAILS_BTN]);
    int notice_r = det_vis ? (cta_x - det_w - 16) : (cta_x - 12);
    if (notice_r < inset + 120) notice_r = inset + 120;
    ui_move(a, a->controls[UI_NOTICE], inset, act_y + (act_h - 32) / 2, notice_r - inset, 32);
    ui_move(a, a->controls[UI_DETAILS_BTN], cta_x - det_w - 8, act_y + (act_h - cta_h) / 2, det_w, cta_h);
    ui_move(a, a->controls[UI_START], cta_x, act_y + (act_h - cta_h) / 2, cta_w, cta_h);

    /* Per-page layouts */
    capture_page_layout(a, pw, page_h);
    devices_page_layout(a, pw, page_h);
    settings_page_layout(a, pw, page_h);
    diagnostics_page_layout(a, pw, page_h);
    ui_preview_state(a);
    RedrawWindow(a->window, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
}

static void refresh_internal(AppUI *a) {
    HWND focused = GetFocus();
    if (focused && IsChild(a->window, focused)) a->last_focus = focused;
    if (!a->fixture_mode && a->manager) {
        a->view_revision = native_manager_revision(a->manager);
        native_manager_snapshot(a->manager, a->view);
    }
    unsigned theme = a->settings_pending ? a->pending_theme : a->view->settings.ui_theme;
    if (theme != a->theme_mode) ui_theme_update(a, theme, false);

    bool locked = a->view->active || a->view->phase == N_RECONNECTING || a->view->phase == N_STARTING || a->view->phase == N_STOPPING;

    /* Issue #6: if manager rejected an N_RESTART, roll back Capture controls to active_profile */
    if (a->view->restart_rejected_rev != a->last_rejected_rev) {
        a->last_rejected_rev = a->view->restart_rejected_rev;
        if (a->view->active) {
            a->profile = a->view->active_profile;
            a->advanced_dirty = false;
            ui_profile_controls(a);
        }
    }

    /* Authoritative device inventory reconciliation (Issue #3 fixed: never desync a->selected!) */
    char key[24576] = {0};
    for (int i = 0; i < a->view->devices.count; i++) {
        const Device *d = &a->view->devices.items[i];
        size_t n = strlen(key);
        snprintf(key + n, sizeof(key) - n, "%.255s/%.31s/%d/%d;", d->serial, d->transport_id, d->state, d->sdk);
    }
    bool changed = strcmp(key, a->device_key) != 0;
    bool rebound_authorized = false;
    if (changed) {
        awm_copy(a->device_key, sizeof(a->device_key), key);
        if (a->selected.serial[0]) {
            int exact = find_device(&a->view->devices, a->selected.serial, a->selected.transport_id);
            if (exact >= 0) {
                a->selected = a->view->devices.items[exact];
            } else {
                int rebound = -1;
                if (a->selected.transport != TRANSPORT_UNKNOWN) {
                    for (int i = 0; i < a->view->devices.count; i++) {
                        const Device *d = &a->view->devices.items[i];
                        if (d->state == DEV_AUTHORIZED && !strcmp(d->serial, a->selected.serial) && d->transport == a->selected.transport) { rebound = i; break; }
                    }
                }
                if (rebound >= 0) {
                    a->selected = a->view->devices.items[rebound];
                    rebound_authorized = !locked;
                } else if (!locked) {
                    /* Issue #3: vanished transport while idle MUST clear a->selected cleanly */
                    memset(&a->selected, 0, sizeof(a->selected));
                    a->caps_key[0] = 0;
                    native_capture_default(&a->profile, a->profile.kind, 0);
                    ui_profile_controls(a);
                }
            }
        }
    /* Refresh a->inspected in place if present, or clear if disappeared */
        if (a->inspected.serial[0]) {
            int insp_idx = find_device(&a->view->devices, a->inspected.serial, a->inspected.transport_id);
            if (insp_idx >= 0) a->inspected = a->view->devices.items[insp_idx];
            else memset(&a->inspected, 0, sizeof(a->inspected));
        }
        if (!a->inspected.serial[0] && a->selected.serial[0]) a->inspected = a->selected;

        /* Honor AWM_SFLAG_SELECT_NEW_WIRELESS when a newly authorized wireless device appears while idle */
        if (!locked && !a->fixture_mode && (a->view->settings.session_flags & AWM_SFLAG_SELECT_NEW_WIRELESS)) {
            for (int i = 0; i < a->view->devices.count; i++) {
                const Device *d = &a->view->devices.items[i];
                if (d->state == DEV_AUTHORIZED && d->transport == TRANSPORT_WIRELESS &&
                    (!a->selected.serial[0] || strcmp(a->selected.serial, d->serial) != 0)) {
                    ui_select_device(a, d);
                    break;
                }
            }
        }
    }

    if (rebound_authorized && !a->view->op_probe && !a->fixture_mode) {
        a->caps_key[0] = 0; a->probe_revision = a->view->probe_revision; a->probing = true; ui_send(a, N_PROBE);
    }

    /* Smart single-device pre-selection without auto-starting capture */
    bool auto_select_on = !(a->view->settings.session_flags & AWM_SFLAG_NO_AUTO_SELECT);
    if (auto_select_on && !a->selected.serial[0] && !a->user_deselected && !locked && !a->view->op_probe && a->view->outputs_checked && !a->fixture_mode) {
        int auth_idx = -1, auth_count = 0, saved_idx = -1, saved_count = 0;
        for (int i = 0; i < a->view->devices.count; i++) {
            const Device *d = &a->view->devices.items[i]; if (d->state != DEV_AUTHORIZED) continue;
            auth_idx = i; auth_count++;
            for (int k = 0; k < a->view->settings.capture_count; k++)
                if (!strcmp(a->view->settings.captures[k].serial, d->serial)) { saved_idx = i; saved_count++; break; }
        }
        int pick = auth_count == 1 ? auth_idx : (saved_count == 1 ? saved_idx : -1);
        if (pick >= 0) ui_select_device(a, &a->view->devices.items[pick]);
    }

    if (a->probing && !a->view->op_probe && a->view->probe_revision != a->probe_revision) a->probing = false;

    /* Primary CTA button state (matches 01_capture vs 02_capture_empty screenshots) */
    bool has_auth = a->selected.serial[0] && a->selected.state == DEV_AUTHORIZED;
    const wchar_t *cta = L"Select device";
    bool cta_blue = false, cta_enabled = true;
    if (a->closing) { cta = L"Closing…"; cta_enabled = false; }
    else if (a->view->phase == N_STOPPING) { cta = L"Stopping…"; cta_enabled = false; }
    else if (a->view->phase == N_RECONNECTING) { cta = L"Cancel reconnect"; cta_blue = true; }
    else if (a->view->phase == N_STARTING) { cta = L"Cancel start"; cta_blue = true; }
    else if (a->view->active) { cta = L"Stop Capture"; cta_blue = true; }
    else if (a->probing || a->view->op_probe) { cta = L"Cancel probe"; cta_blue = false; }
    else if (has_auth) { cta = L"Start Capture"; cta_blue = true; }
    else { cta = L"Select device"; cta_blue = false; cta_enabled = true; }
    a->btn_checked[UI_START] = cta_blue;
    ui_set(a->controls[UI_START], cta);
    ui_enable(a->controls[UI_START], cta_enabled);
    InvalidateRect(a->controls[UI_START], NULL, FALSE);

    /* Bottom operation notice */
    if (!a->selected.serial[0] && !a->view->active && !a->view->notice[0]) {
        ui_set_notice(a, L"Choose an Android device.", UI_TONE_WARNING);
    } else if (a->view->notice[0]) {
        wchar_t wnote[1024]; utf8_to_wide(a->view->notice, wnote, 1024);
        UIStatusTone nt = a->view->phase == N_ERROR ? UI_TONE_FAILURE
                        : (!a->selected.serial[0] && !a->view->active) ? UI_TONE_WARNING
                        : UI_TONE_NEUTRAL;
        if (strstr(a->view->notice, "failed") || strstr(a->view->notice, "unavailable") || strstr(a->view->notice, "refused") || strstr(a->view->notice, "exited")) nt = UI_TONE_FAILURE;
        else if (strstr(a->view->notice, "Choose") || strstr(a->view->notice, "Stop capture")) nt = UI_TONE_WARNING;
        ui_set_notice(a, wnote, nt);
    } else if (has_auth && !a->view->active) {
        ui_set_notice(a, L"Ready to start.", UI_TONE_NEUTRAL);
    }

    /* Outputs strip controls */
    ui_enable(a->controls[UI_OUT_COPY_CAM], a->view->camera_registered);
    ui_set(a->controls[UI_OUT_COPY_MIC], a->view->microphone_installed ? L"Copy" : L"Setup");
    ui_enable(a->controls[UI_OUT_COPY_MIC], TRUE);
    ui_enable(a->controls[UI_OUT_MUTE], ui_mute_available(a));
    a->loading = true;
    ui_check(a->controls[UI_OUT_MUTE], a->view->muted);
    a->loading = false;
    if (a->controls[UI_OUTPUT_STRIP]) InvalidateRect(a->controls[UI_OUTPUT_STRIP], NULL, FALSE);

    status_update(a);
    capture_page_update(a);
    devices_page_update(a, changed);
    settings_page_update(a);
    if (a->page == 3) diagnostics_page_update(a);
    device_chooser_refresh(a);
    ui_preview_state(a);
}

static void fonts(AppUI *a) {
    if (a->font) DeleteObject(a->font);
    if (a->font_med) DeleteObject(a->font_med);
    if (a->heading) DeleteObject(a->heading);
    if (a->font_small) DeleteObject(a->font_small);
    if (a->font_title) DeleteObject(a->font_title);
    if (a->mono) DeleteObject(a->mono);
    int dpi = (int)(a->dpi ? a->dpi : 96);
    /* Crisp grayscale-antialiased Segoe UI hierarchy (avoid GDI double-weight bug on "Segoe UI Semibold") */
    a->font = CreateFontW(-MulDiv(19, dpi, 144), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    a->font_med = CreateFontW(-MulDiv(19, dpi, 144), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    a->heading = CreateFontW(-MulDiv(19, dpi, 144), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    a->font_small = CreateFontW(-MulDiv(17, dpi, 144), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    a->font_title = CreateFontW(-MulDiv(11, dpi, 72), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    a->mono = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Consolas");
    for (int i = 0; i < 256; i++) {
        if (!a->controls[i]) continue;
        HFONT f = ui_heading_id(i) ? a->heading : (i == UI_LOG ? a->mono : (i == UI_SCREEN_HINT || i == UI_VALIDATION_HINT || i == UI_SET_SAVE_STATUS ? a->font_small : a->font));
        SendMessageW(a->controls[i], WM_SETFONT, (WPARAM)f, TRUE);
    }
    if (a->placeholder) SendMessageW(a->placeholder, WM_SETFONT, (WPARAM)a->font, TRUE);
}

static LRESULT CALLBACK pane_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    AppUI *a = (AppUI *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!a) a = ui;
    if (!a) return DefWindowProcW(h, m, w, l);

    if (h == a->devices_content && devices_page_mouse(a, h, m, w, l)) return 0;
    if (h == a->controls[UI_DIAG_STAGES] && diagnostics_page_stages_input(a, h, m, w, l)) return 0;

    /* Draggable Diagnostics splitter */
    if (h == a->controls[UI_DIAG_SPLITTER]) {
        if (m == WM_SETCURSOR) { SetCursor(LoadCursorW(NULL, IDC_SIZENS)); return TRUE; }
        if (m == WM_LBUTTONDOWN) { SetCapture(h); return 0; }
        if (m == WM_MOUSEMOVE && GetCapture() == h) {
            POINT pt; GetCursorPos(&pt); ScreenToClient(a->pages[3], &pt);
            RECT pr; GetClientRect(a->pages[3], &pr);
            int top_y = a->diag_stages_rect.top;
            int avail = pr.bottom - top_y - ui_px(a, 36);
            if (avail > 80) {
                int pct = MulDiv(pt.y - top_y, 100, avail);
                if (pct < 28) pct = 28; if (pct > 75) pct = 75;
                if (pct != a->diag_split_pct) { a->diag_split_pct = pct; ui_layout(a); }
            }
            return 0;
        }
        if (m == WM_LBUTTONUP || m == WM_CANCELMODE) { if (GetCapture() == h) ReleaseCapture(); return 0; }
    }

    LRESULT themed;
    if (ui_theme_message(a, h, m, w, l, &themed)) return themed;
    if (m == WM_COMMAND || m == WM_NOTIFY) return SendMessageW(a->window, m, w, l);

    /* Smooth vertical scrolling for Capture inspector, Devices, and Settings viewports */
    if ((m == WM_VSCROLL && h == a->inspector_panel) || (m == WM_MOUSEWHEEL && (h == a->inspector_panel || h == a->property_viewport || h == a->property_content))) {
        SCROLLINFO info = {0}; info.cbSize = sizeof(info); info.fMask = SIF_ALL; GetScrollInfo(a->controls[UI_PROPERTY_SCROLL], SB_CTL, &info);
        int n = info.nPos;
        if (m == WM_MOUSEWHEEL) { a->wheel_remainder += GET_WHEEL_DELTA_WPARAM(w) * 36; n -= a->wheel_remainder / WHEEL_DELTA; a->wheel_remainder %= WHEEL_DELTA; }
        else { int code = LOWORD(w); if (code == SB_LINEUP) n -= 24; else if (code == SB_LINEDOWN) n += 24; else if (code == SB_PAGEUP) n -= (int)info.nPage; else if (code == SB_PAGEDOWN) n += (int)info.nPage; else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) n = HIWORD(w); }
        int mx = info.nMax - (int)info.nPage + 1; if (mx < 0) mx = 0; if (n < 0) n = 0; if (n > mx) n = mx;
        if (n != a->property_scroll) { a->property_scroll = n; capture_property_scroll(a); }
        return 0;
    }
    if ((m == WM_VSCROLL && h == a->pages[1]) || (m == WM_MOUSEWHEEL && (h == a->pages[1] || h == a->devices_viewport || h == a->devices_content))) {
        SCROLLINFO info = {0}; info.cbSize = sizeof(info); info.fMask = SIF_ALL; GetScrollInfo(a->controls[UI_DEV_SCROLL], SB_CTL, &info);
        int n = info.nPos;
        if (m == WM_MOUSEWHEEL) { a->wheel_remainder += GET_WHEEL_DELTA_WPARAM(w) * 40; n -= a->wheel_remainder / WHEEL_DELTA; a->wheel_remainder %= WHEEL_DELTA; }
        else { int code = LOWORD(w); if (code == SB_LINEUP) n -= 28; else if (code == SB_LINEDOWN) n += 28; else if (code == SB_PAGEUP) n -= (int)info.nPage; else if (code == SB_PAGEDOWN) n += (int)info.nPage; else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) n = HIWORD(w); }
        int mx = info.nMax - (int)info.nPage + 1; if (mx < 0) mx = 0; if (n < 0) n = 0; if (n > mx) n = mx;
        if (n != a->devices_scroll) { a->devices_scroll = n; devices_page_scroll(a); }
        return 0;
    }
    if ((m == WM_VSCROLL && h == a->pages[2]) || (m == WM_MOUSEWHEEL && (h == a->pages[2] || h == a->settings_viewport || h == a->settings_content))) {
        SCROLLINFO info = {0}; info.cbSize = sizeof(info); info.fMask = SIF_ALL; GetScrollInfo(a->controls[UI_SET_SCROLL], SB_CTL, &info);
        int n = info.nPos;
        if (m == WM_MOUSEWHEEL) { a->wheel_remainder += GET_WHEEL_DELTA_WPARAM(w) * 40; n -= a->wheel_remainder / WHEEL_DELTA; a->wheel_remainder %= WHEEL_DELTA; }
        else { int code = LOWORD(w); if (code == SB_LINEUP) n -= 28; else if (code == SB_LINEDOWN) n += 28; else if (code == SB_PAGEUP) n -= (int)info.nPage; else if (code == SB_PAGEDOWN) n += (int)info.nPage; else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) n = HIWORD(w); }
        int mx = info.nMax - (int)info.nPage + 1; if (mx < 0) mx = 0; if (n < 0) n = 0; if (n > mx) n = mx;
        if (n != a->settings_scroll) { a->settings_scroll = n; settings_page_scroll(a); }
        return 0;
    }
    if ((m == WM_VSCROLL && h == a->pages[3]) || (m == WM_MOUSEWHEEL && h == a->pages[3])) {
        HWND log = a->controls[UI_LOG];
        if (log) {
            SCROLLINFO info = {0}; info.cbSize = sizeof(info); info.fMask = SIF_ALL;
            GetScrollInfo(a->controls[UI_DIAG_VSCROLL], SB_CTL, &info);
            int cur = (int)SendMessageW(log, EM_GETFIRSTVISIBLELINE, 0, 0);
            int next = cur;
            if (m == WM_MOUSEWHEEL) next -= (GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA) * 3;
            else {
                int code = LOWORD(w);
                if (code == SB_LINEUP) next -= 1;
                else if (code == SB_LINEDOWN) next += 1;
                else if (code == SB_PAGEUP) next -= (int)info.nPage;
                else if (code == SB_PAGEDOWN) next += (int)info.nPage;
                else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) next = HIWORD(w);
            }
            int mx = info.nMax - (int)info.nPage + 1; if (mx < 0) mx = 0;
            if (next < 0) next = 0; if (next > mx) next = mx;
            if (next != cur) {
                SendMessageW(log, EM_LINESCROLL, 0, next - cur);
                SCROLLINFO si = {0}; si.cbSize = sizeof(si); si.fMask = SIF_POS; si.nPos = next;
                SetScrollInfo(a->controls[UI_DIAG_VSCROLL], SB_CTL, &si, TRUE);
            }
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static LRESULT CALLBACK placeholder_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    AppUI *a = (AppUI *)GetWindowLongPtrW(h, GWLP_USERDATA); if (!a) a = ui;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        PAINTSTRUCT ps; HDC out = (m == WM_PAINT && !w) ? BeginPaint(h, &ps) : (HDC)w;
        RECT r; GetClientRect(h, &r);
        ui_fill_rect(out, &r, a ? a->pal.preview : RGB(0, 0, 0));
        wchar_t s[256] = L""; GetWindowTextW(h, s, 256);
        wchar_t *nl = wcschr(s, L'\n');
        int cy = r.bottom / 2;
        if (nl && a) {
            *nl = 0;
            RECT t1 = {ui_px(a, 12), cy - ui_px(a, 24), r.right - ui_px(a, 12), cy - ui_px(a, 2)};
            RECT t2 = {ui_px(a, 12), cy + ui_px(a, 2), r.right - ui_px(a, 12), cy + ui_px(a, 28)};
            ui_draw_text(out, a->heading, t1, s, a->pal.preview_text, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
            ui_draw_text(out, a->font, t2, nl + 1, a->pal.preview_text, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        } else if (a) {
            ui_draw_text(out, a->font, r, s, a->pal.preview_text, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
        }
        if (m == WM_PAINT && !w) EndPaint(h, &ps);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void canvas_zoom_anchored(AppUI *a, HWND h, float next_zoom, float su, float sv, int mx, int my) {
    RECT r; GetClientRect(h, &r); if (r.right <= 0 || r.bottom <= 0) return;
    uint32_t sw, sh; canvas_source_size(a, &sw, &sh);
    unsigned framing = a->view && a->view->active ? a->active_framing : (unsigned)a->profile.framing;
    AwmComposition probe;
    if (!awm_composition_zoom(sw, sh, (uint32_t)r.right, (uint32_t)r.bottom, framing, next_zoom, 0.5f, 0.5f, &probe)) { ui_set_zoom(a, next_zoom, 0.5f, 0.5f); return; }
    float nfx = probe.width ? ((float)mx - (float)probe.x) / (float)probe.width : 0.5f;
    float nfy = probe.height ? ((float)my - (float)probe.y) / (float)probe.height : 0.5f;
    if (nfx < 0.0f) nfx = 0.0f; if (nfx > 1.0f) nfx = 1.0f; if (nfy < 0.0f) nfy = 0.0f; if (nfy > 1.0f) nfy = 1.0f;
    float nu = su - nfx * probe.uw, nv = sv - nfy * probe.vh;
    if (nu < 0.0f) nu = 0.0f; if (nu > 1.0f - probe.uw) nu = 1.0f - probe.uw;
    if (nv < 0.0f) nv = 0.0f; if (nv > 1.0f - probe.vh) nv = 1.0f - probe.vh;
    ui_set_zoom(a, next_zoom, nu + probe.uw * 0.5f, nv + probe.vh * 0.5f);
}

static LRESULT CALLBACK canvas_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    AppUI *a = (AppUI *)GetWindowLongPtrW(h, GWLP_USERDATA); if (!a) a = ui;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) { PAINTSTRUCT p; BeginPaint(h, &p); EndPaint(h, &p); return 0; }
    if (m == WM_MOUSEWHEEL && a && !a->closing) {
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)}; ScreenToClient(h, &pt);
        RECT r; GetClientRect(h, &r); if (r.right <= 0 || r.bottom <= 0) return 0;
        uint32_t sw, sh; canvas_source_size(a, &sw, &sh);
        unsigned framing = a->view && a->view->active ? a->active_framing : (unsigned)a->profile.framing;
        AwmComposition cur; if (!awm_composition_zoom(sw, sh, (uint32_t)r.right, (uint32_t)r.bottom, framing, a->active_zoom, a->active_pan_x, a->active_pan_y, &cur)) return 0;
        float fx = cur.width ? ((float)pt.x - (float)cur.x) / (float)cur.width : 0.5f;
        float fy = cur.height ? ((float)pt.y - (float)cur.y) / (float)cur.height : 0.5f;
        if (fx < 0.0f) fx = 0.0f; if (fx > 1.0f) fx = 1.0f; if (fy < 0.0f) fy = 0.0f; if (fy > 1.0f) fy = 1.0f;
        float su = cur.u + fx * cur.uw, sv = cur.v + fy * cur.vh;
        float notches = (float)GET_WHEEL_DELTA_WPARAM(w) / (float)WHEEL_DELTA;
        float next_zoom = a->active_zoom * powf(1.15f, notches);
        if (notches < 0.0f && next_zoom < 1.03f) next_zoom = 1.0f;
        if (next_zoom < 1.0f) next_zoom = 1.0f; if (next_zoom > 8.0f) next_zoom = 8.0f;
        canvas_zoom_anchored(a, h, next_zoom, su, sv, pt.x, pt.y);
        return 0;
    }
    if (m == WM_LBUTTONDBLCLK && a && !a->closing) { ui_set_zoom(a, 1.0f, 0.5f, 0.5f); return 0; }
    if (m == WM_LBUTTONDOWN && a && !a->closing) {
        RECT r; GetClientRect(h, &r); if (r.right <= 0 || r.bottom <= 0) return 0;
        int mx = GET_X_LPARAM(l), my = GET_Y_LPARAM(l);
        uint32_t sw, sh; canvas_source_size(a, &sw, &sh);
        unsigned framing = a->view && a->view->active ? a->active_framing : (unsigned)a->profile.framing;
        AwmComposition cur; if (!awm_composition_zoom(sw, sh, (uint32_t)r.right, (uint32_t)r.bottom, framing, a->active_zoom, a->active_pan_x, a->active_pan_y, &cur)) return 0;
        a->dragging_preview = true; a->drag_start.x = mx; a->drag_start.y = my;
        a->drag_start_zoom = a->active_zoom; a->drag_start_pan_x = a->active_pan_x; a->drag_start_pan_y = a->active_pan_y;
        a->drag_zoom_mode = (cur.uw >= 0.999f && cur.vh >= 0.999f);
        float fx = cur.width ? ((float)mx - (float)cur.x) / (float)cur.width : 0.5f;
        float fy = cur.height ? ((float)my - (float)cur.y) / (float)cur.height : 0.5f;
        if (fx < 0.0f) fx = 0.0f; if (fx > 1.0f) fx = 1.0f; if (fy < 0.0f) fy = 0.0f; if (fy > 1.0f) fy = 1.0f;
        a->drag_anchor_u = cur.u + fx * cur.uw; a->drag_anchor_v = cur.v + fy * cur.vh;
        SetCapture(h); return 0;
    }
    if (m == WM_MOUSEMOVE && a && a->dragging_preview && GetCapture() == h) {
        RECT r; GetClientRect(h, &r); if (r.right <= 0 || r.bottom <= 0) return 0;
        int mx = GET_X_LPARAM(l), my = GET_Y_LPARAM(l);
        int dx = mx - a->drag_start.x, dy = my - a->drag_start.y;
        if (a->drag_zoom_mode) {
            if (abs(dy) < 3 && a->active_zoom <= 1.001f) return 0;
            float next_zoom = a->drag_start_zoom * expf((float)(-dy) / 140.0f);
            if (next_zoom < 1.02f) next_zoom = 1.0f; if (next_zoom > 8.0f) next_zoom = 8.0f;
            canvas_zoom_anchored(a, h, next_zoom, a->drag_anchor_u, a->drag_anchor_v, a->drag_start.x, a->drag_start.y);
        } else {
            uint32_t sw, sh; canvas_source_size(a, &sw, &sh);
            unsigned framing = a->view && a->view->active ? a->active_framing : (unsigned)a->profile.framing;
            AwmComposition sc;
            if (awm_composition_zoom(sw, sh, (uint32_t)r.right, (uint32_t)r.bottom, framing, a->drag_start_zoom, a->drag_start_pan_x, a->drag_start_pan_y, &sc)) {
                float du = sc.width ? -((float)dx / (float)sc.width) * sc.uw : 0.0f;
                float dv = sc.height ? -((float)dy / (float)sc.height) * sc.vh : 0.0f;
                ui_set_zoom(a, a->drag_start_zoom, a->drag_start_pan_x + du, a->drag_start_pan_y + dv);
            }
        }
        return 0;
    }
    if ((m == WM_LBUTTONUP || m == WM_CAPTURECHANGED || m == WM_CANCELMODE) && a && a->dragging_preview) {
        a->dragging_preview = false; a->drag_zoom_mode = false;
        if (m != WM_CAPTURECHANGED && GetCapture() == h) ReleaseCapture();
        return 0;
    }
    if (m == WM_SETCURSOR && a) {
        if (a->dragging_preview) SetCursor(LoadCursorW(NULL, a->drag_zoom_mode ? IDC_SIZENS : IDC_SIZEALL));
        else if (a->active_zoom > 1.001f || (a->view && a->view->active ? a->active_framing : (unsigned)a->profile.framing) == FRAME_FILL) SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
        else SetCursor(LoadCursorW(NULL, IDC_HAND));
        return TRUE;
    }
    return DefWindowProcW(h, m, w, l);
}

static LRESULT CALLBACK main_proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    AppUI *a = (AppUI *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)l;
        a = (AppUI *)cs->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)a);
        return DefWindowProcW(h, msg, w, l);
    }
    if (!a) return DefWindowProcW(h, msg, w, l);

    if (msg == WM_CREATE) {
        a->window = h;
        if (!a->fixture_mode) a->dpi = GetDpiForWindow(h);
        if (!a->dpi) a->dpi = 96;
        awm_app_apply_icons(h, a->instance, a->dpi, &window_icons);
        a->tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                                     CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, h, NULL, a->instance, NULL);
        if (a->tooltip) SendMessageW(a->tooltip, TTM_SETMAXTIPWIDTH, 0, 420);
        fonts(a);
        ui_theme_update(a, a->theme_mode, true);

        ui_control(a, h, WC_TABCONTROLW, L"Pages", WS_TABSTOP, UI_TABS);
        const wchar_t *names[] = {L"Capture", L"Devices", L"Settings", L"Diagnostics"};
        for (int i = 0; i < 4; i++) {
            TCITEMW t = {0}; t.mask = TCIF_TEXT; t.pszText = (LPWSTR)names[i];
            TabCtrl_InsertItem(a->controls[UI_TABS], i, &t);
            a->pages[i] = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", names[i], WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, h, NULL, a->instance, NULL);
            SetWindowLongPtrW(a->pages[i], GWLP_USERDATA, (LONG_PTR)a);
        }
        ui_control(a, h, L"STATIC", L"Status", SS_LEFT | SS_NOTIFY, UI_STATUS);

        /* Capture-only Outputs strip container */
        HWND os = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"Outputs", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, h, (HMENU)(INT_PTR)UI_OUTPUT_STRIP, a->instance, NULL);
        SetWindowLongPtrW(os, GWLP_USERDATA, (LONG_PTR)a);
        a->controls[UI_OUTPUT_STRIP] = os;
        ui_button(a, os, L"Copy", UI_OUT_COPY_CAM, BTN_COMPACT);
        ui_button(a, os, L"Copy", UI_OUT_COPY_MIC, BTN_COMPACT);
        ui_control(a, os, L"BUTTON", L"Mute", BS_AUTOCHECKBOX | WS_TABSTOP, UI_OUT_MUTE);
        ui_button(a, os, L"Test input", UI_OUT_TEST, BTN_COMPACT);

        /* Persistent Bottom Action Band controls (up to 2 lines with full tooltip) */
        ui_control(a, h, L"STATIC", L"Choose an Android device.", SS_LEFT | SS_NOPREFIX, UI_NOTICE);
        ui_button(a, h, L"Details", UI_DETAILS_BTN, BTN_STANDARD);
        ui_show_mode(a->controls[UI_DETAILS_BTN], SW_HIDE);
        ui_button(a, h, L"Select device", UI_START, BTN_PRIMARY);

        capture_page_create(a);
        devices_page_create(a);
        settings_page_create(a);
        diagnostics_page_create(a);
        if (!a->fixture_mode) {
            a->manager = native_manager_create(h);
            a->renderer = preview_worker_create(a->canvas, h);
        }
        awm_wcopy(a->receiver_summary, 128, L"Not checked");
        ui_theme_update(a, a->theme_mode, true);
        status_update(a);
        ui_layout(a);
        if (!a->fixture_mode) SetTimer(h, 1, 100, NULL);
        return 0;
    }

    LRESULT themed;
    if (ui_theme_message(a, h, msg, w, l, &themed)) return themed;
    if (msg == WM_SETTINGCHANGE || msg == WM_THEMECHANGED || msg == WM_SYSCOLORCHANGE) { ui_theme_update(a, a->theme_mode, true); return 0; }
    if (msg == WM_ACTIVATE && LOWORD(w) == WA_INACTIVE) { HWND f = GetFocus(); if (f && IsChild(h, f)) a->last_focus = f; }
    if (msg == WM_SETFOCUS) { if (a->last_focus && IsWindowVisible(a->last_focus) && IsWindowEnabled(a->last_focus)) SetFocus(a->last_focus); else SetFocus(a->controls[UI_TABS]); return 0; }
    if (msg == WM_SIZE) { ui_layout(a); return 0; }
    if (msg == WM_DPICHANGED) {
        a->dpi = HIWORD(w);
        awm_app_apply_icons(h, a->instance, a->dpi, &window_icons);
        RECT *r = (RECT *)l;
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        fonts(a); ui_layout(a); return 0;
    }
    if (msg == WM_GETMINMAXINFO) {
        /* UI-G03: responsive floor at 800x540 DIP across all 4 pages */
        MINMAXINFO *v = (MINMAXINFO *)l;
        UINT dpi = a->dpi ? a->dpi : 96;
        RECT r = {0, 0, MulDiv(800, dpi, 96), MulDiv(540, dpi, 96)};
        AdjustWindowRectExForDpi(&r, (DWORD)GetWindowLongPtrW(h, GWL_STYLE), FALSE, 0, dpi);
        v->ptMinTrackSize.x = r.right - r.left;
        v->ptMinTrackSize.y = r.bottom - r.top;
        return 0;
    }
    if (msg == NATIVE_UPDATE || msg == PREVIEW_UPDATE) {
        if (a->manager && !a->closing && !a->fixture_mode) refresh_internal(a);
        return 0;
    }
    if (msg == WM_TIMER && !a->fixture_mode) {
        if (a->closing) {
            if (native_manager_closed(a->manager) && preview_worker_closed(a->renderer)) {
                native_manager_destroy(a->manager); a->manager = NULL;
                preview_worker_destroy(a->renderer); a->renderer = NULL;
                DestroyWindow(h);
            }
        } else if (a->manager) {
            if (native_manager_revision(a->manager) != a->view_revision) refresh_internal(a);
            if (a->view->active && a->profile.audio && a->controls[UI_AUDIO_METER]) InvalidateRect(a->controls[UI_AUDIO_METER], NULL, FALSE);
            /* Issue #8: continuous background mDNS discovery across BOTH Capture & Devices */
            if ((a->page == 0 || a->page == 1) && !a->view->active && !a->view->op_pair_connect && a->view->features.adb_mdns && GetTickCount64() - a->last_mdns_poll >= 5000) {
                a->last_mdns_poll = GetTickCount64();
                ui_send(a, N_MDNS_QUIET);
            }
            if (a->timing_trace_on) diagnostics_page_sample(a);
            if (a->qr_active) qr_popup_tick(a);
            if (a->rcv_running) receiver_dialog_tick(a);
        }
        return 0;
    }
    if (msg == WM_NOTIFY && !a->loading) {
        NMHDR *n = (NMHDR *)l;
        if (n->idFrom == UI_TABS && n->code == TCN_SELCHANGE) {
            ui_switch_page(a, TabCtrl_GetCurSel(a->controls[UI_TABS]));
            return 0;
        }
    }
    if (msg == WM_COMMAND && !a->loading && !a->closing) {
        int id = LOWORD(w), code = HIWORD(w);
        if (id == UI_DETAILS_BTN) { ui_switch_page(a, 3); return 0; }
        if (id == UI_OUT_COPY_CAM) { ui_copy(a, a->view->camera_name[0] ? a->view->camera_name : L"Android Webcam Camera (Windows Virtual Camera)"); ui_set_notice(a, L"Copied Windows camera name.", UI_TONE_NEUTRAL); return 0; }
        if (id == UI_OUT_COPY_MIC) {
            if (a->view->microphone_installed) { ui_copy(a, a->view->microphone_name); ui_set_notice(a, L"Copied phone microphone name.", UI_TONE_NEUTRAL); }
            else ui_switch_page(a, 2);
            return 0;
        }
        if (id == UI_OUT_MUTE) { ui_set_mute(a, SendMessageW(a->controls[UI_OUT_MUTE], BM_GETCHECK, 0, 0) == BST_CHECKED); return 0; }
        if (id == UI_OUT_TEST) { receiver_dialog_open(a); return 0; }
        if (id == UI_START) {
            if (a->view->active || a->view->phase == N_STARTING || a->view->phase == N_RECONNECTING) {
                a->probing = false; ui_send(a, N_STOP);
            } else if (a->probing || a->view->op_probe) {
                /* Issue #10: cancel non-capture probe cleanly via N_CANCEL_OP */
                a->probing = false; ui_send(a, N_CANCEL_OP);
            } else if (!a->selected.serial[0] || a->selected.state != DEV_AUTHORIZED) {
                if (a->page == 0) device_chooser_open(a);
                else ui_switch_page(a, 1);
            } else {
                a->active_framing = a->profile.framing;
                ui_send(a, N_START);
            }
            return 0;
        }
        if (capture_page_command(a, id, code) || devices_page_command(a, id, code) || settings_page_command(a, id, code) || diagnostics_page_command(a, id, code)) return 0;
    }
    if (msg == WM_CLOSE && !a->fixture_mode) {
        if (!a->closing) {
            a->closing = true;
            device_chooser_close(a); qr_popup_close(a); receiver_dialog_close(a);
            native_manager_begin_close(a->manager);
            preview_worker_close(a->renderer);
            ui_set(a->controls[UI_START], L"Closing…");
            ui_enable(a->controls[UI_START], FALSE);
        }
        return 0;
    }
    if (msg == WM_DESTROY && !a->fixture_mode) { KillTimer(h, 1); PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, msg, w, l);
}

static void register_ui_classes(HINSTANCE instance) {
    if (classes_registered) return;
    WNDCLASSW c = {0};
    c.hInstance = instance; c.hCursor = LoadCursorW(NULL, IDC_ARROW); c.hbrBackground = NULL;
    c.style = CS_HREDRAW | CS_VREDRAW;
    c.lpfnWndProc = pane_proc; c.lpszClassName = L"AWMCompactPane"; RegisterClassW(&c);
    c.lpfnWndProc = placeholder_proc; c.lpszClassName = L"AWMCompactPlaceholder"; RegisterClassW(&c);
    c.style = CS_DBLCLKS;
    c.lpfnWndProc = canvas_proc; c.lpszClassName = L"AWMCompactCanvas"; RegisterClassW(&c);
    c.style = CS_HREDRAW | CS_VREDRAW;
    c.lpfnWndProc = main_proc; c.lpszClassName = L"AWMCompactManager";
    c.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    RegisterClassW(&c);
    classes_registered = true;
}

static AppUI *alloc_app_ui(HINSTANCE instance, bool fixture) {
    AppUI *a = calloc(1, sizeof(*a)); if (!a) return NULL;
    a->view = calloc(1, sizeof(*a->view)); if (!a->view) { free(a); return NULL; }
    a->instance = instance; a->dpi = 96; a->fixture_mode = fixture;
    a->active_zoom = 1.0f; a->active_pan_x = 0.5f; a->active_pan_y = 0.5f;
    a->diag_split_pct = 62; a->diag_follow = true;
    a->hot_tab = -1; a->hot_status = -1;
    a->pin_target_phone = -1; a->chooser_pin_phone = -1;
    native_capture_default(&a->profile, CAPTURE_CAMERA, 0);
    return a;
}

AppUI *app_ui_create_fixture(HINSTANCE instance, int client_w, int client_h, unsigned dpi, unsigned theme_mode) {
    INITCOMMONCONTROLSEX cc = {sizeof(cc), ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&cc);
    register_ui_classes(instance);
    AppUI *a = alloc_app_ui(instance, true); if (!a) return NULL;
    ui = a;
    a->dpi = dpi ? dpi : 96;
    a->theme_mode = theme_mode;
    native_settings_defaults(&a->view->settings);
    a->view->settings.ui_theme = theme_mode;
    a->view->persisted_settings = a->view->settings;
    RECT r = {0, 0, MulDiv(client_w, (int)a->dpi, 96), MulDiv(client_h, (int)a->dpi, 96)};
    DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    AdjustWindowRectExForDpi(&r, style, FALSE, 0, a->dpi);
    HWND h = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactManager", L"WinDroid Capture", style,
                             40, 40, r.right - r.left, r.bottom - r.top, NULL, NULL, instance, a);
    if (!h) { free(a->view); free(a); return NULL; }
    /* Guarantee exact requested DIP client area regardless of host monitor non-client DPI */
    RECT wr, cr; GetWindowRect(h, &wr); GetClientRect(h, &cr);
    int fw = (wr.right - wr.left) - (cr.right - cr.left);
    int fh = (wr.bottom - wr.top) - (cr.bottom - cr.top);
    int want_w = MulDiv(client_w, (int)a->dpi, 96);
    int want_h = MulDiv(client_h, (int)a->dpi, 96);
    SetWindowPos(h, NULL, 40, 40, want_w + fw, want_h + fh, SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(h, SW_SHOWNOACTIVATE);
    UpdateWindow(h);
    return a;
}

void app_ui_refresh_fixture(AppUI *a) {
    if (!a) return;
    refresh_internal(a);
    ui_layout(a);
}

void app_ui_destroy_fixture(AppUI *a) {
    if (!a) return;
    device_chooser_close(a); qr_popup_close(a); receiver_dialog_close(a);
    if (a->window) DestroyWindow(a->window);
    awm_app_release_icons(&window_icons);
    if (a->font) DeleteObject(a->font); if (a->font_med) DeleteObject(a->font_med);
    if (a->heading) DeleteObject(a->heading); if (a->font_small) DeleteObject(a->font_small);
    if (a->font_title) DeleteObject(a->font_title); if (a->mono) DeleteObject(a->mono);
    if (a->bg_brush) DeleteObject(a->bg_brush); if (a->surface_brush) DeleteObject(a->surface_brush);
    if (a->surface_alt_brush) DeleteObject(a->surface_alt_brush); if (a->nav_brush) DeleteObject(a->nav_brush);
    if (ui == a) ui = NULL;
    free(a->view); free(a);
}

int app_ui_run(HINSTANCE instance, int show) {
    platform_init();
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX cc = {sizeof(cc), ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&cc);
    register_ui_classes(instance);
    ui = alloc_app_ui(instance, false); if (!ui) return 1;
    /* UI-G02: Fresh-launch default client size is 1120x720 DIP */
    UINT dpi = GetDpiForSystem();
    RECT r = {0, 0, MulDiv(1120, dpi, 96), MulDiv(720, dpi, 96)};
    AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
    HWND h = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactManager", L"WinDroid Capture", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, instance, ui);
    if (!h) { free(ui->view); free(ui); platform_shutdown(); return 1; }
    ui_show_mode(h, show); UpdateWindow(h);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_MOUSEWHEEL && ui->canvas && IsWindowVisible(ui->canvas) && !ui->closing) {
            POINT pt = {GET_X_LPARAM(m.lParam), GET_Y_LPARAM(m.lParam)};
            if (WindowFromPoint(pt) == ui->canvas) { SendMessageW(ui->canvas, WM_MOUSEWHEEL, m.wParam, m.lParam); continue; }
        }
        if (ui->receiver_dialog && IsDialogMessageW(ui->receiver_dialog, &m)) continue;
        if (ui->chooser_popup && IsDialogMessageW(ui->chooser_popup, &m)) continue;
        if (ui->qr_popup && IsDialogMessageW(ui->qr_popup, &m)) continue;
        if (!IsDialogMessageW(h, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    awm_app_release_icons(&window_icons);
    if (ui->font) DeleteObject(ui->font); if (ui->font_med) DeleteObject(ui->font_med);
    if (ui->heading) DeleteObject(ui->heading); if (ui->font_small) DeleteObject(ui->font_small);
    if (ui->font_title) DeleteObject(ui->font_title); if (ui->mono) DeleteObject(ui->mono);
    if (ui->bg_brush) DeleteObject(ui->bg_brush); if (ui->surface_brush) DeleteObject(ui->surface_brush);
    if (ui->surface_alt_brush) DeleteObject(ui->surface_alt_brush); if (ui->nav_brush) DeleteObject(ui->nav_brush);
    free(ui->view); free(ui); ui = NULL;
    platform_shutdown();
    return 0;
}
