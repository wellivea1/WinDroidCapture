#include "app_ui.h"
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Pair with QR popup matching 10_pair_qr_popover.png (298x447 DIP with 24x12 top pointer).
   Fails closed if BCryptGenRandom or QR encoding fails; renders QR into an explicitly wipeable
   32bpp DIBSection; repaints countdown only when displayed second changes; cancels pending
   QR pairing operations on dismiss/expiry and wipes all credentials/pixels via SecureZeroMemory. */

static bool qr_cls_registered;
static ULONGLONG g_last_qr_poll;

typedef struct QrPopupState {
    AppUI *a;
    HWND cancel_btn;
} QrPopupState;

static bool random_alnum_secure(char *dst, int len) {
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
    uint8_t bytes[64];
    if (len <= 0 || len > 63) return false;
    if (BCryptGenRandom(NULL, bytes, (ULONG)len, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        SecureZeroMemory(bytes, sizeof(bytes));
        return false;
    }
    for (int i = 0; i < len; i++) dst[i] = alphabet[bytes[i] % (sizeof(alphabet) - 1)];
    dst[len] = 0;
    SecureZeroMemory(bytes, sizeof(bytes));
    return true;
}

static void wipe_qr_dib(AppUI *a) {
    if (a->qr_dib_bits && a->qr_dib_bytes > 0) SecureZeroMemory(a->qr_dib_bits, a->qr_dib_bytes);
    if (a->qr_dib) { DeleteObject(a->qr_dib); a->qr_dib = NULL; }
    a->qr_dib_bits = NULL;
    a->qr_dib_bytes = 0;
}

static void build_qr_dib(AppUI *a) {
    wipe_qr_dib(a);
    int box_sz = ui_px(a, 208);
    if (box_sz < 64 || a->qr_code.size <= 0) return;

    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = box_sz;
    bi.bmiHeader.biHeight = -box_sz;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HDC sdc = GetDC(NULL);
    HBITMAP dib = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, sdc);
    if (!dib || !bits) { if (dib) DeleteObject(dib); return; }

    size_t total = (size_t)box_sz * (size_t)box_sz * 4;
    memset(bits, 0xFF, total); /* pure #FFFFFF white quiet zone */

    int n = a->qr_code.size;
    int cell = box_sz / (n + 8); /* >= 4-module quiet zone on every side */
    if (cell < 1) cell = 1;
    int grid_px = cell * n;
    int ox = (box_sz - grid_px) / 2;
    int oy = (box_sz - grid_px) / 2;
    uint32_t *px = (uint32_t *)bits;
    for (int my = 0; my < n; my++) {
        for (int mx = 0; mx < n; mx++) {
            if (!awm_qr_get_module(&a->qr_code, mx, my)) continue;
            int y0 = oy + my * cell, x0 = ox + mx * cell;
            for (int dy = 0; dy < cell; dy++) {
                uint32_t *row = px + (size_t)(y0 + dy) * (size_t)box_sz + (size_t)x0;
                for (int dx = 0; dx < cell; dx++) row[dx] = 0xFF000000u;
            }
        }
    }
    a->qr_dib = dib;
    a->qr_dib_bits = bits;
    a->qr_dib_bytes = total;
}

static void apply_qr_region(AppUI *a, HWND h, int w_px, int h_px) {
    int ptr_h = ui_px(a, 12), ptr_hw = ui_px(a, 12);
    int cx = w_px / 2;
    /* Expand right edge of triangle by +1px to compensate for GDI right-exclusive polygon fill
       so both left and right diagonal borders of the 24x12 pointer remain crisp and symmetric. */
    POINT pts[8] = {
        {0, ptr_h}, {cx - ptr_hw, ptr_h}, {cx, 0}, {cx + 1, 0}, {cx + ptr_hw + 1, ptr_h},
        {w_px, ptr_h}, {w_px, h_px}, {0, h_px}
    };
    HRGN rgn = CreatePolygonRgn(pts, 8, ALTERNATE);
    if (rgn) SetWindowRgn(h, rgn, TRUE);
}

