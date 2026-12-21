#include "app_ui.h"
#include <dwmapi.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Bounded Test input dialog matching 15_test_input_dialog.png (UI-G15).
   Exact client dimensions via AdjustWindowRectExForDpi: min(700, pw-32) x min(640, ph-48) DIP
   (700x640 at 1120x720, 700x492 at 800x540). 12 DIP outer padding, equal-height 171 DIP cards,
   10-row Local receiver evidence table at x=12 / 175 / 438 with 23 DIP pitch and body font,
   57 DIP persistent footer with 52x30 Close button, accurate parsing of tests/native_receiver.c
   PROBE_CAMERA & PROBE_MIC fields, and clean handle lifecycle via process_close(). */

static bool rcv_cls_registered;

typedef struct RcvDialogState {
    AppUI *a;
    HWND btn_cam, btn_mic, btn_cancel, btn_close;
    int content_h;
} RcvDialogState;

static void reset_evidence(ReceiverEvidence *e) {
    memset(e, 0, sizeof(*e));
    awm_wcopy(e->endpoint_opened, 48, L"Not requested");
    awm_wcopy(e->format_negotiated, 64, L"Not requested");
    awm_wcopy(e->buffers_received, 48, L"Not requested");
    awm_wcopy(e->stopped_slate, 48, L"Not requested");
    awm_wcopy(e->live_video, 48, L"Not requested");
    awm_wcopy(e->pcm_verified, 48, L"Not requested");
    awm_wcopy(e->muted_silence, 48, L"Not requested");
    awm_wcopy(e->stopped_silence, 48, L"Not requested");
    awm_wcopy(e->buffer_count, 48, L"Not requested");
    awm_wcopy(e->duration_us, 48, L"Not requested");
}

static void init_evidence(ReceiverEvidence *e) {
    if (!e->ran && !e->endpoint_opened[0]) reset_evidence(e);
}

static void recompute_receiver_summary(AppUI *a) {
    if (!a->rcv_cam.ran && !a->rcv_mic.ran) {
        awm_wcopy(a->receiver_summary, 128, L"Not checked");
    } else if ((a->rcv_cam.ran && !a->rcv_cam.ok) || (a->rcv_mic.ran && !a->rcv_mic.ok)) {
        /* Never hide a failed tested endpoint behind another endpoint's success */
        awm_wcopy(a->receiver_summary, 128, L"Failed");
    } else {
        awm_wcopy(a->receiver_summary, 128, L"Verified locally");
    }
    if (a->controls[UI_OUTPUT_STRIP]) InvalidateRect(a->controls[UI_OUTPUT_STRIP], NULL, FALSE);
}

/* Parse exact key=value fields emitted by tests/native_receiver.c:
   PROBE_CAMERA opened=<0|1> hr=<hex> width=<W> height=<H> buffers=<N> changed=<0|1> duration_us=<US>
   PROBE_MIC    opened=<0|1> ticks=<N> active=<N> silent=<N> peak=<F> duration_us=<US> */
static void parse_probe_output(AppUI *a, bool cam, const char *text, DWORD exit_code) {
    ReceiverEvidence *e = cam ? &a->rcv_cam : &a->rcv_mic;
    reset_evidence(e);
    e->ran = true;

    const char *tag = cam ? "PROBE_CAMERA " : "PROBE_MIC ";
    const char *line = strstr(text, tag);
    if (!line) {
        e->ok = false;
        awm_wcopy(e->endpoint_opened, 48, L"No probe output");
        awm_wcopy(e->format_negotiated, 64, L"Not measured");
        awm_wcopy(e->buffers_received, 48, L"Not measured");
        awm_wcopy(e->buffer_count, 48, L"Not measured");
        awm_wcopy(e->duration_us, 48, L"Not measured");
        recompute_receiver_summary(a);
        return;
    }

    int opened = 0, width = 0, height = 0, buffers = 0, changed = 0, rate = 0, ch = 0, bits = 0, is_float = 0, active = 0;
    unsigned long long packets = 0, duration_us = 0;
    const char *p = line + strlen(tag);
    while (*p && *p != '\r' && *p != '\n') {
        while (*p == ' ') p++;
        char k[32] = {0}, v[64] = {0};
        int ki = 0, vi = 0;
        while (*p && *p != '=' && *p != ' ' && *p != '\r' && *p != '\n' && ki < 31) k[ki++] = *p++;
        if (*p == '=') { p++; while (*p && *p != ' ' && *p != '\r' && *p != '\n' && vi < 63) v[vi++] = *p++; }
        if (!strcmp(k, "opened")) opened = atoi(v);
        else if (!strcmp(k, "width")) width = atoi(v);
        else if (!strcmp(k, "height")) height = atoi(v);
        else if (!strcmp(k, "buffers")) buffers = atoi(v);
        else if (!strcmp(k, "changed")) changed = atoi(v);
        else if (!strcmp(k, "rate")) rate = atoi(v);
        else if (!strcmp(k, "ch")) ch = atoi(v);
        else if (!strcmp(k, "bits")) bits = atoi(v);
        else if (!strcmp(k, "float")) is_float = atoi(v);
        else if (!strcmp(k, "packets")) packets = strtoull(v, NULL, 10);
        else if (!strcmp(k, "active")) active = atoi(v);
        else if (!strcmp(k, "duration_us")) duration_us = strtoull(v, NULL, 10);
    }

    awm_wcopy(e->endpoint_opened, 48, opened ? L"Yes" : L"No");
    swprintf(e->duration_us, 48, L"%llu", duration_us);

    if (cam) {
        e->ok = (exit_code == 0 && opened && buffers > 0);
        if (width > 0 && height > 0) swprintf(e->format_negotiated, 64, L"%d × %d NV12", width, height);
        else awm_wcopy(e->format_negotiated, 64, opened ? L"Negotiated" : L"Not negotiated");
        awm_wcopy(e->buffers_received, 48, buffers > 0 ? L"Yes" : L"No");
        /* A single point-in-time probe cannot prove stopped-slate vs stationary live video */
        awm_wcopy(e->stopped_slate, 48, L"Not measured");
        awm_wcopy(e->live_video, 48, changed > 0 ? L"Yes" : L"Not observed");
        awm_wcopy(e->pcm_verified, 48, L"Not applicable");
        awm_wcopy(e->muted_silence, 48, L"Not applicable");
        awm_wcopy(e->stopped_silence, 48, L"Not applicable");
        swprintf(e->buffer_count, 48, L"%d", buffers);
    } else {
        e->ok = (exit_code == 0 && opened && packets > 0 && rate > 0 && ch > 0 && bits > 0);
        if (opened && rate > 0 && ch > 0 && bits > 0) {
            if (rate % 1000 == 0) swprintf(e->format_negotiated, 64, L"%d kHz · %d ch · %d-bit %s", rate / 1000, ch, bits, is_float ? L"float" : L"PCM");
            else swprintf(e->format_negotiated, 64, L"%.1f kHz · %d ch · %d-bit %s", rate / 1000.0, ch, bits, is_float ? L"float" : L"PCM");
        } else {
            awm_wcopy(e->format_negotiated, 64, opened ? L"WASAPI mix format" : L"Not negotiated");
        }
        awm_wcopy(e->buffers_received, 48, packets > 0 ? L"Yes" : L"No");
        awm_wcopy(e->stopped_slate, 48, L"Not applicable");
        awm_wcopy(e->live_video, 48, L"Not applicable");
        awm_wcopy(e->pcm_verified, 48, (packets > 0 && active > 0) ? L"Yes" : L"Not observed");
        /* Single point-in-time probe does not test muted/stopped state transitions */
        awm_wcopy(e->muted_silence, 48, L"Not measured");
        awm_wcopy(e->stopped_silence, 48, L"Not measured");
        swprintf(e->buffer_count, 48, L"%llu", packets);
    }
    recompute_receiver_summary(a);
}