static void paint_qr_popup(AppUI *a, HWND h, HDC dc) {
    RECT cr; GetClientRect(h, &cr);
    int ptr_h = ui_px(a, 12), ptr_hw = ui_px(a, 12);
    int cx = cr.right / 2;

    ui_fill_rect(dc, &cr, a->pal.surface);
    HPEN bp = CreatePen(PS_SOLID, 1, a->pal.control_border), op = SelectObject(dc, bp);
    POINT poly[8] = {
        {0, ptr_h}, {cx - ptr_hw, ptr_h}, {cx, 0}, {cx + ptr_hw, ptr_h},
        {cr.right - 1, ptr_h}, {cr.right - 1, cr.bottom - 1}, {0, cr.bottom - 1}, {0, ptr_h}
    };
    Polyline(dc, poly, 8);
    SelectObject(dc, op); DeleteObject(bp);

    /* Exact target vertical alignment (10_pair_qr_popover.png: pad=11, title y=22, card (45,131) 208x208) */
    int pad = ui_px(a, 11);
    RECT title_r = {pad, ui_px(a, 22), cr.right - pad, ui_px(a, 44)};
    ui_draw_text(dc, a->heading, title_r, L"Pair with QR", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    ui_draw_text(dc, a->font, (RECT){pad, ui_px(a, 55), cr.right - pad, ui_px(a, 75)}, L"On your phone, open Developer options →", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->font, (RECT){pad, ui_px(a, 80), cr.right - pad, ui_px(a, 100)}, L"Wireless debugging → Pair device with QR", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_text(dc, a->font, (RECT){pad, ui_px(a, 102), cr.right - pad, ui_px(a, 122)}, L"code.", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    /* Blit integer-scaled monochrome QR DIB centered at (45, 131) */
    int box_sz = ui_px(a, 208);
    int bx = (cr.right - box_sz) / 2;
    int by = ui_px(a, 131);
    if (a->qr_dib) {
        HDC qdc = CreateCompatibleDC(dc);
        HGDIOBJ ob = SelectObject(qdc, a->qr_dib);
        BitBlt(dc, bx, by, box_sz, box_sz, qdc, 0, 0, SRCCOPY);
        SelectObject(qdc, ob); DeleteDC(qdc);
    } else {
        RECT qr_box = {bx, by, bx + box_sz, by + box_sz};
        ui_fill_rect(dc, &qr_box, RGB(255, 255, 255));
    }

    /* Status text & countdown aligned cleanly to 10_pair_qr_popover.png */
    RECT st_r = {pad, ui_px(a, 346), cr.right - pad, ui_px(a, 368)};
    ui_draw_text(dc, a->font, st_r, a->qr_status_text[0] ? a->qr_status_text : L"Waiting for your phone...",
                 ui_tone_color(a, a->qr_status_tone), DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

    ULONGLONG now = GetTickCount64();
    int rem_sec = (a->qr_expires_at > now) ? (int)((a->qr_expires_at - now + 999) / 1000) : 0;
    if (a->fixture_mode) rem_sec = 120;
    wchar_t exp[64];
    swprintf(exp, 64, L"Expires in %02d:%02d", rem_sec / 60, rem_sec % 60);
    RECT ex_r = {pad, ui_px(a, 375), cr.right - pad, ui_px(a, 397)};
    ui_draw_text(dc, a->font, ex_r, exp, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
}

static LRESULT CALLBACK qr_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    QrPopupState *qs = (QrPopupState *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_NCCREATE) {
        qs = (QrPopupState *)((CREATESTRUCTW *)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)qs);
        return DefWindowProcW(h, m, w, l);
    }
    if (!qs) return DefWindowProcW(h, m, w, l);
    AppUI *a = qs->a;

    if (m == WM_CREATE) {
        /* Cancel button at (227, 406) 60x30 matching 10_pair_qr_popover.png */
        int bw = ui_px(a, 60), bh = ui_px(a, 30), pad = ui_px(a, 11);
        RECT cr; GetClientRect(h, &cr);
        qs->cancel_btn = CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
                                         cr.right - pad - bw, cr.bottom - pad - bh, bw, bh, h, (HMENU)951, a->instance, NULL);
        if (qs->cancel_btn) {
            SendMessageW(qs->cancel_btn, WM_SETFONT, (WPARAM)a->font, TRUE);
            ui_theme_attach(a, qs->cancel_btn, L"BUTTON", BS_OWNERDRAW);
        }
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
                paint_qr_popup(a, h, mem);
                BitBlt(out, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
                SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
            } else {
                if (mem) DeleteDC(mem);
                paint_qr_popup(a, h, out);
            }
        }
        if (m == WM_PAINT && !w) EndPaint(h, &ps);
        return 0;
    }
    if (m == WM_DRAWITEM) {
        DRAWITEMSTRUCT *di = (DRAWITEMSTRUCT *)l;
        bool pressed = (di->itemState & ODS_SELECTED) != 0;
        bool hot = (a->hot_ctrl == di->hwndItem);
        ui_fill_rect(di->hDC, &di->rcItem, pressed ? a->pal.pressed : hot ? a->pal.hover : a->pal.surface);
        ui_draw_border(a, di->hDC, di->rcItem, (di->itemState & ODS_FOCUS) ? a->pal.focus : a->pal.control_border);
        ui_draw_text(di->hDC, a->font, di->rcItem, L"Cancel", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
        return TRUE;
    }
    if (m == WM_COMMAND && (LOWORD(w) == 951 || LOWORD(w) == IDCANCEL)) { qr_popup_close(a); return 0; }
    if (m == WM_KEYDOWN && w == VK_ESCAPE) { qr_popup_close(a); return 0; }
    if (m == WM_ACTIVATE && LOWORD(w) == WA_INACTIVE && !a->fixture_mode) { qr_popup_close(a); return 0; }
    if (m == WM_NCDESTROY) { if (a->qr_popup == h) a->qr_popup = NULL; free(qs); }
    return DefWindowProcW(h, m, w, l);
}

void qr_popup_open(AppUI *a, HWND anchor) {
    if (!a) return;
    if (a->qr_popup) { qr_popup_close(a); return; }
    device_chooser_close(a);
    if (!qr_cls_registered) {
        WNDCLASSW c = {0}; c.hInstance = a->instance; c.hCursor = LoadCursorW(NULL, IDC_ARROW);
        c.lpfnWndProc = qr_proc; c.lpszClassName = L"AWMQrPairPopup"; RegisterClassW(&c);
        qr_cls_registered = true;
    }

    char rand_svc[16] = {0}, payload[256] = {0};
    if (a->fixture_mode) {
        awm_copy(a->qr_service, sizeof(a->qr_service), "studio-7A2F9C11B4");
        awm_copy(a->qr_password, sizeof(a->qr_password), "Kx9mP2vQ8nR4tL7W");
    } else {
        if (!random_alnum_secure(rand_svc, 10) || !random_alnum_secure(a->qr_password, 16)) {
            SecureZeroMemory(rand_svc, sizeof(rand_svc));
            ui_set_notice(a, L"Secure random generator unavailable; cannot start QR pairing.", UI_TONE_FAILURE);
            return;
        }
        snprintf(a->qr_service, sizeof(a->qr_service), "studio-%s", rand_svc);
    }
    snprintf(payload, sizeof(payload), "WIFI:T:ADB;S:%s;P:%s;;", a->qr_service, a->qr_password);
    bool enc_ok = awm_qr_encode_text(payload, &a->qr_code);
    SecureZeroMemory(payload, sizeof(payload));
    SecureZeroMemory(rand_svc, sizeof(rand_svc));
    if (!enc_ok) {
        qr_popup_close(a);
        ui_set_notice(a, L"QR code generation failed.", UI_TONE_FAILURE);
        return;
    }
    build_qr_dib(a);

    /* Isolate this QR session by monotonic ID so stale manager results can never bleed across sessions */
    a->qr_session_id = ++a->qr_next_session;
    a->qr_expires_at = GetTickCount64() + 120000ULL;
    a->qr_last_sec = 120;
    a->qr_active = true;
    a->qr_status_tone = UI_TONE_PENDING;
    awm_wcopy(a->qr_status_text, 256, L"Waiting for your phone...");
    g_last_qr_poll = 0;

    int pw = ui_px(a, 298), ph = ui_px(a, 447);
    RECT ar = {0};
    if (anchor && IsWindow(anchor)) GetWindowRect(anchor, &ar);
    else GetWindowRect(a->window, &ar);

    int x = (ar.left + ar.right) / 2 - pw / 2;
    int y = ar.bottom + ui_px(a, 2);
    HMONITOR mon = MonitorFromWindow(a->window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {0}; mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {
        if (x + pw > mi.rcWork.right - 8) x = mi.rcWork.right - pw - 8;
        if (x < mi.rcWork.left + 8) x = mi.rcWork.left + 8;
        if (y + ph > mi.rcWork.bottom - 8) y = ar.top - ph - ui_px(a, 4);
        if (y < mi.rcWork.top + 8) y = mi.rcWork.top + 8;
    }

    QrPopupState *qs = calloc(1, sizeof(*qs)); if (!qs) { qr_popup_close(a); return; }
    qs->a = a;
    HWND pop = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_CONTROLPARENT, L"AWMQrPairPopup", L"", WS_POPUP | WS_CLIPCHILDREN,
                               x, y, pw, ph, a->window, NULL, a->instance, qs);
    if (!pop) { free(qs); qr_popup_close(a); return; }
    a->qr_popup = pop;
    apply_qr_region(a, pop, pw, ph);
    ShowWindow(pop, a->fixture_mode ? SW_SHOWNOACTIVATE : SW_SHOW);
    UpdateWindow(pop);
}

void qr_popup_close(AppUI *a) {
    if (!a) return;
    bool was_active = a->qr_active;
    uint32_t sid = a->qr_session_id;
    a->qr_active = false;
    wipe_qr_dib(a);
    SecureZeroMemory(&a->qr_code, sizeof(a->qr_code));
    SecureZeroMemory(a->qr_service, sizeof(a->qr_service));
    SecureZeroMemory(a->qr_password, sizeof(a->qr_password));
    /* Unconditionally cancel both queued AND in-flight QR commands for this session */
    if (was_active && !a->fixture_mode && a->manager && sid) {
        native_manager_cancel_qr(a->manager, sid);
    }
    if (a->qr_popup) { HWND p = a->qr_popup; a->qr_popup = NULL; DestroyWindow(p); }
}

void qr_popup_tick(AppUI *a) {
    if (!a || !a->qr_active || !a->qr_popup) return;
    ULONGLONG now = GetTickCount64();
    if (now >= a->qr_expires_at) {
        ui_set_notice(a, L"QR pairing expired. Open Pair with QR to generate a new code.", UI_TONE_WARNING);
        qr_popup_close(a);
        return;
    }
    bool same_session = (a->view && a->view->qr_result_session == a->qr_session_id);
    if (same_session && a->view->qr_paired) {
        ui_set_notice(a, L"QR pairing completed. Connecting to wireless device…", UI_TONE_READY);
        qr_popup_close(a);
        return;
    }
    bool need_paint = false;
    int rem_sec = (int)((a->qr_expires_at - now + 999) / 1000);
    if (rem_sec != a->qr_last_sec) { a->qr_last_sec = rem_sec; need_paint = true; }

    if (same_session && a->view->qr_failed) {
        wchar_t next[256];
        utf8_to_wide(a->view->qr_status[0] ? a->view->qr_status : "Pairing failed. Try again.", next, 256);
        if (wcscmp(a->qr_status_text, next) != 0 || a->qr_status_tone != UI_TONE_FAILURE) {
            awm_wcopy(a->qr_status_text, 256, next);
            a->qr_status_tone = UI_TONE_FAILURE;
            need_paint = true;
        }
        if (need_paint) InvalidateRect(a->qr_popup, NULL, FALSE);
        return;
    }
    if (same_session && a->view->qr_status[0]) {
        wchar_t next[256]; utf8_to_wide(a->view->qr_status, next, 256);
        if (wcscmp(a->qr_status_text, next) != 0) { awm_wcopy(a->qr_status_text, 256, next); need_paint = true; }
    }
    if (!a->fixture_mode && a->manager && !a->view->op_pair_connect && now - g_last_qr_poll >= 2000) {
        g_last_qr_poll = now;
        NativeCommand *c = calloc(1, sizeof(*c));
        if (c) {
            c->action = N_QR_PAIR;
            c->qr_session = a->qr_session_id;
            utf8_to_wide(a->qr_service, c->address, 320);
            utf8_to_wide(a->qr_password, c->code, 64);
            native_manager_send(a->manager, c);
            SecureZeroMemory(c, sizeof(*c)); free(c);
        }
    }
    if (need_paint) InvalidateRect(a->qr_popup, NULL, FALSE);
}