static void start_local_probe(AppUI *a, bool cam) {
    if (a->rcv_running || a->fixture_mode) return;
    ReceiverEvidence *e = cam ? &a->rcv_cam : &a->rcv_mic;
    reset_evidence(e);

    wchar_t exe[AWM_PATH] = L"";
    GetModuleFileNameW(NULL, exe, AWM_PATH);
    PathRemoveFileSpecW(exe);
    PathAppendW(exe, L"awm-native-receiver.exe");
    if (!path_is_file(exe)) {
        e->ran = true; e->ok = false;
        awm_wcopy(e->endpoint_opened, 48, L"Test binary missing");
        recompute_receiver_summary(a);
        if (a->receiver_dialog) InvalidateRect(a->receiver_dialog, NULL, FALSE);
        return;
    }
    Arguments args = {0};
    args_add(&args, exe);
    args_add(&args, cam ? L"--probe-camera" : L"--probe-mic");
    char err[256] = {0};
    a->rcv_output[0] = 0;
    if (process_start(&a->rcv_proc, &args, NULL, NULL, true, err, sizeof(err))) {
        a->rcv_running = true;
        a->rcv_testing_cam = cam;
    } else {
        e->ran = true; e->ok = false;
        utf8_to_wide(err[0] ? err : "Failed to launch local test client", e->endpoint_opened, 48);
        recompute_receiver_summary(a);
    }
    if (a->receiver_dialog) InvalidateRect(a->receiver_dialog, NULL, FALSE);
}

static void layout_rcv_controls(RcvDialogState *rs, HWND h) {
    AppUI *a = rs->a;
    RECT cr; GetClientRect(h, &cr);
    int w = ui_dip(a, cr.right), h_dip = ui_dip(a, cr.bottom);
    int pad = 12, card_gap = 12;
    int card_w = (w - 2 * pad - card_gap) / 2;
    int card_y = 84 - a->rcv_scroll;
    int card_h = 171;
    int foot_h = 57;
    int body_b = h_dip - foot_h;
    rs->content_h = 582;

    bool cam_vis = (card_y + card_h - 43 >= 0) && (card_y + card_h - 13 <= body_b);
    if (rs->btn_cam) {
        ShowWindow(rs->btn_cam, cam_vis ? SW_SHOW : SW_HIDE);
        EnableWindow(rs->btn_cam, !a->rcv_running);
        MoveWindow(rs->btn_cam, ui_px(a, pad + 13), ui_px(a, card_y + card_h - 43), ui_px(a, card_w - 26), ui_px(a, 30), TRUE);
    }
    if (rs->btn_mic) {
        ShowWindow(rs->btn_mic, cam_vis ? SW_SHOW : SW_HIDE);
        EnableWindow(rs->btn_mic, !a->rcv_running);
        MoveWindow(rs->btn_mic, ui_px(a, pad + card_w + card_gap + 13), ui_px(a, card_y + card_h - 43), ui_px(a, card_w - 26), ui_px(a, 30), TRUE);
    }

    int foot_y = h_dip - foot_h;
    if (rs->btn_close) MoveWindow(rs->btn_close, ui_px(a, w - pad - 52), ui_px(a, foot_y + 14), ui_px(a, 52), ui_px(a, 30), TRUE);
    if (rs->btn_cancel) {
        ShowWindow(rs->btn_cancel, a->rcv_running ? SW_SHOW : SW_HIDE);
        MoveWindow(rs->btn_cancel, ui_px(a, w - pad - 52 - 8 - 96), ui_px(a, foot_y + 14), ui_px(a, 96), ui_px(a, 30), TRUE);
    }
}

static void paint_rcv_dialog(AppUI *a, HWND h, HDC dc) {
    RECT cr; GetClientRect(h, &cr);
    ui_fill_rect(dc, &cr, a->pal.bg);

    int pad = ui_px(a, 12);
    int foot_h = ui_px(a, 57);
    int body_b = cr.bottom - foot_h;

    int save = SaveDC(dc);
    IntersectClipRect(dc, 0, 0, cr.right, body_b);

    int sy = -ui_px(a, a->rcv_scroll);
    ui_draw_text(dc, a->font_title, (RECT){pad, sy + ui_px(a, 14), cr.right - pad, sy + ui_px(a, 36)}, L"Test input", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->font, (RECT){pad, sy + ui_px(a, 42), cr.right - pad, sy + ui_px(a, 78)},
                 L"The local test client opens only the selected WinDroid Windows output. Camera and microphone tests run independently.",
                 a->pal.muted, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

    /* Two equal-height side-by-side bordered cards (y=84, h=171 matching 15_test_input_dialog.png) */
    int gap = ui_px(a, 12);
    int card_w = (cr.right - 2 * pad - gap) / 2;
    int card_y = sy + ui_px(a, 84);
    int card_h = ui_px(a, 171);
    RECT c_cam = {pad, card_y, pad + card_w, card_y + card_h};
    RECT c_mic = {pad + card_w + gap, card_y, pad + 2 * card_w + gap, card_y + card_h};

    struct {
        RECT r; const wchar_t *title, *sub, *avail; const ReceiverEvidence *ev; bool testing;
    } cards[2] = {
        { c_cam, L"WinDroid Camera", L"Media Foundation · Virtual Camera",
          (a->view && a->view->camera_registered) ? L"Available · Enumerated" : L"Not registered",
          &a->rcv_cam, a->rcv_running && a->rcv_testing_cam },
        { c_mic, L"WinDroid Microphone", L"WaveRT · Virtual Microphone",
          (a->view && a->view->microphone_installed) ? L"Available · WaveRT" : L"Not installed · Unsigned driver",
          &a->rcv_mic, a->rcv_running && !a->rcv_testing_cam }
    };

    for (int i = 0; i < 2; i++) {
        RECT r = cards[i].r;
        ui_fill_rect(dc, &r, a->pal.surface);
        ui_draw_border(a, dc, r, a->pal.border);
        int x = r.left + ui_px(a, 13), rgt = r.right - ui_px(a, 13);
        ui_draw_text(dc, a->heading, (RECT){x, r.top + ui_px(a, 13), rgt, r.top + ui_px(a, 33)}, cards[i].title, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        ui_draw_text(dc, a->font, (RECT){x, r.top + ui_px(a, 35), rgt, r.top + ui_px(a, 55)}, cards[i].sub, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        ui_draw_text(dc, a->font, (RECT){x, r.top + ui_px(a, 57), rgt, r.top + ui_px(a, 77)}, cards[i].avail, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

        const wchar_t *res_h = cards[i].testing ? L"Testing…" : !cards[i].ev->ran ? L"Not checked" : cards[i].ev->ok ? L"Verified locally" : L"Failed";
        COLORREF res_c = cards[i].testing ? a->pal.info : !cards[i].ev->ran ? a->pal.muted : cards[i].ev->ok ? a->pal.success : a->pal.error;
        ui_draw_text(dc, a->heading, (RECT){x, r.top + ui_px(a, 79), rgt, r.top + ui_px(a, 99)}, res_h, res_c, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

        const wchar_t *res_d = cards[i].testing ? L"Opening Windows output…" : !cards[i].ev->ran ? L"Not requested" : cards[i].ev->format_negotiated;
        ui_draw_text(dc, a->font, (RECT){x, r.top + ui_px(a, 100), rgt, r.top + ui_px(a, 120)}, res_d, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    int div_y = card_y + card_h + ui_px(a, 8);
    ui_draw_rule(dc, pad, div_y, cr.right - pad, a->pal.border, false);

    /* 10-row Local receiver evidence table (x=12, 175, 438, 23 DIP pitch, regular body font) */
    int ty = div_y + ui_px(a, 9);
    int col0 = pad, col1 = ui_px(a, 175), col2 = ui_px(a, 438);
    int row_h = ui_px(a, 23);
    ui_draw_text(dc, a->heading, (RECT){col0, ty, col1 - ui_px(a, 8), ty + row_h}, L"Local receiver evidence", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->heading, (RECT){col1, ty, col2 - ui_px(a, 8), ty + row_h}, L"Camera", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->heading, (RECT){col2, ty, cr.right - pad, ty + row_h}, L"Microphone", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ty += row_h + ui_px(a, 2);

    struct { const wchar_t *k, *cam, *mic; } rows[10] = {
        {L"Endpoint opened",          a->rcv_cam.endpoint_opened,   a->rcv_mic.endpoint_opened},
        {L"Format negotiated",        a->rcv_cam.format_negotiated, a->rcv_mic.format_negotiated},
        {L"Buffers received",         a->rcv_cam.buffers_received,  a->rcv_mic.buffers_received},
        {L"Stopped slate verified",   a->rcv_cam.stopped_slate,     a->rcv_mic.stopped_slate},
        {L"Live video verified",      a->rcv_cam.live_video,        a->rcv_mic.live_video},
        {L"PCM verified",             a->rcv_cam.pcm_verified,      a->rcv_mic.pcm_verified},
        {L"Muted silence verified",   a->rcv_cam.muted_silence,     a->rcv_mic.muted_silence},
        {L"Stopped silence verified", a->rcv_cam.stopped_silence,   a->rcv_mic.stopped_silence},
        {L"Buffer count",             a->rcv_cam.buffer_count,      a->rcv_mic.buffer_count},
        {L"Duration (µs)",            a->rcv_cam.duration_us,       a->rcv_mic.duration_us}
    };
    for (int i = 0; i < 10; i++) {
        ui_draw_text(dc, a->font, (RECT){col0, ty, col1 - ui_px(a, 8), ty + row_h}, rows[i].k, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        ui_draw_text(dc, a->font, (RECT){col1, ty, col2 - ui_px(a, 8), ty + row_h}, rows[i].cam, a->rcv_cam.ran ? a->pal.text : a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        ui_draw_text(dc, a->font, (RECT){col2, ty, cr.right - pad, ty + row_h}, rows[i].mic, a->rcv_mic.ran ? a->pal.text : a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        ty += row_h;
    }

    /* Honesty scope disclaimer with 12 DIP breathing room above footer */
    ui_draw_text(dc, a->font, (RECT){pad, ty + ui_px(a, 10), cr.right - pad, ty + ui_px(a, 46)},
                 L"Successful local reception confirms publication through Windows Media Foundation / WASAPI. Browser and conferencing application permissions and device selections remain unknown.",
                 a->pal.muted, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

    RestoreDC(dc, save);

    /* Persistent 57 DIP bottom footer matching 15_test_input_dialog.png */
    RECT frect = {0, body_b, cr.right, cr.bottom};
    ui_fill_rect(dc, &frect, a->pal.bg);
    ui_draw_rule(dc, 0, body_b, cr.right, a->pal.border, false);
    ui_draw_text(dc, a->font, (RECT){pad, body_b, cr.right - ui_px(a, 176), cr.bottom},
                 L"Receiving application · Local test client", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
}

static LRESULT CALLBACK rcv_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    RcvDialogState *rs = (RcvDialogState *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_NCCREATE) {
        rs = (RcvDialogState *)((CREATESTRUCTW *)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)rs);
        return DefWindowProcW(h, m, w, l);
    }
    if (!rs) return DefWindowProcW(h, m, w, l);
    AppUI *a = rs->a;

    if (m == WM_CREATE) {
        rs->btn_cam = CreateWindowExW(0, L"BUTTON", L"Test camera", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP, 0, 0, 1, 1, h, (HMENU)UI_RCV_TEST_CAM, a->instance, NULL);
        rs->btn_mic = CreateWindowExW(0, L"BUTTON", L"Test microphone", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP, 0, 0, 1, 1, h, (HMENU)UI_RCV_TEST_MIC, a->instance, NULL);
        rs->btn_cancel = CreateWindowExW(0, L"BUTTON", L"Cancel test", WS_CHILD | BS_OWNERDRAW | WS_TABSTOP, 0, 0, 1, 1, h, (HMENU)UI_RCV_CANCEL, a->instance, NULL);
        rs->btn_close = CreateWindowExW(0, L"BUTTON", L"Close", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP, 0, 0, 1, 1, h, (HMENU)UI_RCV_CLOSE, a->instance, NULL);
        HWND btns[] = {rs->btn_cam, rs->btn_mic, rs->btn_cancel, rs->btn_close};
        for (int i = 0; i < 4; i++) {
            if (btns[i]) {
                SendMessageW(btns[i], WM_SETFONT, (WPARAM)a->font, TRUE);
                ui_theme_attach(a, btns[i], L"BUTTON", BS_OWNERDRAW);
            }
        }
        BOOL cap = a->dark;
        DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &cap, sizeof(cap));
        layout_rcv_controls(rs, h);
        if (!a->fixture_mode && rs->btn_cam) SetFocus(rs->btn_cam);
        return 0;
    }
    if (m == WM_SIZE) { layout_rcv_controls(rs, h); InvalidateRect(h, NULL, FALSE); return 0; }
    if (m == WM_DPICHANGED) {
        RECT *nr = (RECT *)l;
        SetWindowPos(h, NULL, nr->left, nr->top, nr->right - nr->left, nr->bottom - nr->top, SWP_NOZORDER | SWP_NOACTIVATE);
        layout_rcv_controls(rs, h);
        InvalidateRect(h, NULL, TRUE);
        return 0;
    }
    if (m == WM_MOUSEWHEEL) {
        RECT cr; GetClientRect(h, &cr);
        int max_s = rs->content_h - (ui_dip(a, cr.bottom) - 57);
        if (max_s < 0) max_s = 0;
        a->rcv_scroll -= (GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA) * 36;
        if (a->rcv_scroll < 0) a->rcv_scroll = 0;
        if (a->rcv_scroll > max_s) a->rcv_scroll = max_s;
        layout_rcv_controls(rs, h);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        PAINTSTRUCT ps; HDC out = (m == WM_PAINT && !w) ? BeginPaint(h, &ps) : (HDC)w;
        if (out) {
            RECT r; GetClientRect(h, &r);
            HDC mem = CreateCompatibleDC(out);
            HBITMAP bmp = mem ? CreateCompatibleBitmap(out, r.right > 0 ? r.right : 1, r.bottom > 0 ? r.bottom : 1) : NULL;
            if (mem && bmp) {
                HGDIOBJ old = SelectObject(mem, bmp);
                paint_rcv_dialog(a, h, mem);
                BitBlt(out, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
                SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
            } else {
                if (mem) DeleteDC(mem);
                paint_rcv_dialog(a, h, out);
            }
        }
        if (m == WM_PAINT && !w) EndPaint(h, &ps);
        return 0;
    }
    if (m == WM_DRAWITEM) {
        DRAWITEMSTRUCT *di = (DRAWITEMSTRUCT *)l;
        bool disabled = (di->itemState & ODS_DISABLED) != 0;
        bool pressed = (di->itemState & ODS_SELECTED) != 0;
        bool hot = (a->hot_ctrl == di->hwndItem);
        bool focused = (di->itemState & ODS_FOCUS) && !(di->itemState & ODS_NOFOCUSRECT);
        ui_fill_rect(di->hDC, &di->rcItem, disabled ? a->pal.bg : pressed ? a->pal.pressed : hot ? a->pal.hover : a->pal.surface);
        ui_draw_border(a, di->hDC, di->rcItem, focused ? a->pal.focus : disabled ? a->pal.border : a->pal.control_border);
        wchar_t t[64] = L""; GetWindowTextW(di->hwndItem, t, 64);
        ui_draw_text(di->hDC, a->font, di->rcItem, t, disabled ? a->pal.muted : a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
        return TRUE;
    }
    if (m == WM_COMMAND) {
        int id = LOWORD(w);
        if (id == UI_RCV_CLOSE || id == IDCANCEL) { receiver_dialog_close(a); return 0; }
        if (id == UI_RCV_CANCEL && a->rcv_running) {
            process_stop(&a->rcv_proc);
            process_close(&a->rcv_proc);
            a->rcv_running = false;
            recompute_receiver_summary(a);
            layout_rcv_controls(rs, h);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (id == UI_RCV_TEST_CAM) { start_local_probe(a, true); layout_rcv_controls(rs, h); return 0; }
        if (id == UI_RCV_TEST_MIC) { start_local_probe(a, false); layout_rcv_controls(rs, h); return 0; }
    }
    if (m == WM_KEYDOWN) {
        if (w == VK_ESCAPE) { receiver_dialog_close(a); return 0; }
        if (w == VK_NEXT || w == VK_PRIOR) {
            RECT cr; GetClientRect(h, &cr);
            int max_s = rs->content_h - (ui_dip(a, cr.bottom) - 57); if (max_s < 0) max_s = 0;
            a->rcv_scroll += (w == VK_NEXT ? 120 : -120);
            if (a->rcv_scroll < 0) a->rcv_scroll = 0; if (a->rcv_scroll > max_s) a->rcv_scroll = max_s;
            layout_rcv_controls(rs, h); InvalidateRect(h, NULL, FALSE);
            return 0;
        }
    }
    if (m == WM_CLOSE) { receiver_dialog_close(a); return 0; }
    if (m == WM_NCDESTROY) { if (a->receiver_dialog == h) a->receiver_dialog = NULL; free(rs); }
    return DefWindowProcW(h, m, w, l);
}

void receiver_dialog_open(AppUI *a) {
    if (!a) return;
    if (a->receiver_dialog) { SetForegroundWindow(a->receiver_dialog); return; }
    device_chooser_close(a); qr_popup_close(a);
    init_evidence(&a->rcv_cam);
    init_evidence(&a->rcv_mic);
    a->rcv_scroll = 0;

    if (!rcv_cls_registered) {
        WNDCLASSW c = {0}; c.hInstance = a->instance; c.hCursor = LoadCursorW(NULL, IDC_ARROW);
        c.lpfnWndProc = rcv_proc; c.lpszClassName = L"AWMReceiverDialog"; RegisterClassW(&c);
        rcv_cls_registered = true;
    }

    /* UI-G15: exact client size 700x640 DIP (clamped inside parent window bounds at 800x540 -> 700x492) */
    RECT pr_client; GetClientRect(a->window, &pr_client);
    int pw_dip = ui_dip(a, pr_client.right), ph_dip = ui_dip(a, pr_client.bottom);
    int dw_dip = pw_dip - 32; if (dw_dip > 700) dw_dip = 700; if (dw_dip < 480) dw_dip = 480;
    int dh_dip = ph_dip - 48; if (dh_dip > 640) dh_dip = 640; if (dh_dip < 360) dh_dip = 360;

    DWORD style = WS_POPUP | WS_BORDER | WS_CLIPCHILDREN;
    DWORD ex_style = WS_EX_CONTROLPARENT | WS_EX_DLGMODALFRAME;
    RECT adj = {0, 0, ui_px(a, dw_dip), ui_px(a, dh_dip)};
    AdjustWindowRectExForDpi(&adj, style, FALSE, ex_style, a->dpi ? a->dpi : 96);
    int out_w = adj.right - adj.left, out_h = adj.bottom - adj.top;

    POINT origin = {0, 0}; ClientToScreen(a->window, &origin);
    int x = origin.x + (pr_client.right - out_w) / 2;
    int y = origin.y + (pr_client.bottom - out_h) / 2;

    RcvDialogState *rs = calloc(1, sizeof(*rs)); if (!rs) return;
    rs->a = a;
    HWND dlg = CreateWindowExW(ex_style, L"AWMReceiverDialog", L"Test input", style,
                               x, y, out_w, out_h, a->window, NULL, a->instance, rs);
    if (!dlg) { free(rs); return; }
    a->receiver_dialog = dlg;
    ShowWindow(dlg, a->fixture_mode ? SW_SHOWNOACTIVATE : SW_SHOW);
    UpdateWindow(dlg);
}

void receiver_dialog_close(AppUI *a) {
    if (!a) return;
    if (a->rcv_running) {
        process_stop(&a->rcv_proc);
        process_close(&a->rcv_proc);
        a->rcv_running = false;
        recompute_receiver_summary(a);
    }
    if (a->receiver_dialog) { HWND d = a->receiver_dialog; a->receiver_dialog = NULL; DestroyWindow(d); }
}

void receiver_dialog_tick(AppUI *a) {
    if (!a || !a->rcv_running) return;
    char chunk[1024];
    while (process_read(&a->rcv_proc, chunk, sizeof(chunk))) {
        size_t n = strlen(a->rcv_output);
        if (n + 1 < sizeof(a->rcv_output)) awm_copy(a->rcv_output + n, sizeof(a->rcv_output) - n, chunk);
    }
    if (!process_alive(&a->rcv_proc)) {
        DWORD code = a->rcv_proc.exit_code;
        process_close(&a->rcv_proc);
        a->rcv_running = false;
        parse_probe_output(a, a->rcv_testing_cam, a->rcv_output, code);
        if (a->receiver_dialog) {
            RcvDialogState *rs = (RcvDialogState *)GetWindowLongPtrW(a->receiver_dialog, GWLP_USERDATA);
            if (rs) layout_rcv_controls(rs, a->receiver_dialog);
            InvalidateRect(a->receiver_dialog, NULL, FALSE);
        }
    }
}
