#include "app_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windowsx.h>

/* Unified Capture Device Chooser popup matching 07_device_chooser_popover.png (442x397 DIP).
   Single unified ChooserLayout shared across sizing, painting, hit-testing, scrolling, and child
   HWND positioning; 12-DIP centered top triangular pointer via SetWindowRgn; handles WM_PRINT +
   WM_PRINTCLIENT + WM_PAINT cleanly; enforces monitor work-area bounds, authorized-device checks,
   6-digit PIN validation, and bounded vertical scrolling above a persistent footer. */

enum {
    CH_HIT_NONE = 0,
    CH_HIT_DEV,
    CH_HIT_REFRESH,
    CH_HIT_QR,
    CH_HIT_WL_ACTION,
    CH_HIT_MANUAL_TOGGLE,
    CH_HIT_OPEN_DEVICES
};

typedef struct ChooserHit {
    int kind, index;
    RECT rect;
    bool enabled;
} ChooserHit;

typedef struct ChooserLayout {
    int ptr_h;      /* 12 DIP pointer */
    int w_dip;      /* 442 DIP */
    int h_dip;      /* bounded height */
    int body_top;   /* y where scrollable body starts (ptr_h + 1) */
    int body_h;     /* visible scroll viewport height */
    int content_h;  /* total scrollable body content height */
    int foot_y;     /* fixed footer start */
    int foot_h;     /* 48 DIP footer */
    int pad;        /* 12 DIP */
    int conn_y;
    int wl_hdr_y;
    int wl_rows_y;
    int pin_y;
    bool show_pin;
    int man_toggle_y;
    int man_fields_y;
} ChooserLayout;

typedef struct ChooserState {
    AppUI *a;
    ChooserLayout lay;
    ChooserHit hits[64];
    int hit_count, hot_hit, pressed_hit;
    HWND pin_edit, pin_ok, manual_addr, manual_connect;
    wchar_t inline_err[128];
} ChooserState;

static bool chooser_cls_registered;

static void add_hit(ChooserState *cs, int kind, int index, RECT r, bool enabled) {
    if (cs->hit_count < 64) cs->hits[cs->hit_count++] = (ChooserHit){kind, index, r, enabled};
}

static bool is_pin_target(const AppUI *a, const MdnsPhone *ph) {
    return a->chooser_pin_id[0] && ph->pair_address[0] && !strcmp(a->chooser_pin_id, ph->pair_address);
}

static void compute_chooser_layout(ChooserState *cs) {
    AppUI *a = cs->a;
    ChooserLayout *L = &cs->lay;
    memset(L, 0, sizeof(*L));
    L->ptr_h = 12;
    L->w_dip = 442;
    L->pad = 12;
    L->foot_h = 52;
    L->body_top = L->ptr_h + 1;

    int y = 14; /* inside scrollable body (exact 442x397 match to 07_device_chooser_popover.png) */
    if (a->view->devices.count > 0) {
        L->conn_y = y;
        y += 28 + a->view->devices.count * 40 + 14; /* header + rows + divider space */
    }
    L->wl_hdr_y = y;
    y += 42; /* Nearby wireless phones header (30 btn + 12 gap) */
    L->wl_rows_y = y;
    if (a->view->phone_count > 0) {
        for (int i = 0; i < a->view->phone_count; i++) {
            y += 55;
            if (is_pin_target(a, &a->view->phones[i])) {
                L->show_pin = true;
                L->pin_y = y;
                y += cs->inline_err[0] ? 52 : 38;
            }
        }
    } else {
        y += 30;
    }
    y += 5;
    L->man_toggle_y = y;
    y += 30;
    L->man_fields_y = y;
    if (a->chooser_manual_open) y += 40;
    y += 10;
    L->content_h = y;

    int natural_h = L->ptr_h + L->content_h + L->foot_h;
    RECT pr; GetClientRect(a->window, &pr);
    int ph = ui_dip(a, pr.bottom);
    int cap = (ph * 68) / 100;
    if (cap > 460) cap = 460;
    if (cap < 240) cap = 240;
    L->h_dip = natural_h < cap ? natural_h : cap;
    L->foot_y = L->h_dip - L->foot_h;
    L->body_h = L->foot_y - L->body_top;

    int max_s = L->content_h - L->body_h;
    if (max_s < 0) max_s = 0;
    if (a->chooser_scroll < 0) a->chooser_scroll = 0;
    if (a->chooser_scroll > max_s) a->chooser_scroll = max_s;
}

static void apply_chooser_region(AppUI *a, HWND h, int w_px, int h_px) {
    int ptr_h = ui_px(a, 12), ptr_hw = ui_px(a, 12);
    int cx = w_px / 2;
    /* Expand right edge of triangle by +1px for GDI right-exclusive polygon fill
       so both left and right diagonal borders of the 24x12 pointer remain crisp. */
    POINT pts[8] = {
        {0, ptr_h},
        {cx - ptr_hw, ptr_h},
        {cx, 0},
        {cx + 1, 0},
        {cx + ptr_hw + 1, ptr_h},
        {w_px, ptr_h},
        {w_px, h_px},
        {0, h_px}
    };
    HRGN rgn = CreatePolygonRgn(pts, 8, ALTERNATE);
    if (rgn) SetWindowRgn(h, rgn, TRUE);
}

static void position_chooser_children(ChooserState *cs) {
    AppUI *a = cs->a;
    const ChooserLayout *L = &cs->lay;
    int off_y = L->body_top - a->chooser_scroll;

    if (cs->pin_edit && cs->pin_ok) {
        int py = off_y + L->pin_y;
        bool vis = L->show_pin && py >= L->body_top && py + 28 <= L->foot_y;
        ShowWindow(cs->pin_edit, vis ? SW_SHOW : SW_HIDE);
        ShowWindow(cs->pin_ok, vis ? SW_SHOW : SW_HIDE);
        if (vis) {
            MoveWindow(cs->pin_edit, ui_px(a, L->pad), ui_px(a, py + 2), ui_px(a, 150), ui_px(a, 28), TRUE);
            MoveWindow(cs->pin_ok, ui_px(a, L->pad + 158), ui_px(a, py + 2), ui_px(a, 74), ui_px(a, 28), TRUE);
        }
    }
    if (cs->manual_addr && cs->manual_connect) {
        int my = off_y + L->man_fields_y;
        bool vis = a->chooser_manual_open && my >= L->body_top && my + 28 <= L->foot_y;
        ShowWindow(cs->manual_addr, vis ? SW_SHOW : SW_HIDE);
        ShowWindow(cs->manual_connect, vis ? SW_SHOW : SW_HIDE);
        if (vis) {
            MoveWindow(cs->manual_addr, ui_px(a, L->pad), ui_px(a, my + 2), ui_px(a, L->w_dip - 2 * L->pad - 88), ui_px(a, 28), TRUE);
            MoveWindow(cs->manual_connect, ui_px(a, L->w_dip - L->pad - 80), ui_px(a, my + 2), ui_px(a, 80), ui_px(a, 28), TRUE);
        }
    }
}

static void paint_chooser(ChooserState *cs, HWND h, HDC dc) {
    AppUI *a = cs->a;
    const ChooserLayout *L = &cs->lay;
    RECT cr; GetClientRect(h, &cr);
    cs->hit_count = 0;

    int ptr_h = ui_px(a, L->ptr_h), ptr_hw = ui_px(a, 12);
    int cx = cr.right / 2;

    /* Fill surface + crisp perimeter including centered triangular pointer */
    ui_fill_rect(dc, &cr, a->pal.surface);
    HPEN bp = CreatePen(PS_SOLID, 1, a->pal.control_border), op = SelectObject(dc, bp);
    POINT poly[8] = {
        {0, ptr_h}, {cx - ptr_hw, ptr_h}, {cx, 0}, {cx + ptr_hw, ptr_h},
        {cr.right - 1, ptr_h}, {cr.right - 1, cr.bottom - 1}, {0, cr.bottom - 1}, {0, ptr_h}
    };
    Polyline(dc, poly, 8);
    SelectObject(dc, op); DeleteObject(bp);

    int pad = ui_px(a, L->pad);
    int rgt = cr.right - pad;
    int body_top_px = ui_px(a, L->body_top);
    int foot_y_px = ui_px(a, L->foot_y);

    /* Clipped scrollable body strictly above fixed footer */
    int save = SaveDC(dc);
    IntersectClipRect(dc, 1, body_top_px, cr.right - 1, foot_y_px);

    int y = body_top_px - ui_px(a, a->chooser_scroll);
    bool locked = ui_capture_locked(a);

    /* Section 1: Connected devices (hidden when empty) */
    if (a->view->devices.count > 0) {
        y = body_top_px + ui_px(a, L->conn_y) - ui_px(a, a->chooser_scroll);
        RECT hdr = {pad, y, rgt, y + ui_px(a, 22)};
        ui_draw_text(dc, a->heading, hdr, L"Connected devices", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        y += ui_px(a, 28);
        for (int i = 0; i < a->view->devices.count; i++) {
            const Device *d = &a->view->devices.items[i];
            int rh = ui_px(a, 40);
            RECT row = {pad, y, rgt, y + rh};
            bool can_sel = !locked && d->state == DEV_AUTHORIZED;
            int hit_idx = cs->hit_count;
            add_hit(cs, CH_HIT_DEV, i, row, can_sel);
            if (can_sel && cs->hot_hit == hit_idx) ui_fill_rect(dc, &row, cs->pressed_hit == hit_idx ? a->pal.pressed : a->pal.hover);

            bool sel = a->selected.serial[0] && !strcmp(d->serial, a->selected.serial) && !strcmp(d->transport_id, a->selected.transport_id);
            if (sel) {
                RECT chk = {row.left + ui_px(a, 4), row.top, row.left + ui_px(a, 24), row.bottom};
                ui_draw_text(dc, a->font, chk, L"✓", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
            }
            int st_w = ui_px(a, 102);
            int pill_w = ui_px(a, d->transport == TRANSPORT_WIRELESS ? 42 : 38);
            RECT st_r = {rgt - st_w, row.top, rgt - ui_px(a, 2), row.bottom};
            RECT pill_r = {st_r.left - pill_w - ui_px(a, 10), row.top + ui_px(a, 5), st_r.left - ui_px(a, 10), row.bottom - ui_px(a, 5)};
            RECT name_r = {row.left + ui_px(a, 28), row.top, pill_r.left - ui_px(a, 8), row.bottom};

            wchar_t name[256]; utf8_to_wide(d->model[0] ? d->model : d->serial, name, 256);
            ui_draw_text(dc, a->font, name_r, name, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            ui_draw_badge(a, dc, pill_r, d->transport == TRANSPORT_WIRELESS ? L"Wi-Fi" : L"USB", a->pal.text, a->pal.surface_alt, a->pal.border);
            wchar_t st_txt[64]; utf8_to_wide(device_state_name(d->state), st_txt, 64);
            COLORREF st_col = d->state == DEV_AUTHORIZED ? a->pal.success : d->state == DEV_UNAUTHORIZED ? a->pal.warning : a->pal.error;
            ui_draw_text(dc, a->font, st_r, st_txt, st_col, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
            y += rh;
        }
        y += ui_px(a, 6);
        ui_draw_rule(dc, pad, y, rgt, a->pal.border, false);
    }

    /* Section 2: Nearby wireless phones + Refresh + Pair with QR */
    y = body_top_px + ui_px(a, L->wl_hdr_y) - ui_px(a, a->chooser_scroll);
    int hdr_h = ui_px(a, 30);
    RECT qr_r = {rgt - ui_px(a, 120), y, rgt, y + hdr_h};
    RECT ref_r = {qr_r.left - ui_px(a, 66), y, qr_r.left - ui_px(a, 8), y + hdr_h};
    RECT wl_hdr = {pad, y, ref_r.left - ui_px(a, 6), y + hdr_h};
    ui_draw_text(dc, a->heading, wl_hdr, L"Nearby wireless phones", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    bool can_ref = !a->view->op_pair_connect && a->view->features.adb_mdns;
    int hi_ref = cs->hit_count; add_hit(cs, CH_HIT_REFRESH, 0, ref_r, can_ref);
    if (can_ref && cs->hot_hit == hi_ref) ui_fill_rect(dc, &ref_r, cs->pressed_hit == hi_ref ? a->pal.pressed : a->pal.hover);
    ui_draw_text(dc, a->font, ref_r, L"Refresh", can_ref ? a->pal.text : a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);

    bool can_qr = !locked && !a->view->op_pair_connect && a->view->features.adb_pair && a->view->features.adb_mdns;
    int hi_qr = cs->hit_count; add_hit(cs, CH_HIT_QR, 0, qr_r, can_qr);
    ui_fill_rect(dc, &qr_r, !can_qr ? a->pal.bg : cs->pressed_hit == hi_qr ? a->pal.pressed : cs->hot_hit == hi_qr ? a->pal.hover : a->pal.surface);
    ui_draw_border(a, dc, qr_r, can_qr ? a->pal.control_border : a->pal.border);
    RECT qr_txt = {qr_r.left + ui_px(a, 10), qr_r.top, qr_r.right - ui_px(a, 24), qr_r.bottom};
    RECT qr_arr = {qr_r.right - ui_px(a, 24), qr_r.top, qr_r.right - ui_px(a, 6), qr_r.bottom};
    ui_draw_text(dc, a->font, qr_txt, L"Pair with QR", can_qr ? a->pal.text : a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    ui_draw_chevron(a, dc, qr_arr, 0, can_qr ? a->pal.text : a->pal.muted);

    y = body_top_px + ui_px(a, L->wl_rows_y) - ui_px(a, a->chooser_scroll);
    if (a->view->phone_count > 0) {
        for (int i = 0; i < a->view->phone_count; i++) {
            const MdnsPhone *ph = &a->view->phones[i];
            int rh = ui_px(a, 55);
            bool can_conn = ph->has_connect && !ph->connect_ambiguous && !ph->already_connected;
            bool en_act = !locked && !a->view->op_pair_connect && !ph->already_connected;
            const wchar_t *act_lbl = ph->already_connected ? L"Connected" : can_conn ? L"Connect" : L"Pair & Connect";
            int btn_w = ph->already_connected ? ui_px(a, 82) : can_conn ? ui_px(a, 70) : ui_px(a, 111);
            RECT act_r = {rgt - btn_w, y + ui_px(a, 12), rgt, y + ui_px(a, 42)};
            RECT pill_r = {act_r.left - ui_px(a, 42) - ui_px(a, 8), y + ui_px(a, 17), act_r.left - ui_px(a, 8), y + ui_px(a, 38)};
            RECT nm_r = {pad + ui_px(a, 4), y + ui_px(a, 6), pill_r.left - ui_px(a, 8), y + ui_px(a, 28)};
            RECT sub_r = {pad + ui_px(a, 4), y + ui_px(a, 28), pill_r.left - ui_px(a, 8), y + ui_px(a, 48)};
            wchar_t nm[256]; utf8_to_wide(ph->name, nm, 256);
            ui_draw_text(dc, a->font, nm_r, nm, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            const wchar_t *sub = ph->already_connected ? L"Already connected" : ph->connect_ambiguous ? L"Multiple ports — choose in Devices" : can_conn ? L"Available" : L"Pairing available";
            ui_draw_text(dc, a->font_small, sub_r, sub, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            ui_draw_badge(a, dc, pill_r, L"Wi-Fi", a->pal.text, a->pal.surface_alt, a->pal.border);
            int hi_act = cs->hit_count; add_hit(cs, CH_HIT_WL_ACTION, i, act_r, en_act);
            ui_fill_rect(dc, &act_r, !en_act ? a->pal.bg : cs->pressed_hit == hi_act ? a->pal.pressed : cs->hot_hit == hi_act ? a->pal.hover : a->pal.surface);
            ui_draw_border(a, dc, act_r, en_act ? a->pal.control_border : a->pal.border);
            ui_draw_text(dc, a->font, act_r, act_lbl, en_act ? a->pal.text : a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
            y += rh;
            if (is_pin_target(a, ph)) {
                if (cs->inline_err[0]) {
                    RECT er = {pad, y + ui_px(a, 32), rgt, y + ui_px(a, 48)};
                    ui_draw_text(dc, a->font_small, er, cs->inline_err, a->pal.error, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
                }
                y += ui_px(a, cs->inline_err[0] ? 52 : 38);
            }
        }
    } else {
        RECT emp = {pad + ui_px(a, 4), y, rgt, y + ui_px(a, 28)};
        ui_draw_text(dc, a->font, emp, L"No nearby wireless phones discovered.", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    }

    /* Section 3: Collapsible Manual IP:port */
    y = body_top_px + ui_px(a, L->man_toggle_y) - ui_px(a, a->chooser_scroll);
    RECT man_r = {pad, y, rgt, y + ui_px(a, 28)};
    int hi_man = cs->hit_count; add_hit(cs, CH_HIT_MANUAL_TOGGLE, 0, man_r, true);
    if (cs->hot_hit == hi_man) ui_fill_rect(dc, &man_r, a->pal.hover);
    RECT mchev = {pad, y, pad + ui_px(a, 16), y + ui_px(a, 28)};
    ui_draw_chevron(a, dc, mchev, a->chooser_manual_open ? 0 : 2, a->pal.text);
    RECT mtxt = {mchev.right + ui_px(a, 4), y, rgt, y + ui_px(a, 28)};
    ui_draw_text(dc, a->font_med, mtxt, L"Manual IP:port", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    RestoreDC(dc, save);

    /* Fixed Footer: borderless full-width Open Devices & Wireless… */
    RECT fbg = {1, foot_y_px, cr.right - 1, cr.bottom - 1};
    ui_fill_rect(dc, &fbg, a->pal.surface);
    ui_draw_rule(dc, pad, foot_y_px, rgt, a->pal.border, false);
    RECT foot_r = {pad, foot_y_px + ui_px(a, 6), rgt, cr.bottom - ui_px(a, 6)};
    int hi_open = cs->hit_count; add_hit(cs, CH_HIT_OPEN_DEVICES, 0, foot_r, true);
    if (cs->hot_hit == hi_open) ui_fill_rect(dc, &foot_r, cs->pressed_hit == hi_open ? a->pal.pressed : a->pal.hover);
    ui_draw_text(dc, a->font, foot_r, L"Open Devices & Wireless…", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
}

static void resize_and_reposition_chooser(ChooserState *cs, HWND h) {
    AppUI *a = cs->a;
    compute_chooser_layout(cs);
    int w_px = ui_px(a, cs->lay.w_dip), h_px = ui_px(a, cs->lay.h_dip);
    SetWindowPos(h, NULL, 0, 0, w_px, h_px, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    apply_chooser_region(a, h, w_px, h_px);
    position_chooser_children(cs);
    InvalidateRect(h, NULL, FALSE);
}

static LRESULT CALLBACK chooser_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    ChooserState *cs = (ChooserState *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_NCCREATE) {
        cs = (ChooserState *)((CREATESTRUCTW *)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)cs);
        return DefWindowProcW(h, m, w, l);
    }
    if (!cs) return DefWindowProcW(h, m, w, l);
    AppUI *a = cs->a;

    if (m == WM_CREATE) {
        cs->pin_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_PASSWORD | ES_NUMBER | ES_AUTOHSCROLL | WS_TABSTOP, 0, 0, 1, 1, h, (HMENU)901, a->instance, NULL);
        cs->pin_ok = CreateWindowExW(0, L"BUTTON", L"Pair", WS_CHILD | BS_OWNERDRAW | WS_TABSTOP, 0, 0, 1, 1, h, (HMENU)902, a->instance, NULL);
        cs->manual_addr = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | WS_TABSTOP, 0, 0, 1, 1, h, (HMENU)903, a->instance, NULL);
        cs->manual_connect = CreateWindowExW(0, L"BUTTON", L"Connect", WS_CHILD | BS_OWNERDRAW | WS_TABSTOP, 0, 0, 1, 1, h, (HMENU)904, a->instance, NULL);
        HWND ch[] = {cs->pin_edit, cs->pin_ok, cs->manual_addr, cs->manual_connect};
        for (int i = 0; i < 4; i++) {
            if (ch[i]) {
                SendMessageW(ch[i], WM_SETFONT, (WPARAM)a->font, TRUE);
                ui_theme_attach(a, ch[i], (i == 0 || i == 2) ? L"EDIT" : L"BUTTON", 0);
            }
        }
        SendMessageW(cs->pin_edit, EM_SETLIMITTEXT, 6, 0);
        SendMessageW(cs->pin_edit, EM_SETCUEBANNER, TRUE, (LPARAM)L"6-digit code");
        SendMessageW(cs->manual_addr, EM_SETCUEBANNER, TRUE, (LPARAM)L"192.168.x.x:port");
        compute_chooser_layout(cs);
        position_chooser_children(cs);
        return 0;
    }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        PAINTSTRUCT ps;
        HDC out = (m == WM_PAINT && !w) ? BeginPaint(h, &ps) : (HDC)w;
        if (out) {
            RECT r; GetClientRect(h, &r);
            HDC mem = CreateCompatibleDC(out);
            HBITMAP bmp = mem ? CreateCompatibleBitmap(out, r.right > 0 ? r.right : 1, r.bottom > 0 ? r.bottom : 1) : NULL;
            if (mem && bmp) {
                HGDIOBJ old = SelectObject(mem, bmp);
                paint_chooser(cs, h, mem);
                BitBlt(out, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
                SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
            } else {
                if (mem) DeleteDC(mem);
                paint_chooser(cs, h, out);
            }
        }
        if (m == WM_PAINT && !w) EndPaint(h, &ps);
        return 0;
    }
    if (m == WM_DRAWITEM) {
        DRAWITEMSTRUCT *di = (DRAWITEMSTRUCT *)l;
        bool pressed = (di->itemState & ODS_SELECTED) != 0;
        ui_fill_rect(di->hDC, &di->rcItem, pressed ? a->pal.pressed : a->pal.surface);
        ui_draw_border(a, di->hDC, di->rcItem, (di->itemState & ODS_FOCUS) ? a->pal.focus : a->pal.control_border);
        wchar_t t[64] = L""; GetWindowTextW(di->hwndItem, t, 64);
        ui_draw_text(di->hDC, a->font, di->rcItem, t, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
        return TRUE;
    }
    if (m == WM_CTLCOLOREDIT) {
        SetTextColor((HDC)w, a->pal.text); SetBkColor((HDC)w, a->pal.surface);
        return (LRESULT)a->surface_brush;
    }
    if (m == WM_MOUSEWHEEL) {
        int max_s = cs->lay.content_h - cs->lay.body_h;
        if (max_s > 0) {
            a->chooser_scroll -= (GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA) * 32;
            if (a->chooser_scroll < 0) a->chooser_scroll = 0;
            if (a->chooser_scroll > max_s) a->chooser_scroll = max_s;
            position_chooser_children(cs);
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    if (m == WM_MOUSEMOVE) {
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        int found = -1;
        for (int i = 0; i < cs->hit_count; i++) if (PtInRect(&cs->hits[i].rect, pt)) { found = i; break; }
        if (found != cs->hot_hit) { cs->hot_hit = found; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0}; TrackMouseEvent(&t);
        return 0;
    }
    if (m == WM_MOUSELEAVE) { if (cs->hot_hit != -1) { cs->hot_hit = -1; InvalidateRect(h, NULL, FALSE); } return 0; }
    if (m == WM_LBUTTONDOWN) {
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        cs->pressed_hit = -1;
        for (int i = 0; i < cs->hit_count; i++) if (cs->hits[i].enabled && PtInRect(&cs->hits[i].rect, pt)) { cs->pressed_hit = i; break; }
        if (cs->pressed_hit >= 0) { SetCapture(h); InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    if (m == WM_LBUTTONUP) {
        if (GetCapture() == h) ReleaseCapture();
        int pressed = cs->pressed_hit; cs->pressed_hit = -1;
        InvalidateRect(h, NULL, FALSE);
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (pressed < 0 || pressed >= cs->hit_count || !PtInRect(&cs->hits[pressed].rect, pt) || !cs->hits[pressed].enabled) return 0;
        ChooserHit hit = cs->hits[pressed];
        if (hit.kind == CH_HIT_DEV && hit.index < a->view->devices.count) {
            Device chosen = a->view->devices.items[hit.index];
            device_chooser_close(a);
            ui_select_device(a, &chosen);
            return 0;
        }
        if (hit.kind == CH_HIT_REFRESH) { ui_send(a, N_MDNS); return 0; }
        if (hit.kind == CH_HIT_QR) { HWND anchor = a->controls[UI_DEVICE_BTN]; device_chooser_close(a); qr_popup_open(a, anchor); return 0; }
        if (hit.kind == CH_HIT_WL_ACTION && hit.index < a->view->phone_count) {
            const MdnsPhone *ph = &a->view->phones[hit.index];
            if (ph->has_connect && !ph->connect_ambiguous) {
                NativeCommand *c = calloc(1, sizeof(*c));
                if (c) { c->action = N_CONNECT; utf8_to_wide(ph->connect_address, c->address, 320); if (a->manager) native_manager_send(a->manager, c); free(c); }
                device_chooser_close(a);
            } else if (ph->has_pair) {
                cs->inline_err[0] = 0;
                if (is_pin_target(a, ph)) a->chooser_pin_id[0] = 0;
                else awm_copy(a->chooser_pin_id, sizeof(a->chooser_pin_id), ph->pair_address);
                resize_and_reposition_chooser(cs, h);
                if (a->chooser_pin_id[0]) SetFocus(cs->pin_edit);
            } else {
                device_chooser_close(a); ui_switch_page(a, 1);
            }
            return 0;
        }
        if (hit.kind == CH_HIT_MANUAL_TOGGLE) {
            a->chooser_manual_open = !a->chooser_manual_open;
            resize_and_reposition_chooser(cs, h);
            return 0;
        }
        if (hit.kind == CH_HIT_OPEN_DEVICES) { device_chooser_close(a); ui_switch_page(a, 1); return 0; }
        return 0;
    }
    if (m == WM_COMMAND) {
        int id = LOWORD(w);
        if (id == 902 && a->chooser_pin_id[0]) {
            wchar_t code[16] = L""; GetWindowTextW(cs->pin_edit, code, 16);
            if (!valid_pairing_code(code)) {
                awm_wcopy(cs->inline_err, 128, L"Enter the 6-digit pairing code shown on your phone.");
                resize_and_reposition_chooser(cs, h);
                SetFocus(cs->pin_edit);
                return 0;
            }
            const MdnsPhone *ph = NULL;
            for (int i = 0; i < a->view->phone_count; i++) if (is_pin_target(a, &a->view->phones[i])) { ph = &a->view->phones[i]; break; }
            if (ph) {
                NativeCommand *c = calloc(1, sizeof(*c));
                if (c) {
                    c->action = N_PAIR;
                    utf8_to_wide(ph->pair_address, c->address, 320);
                    if (ph->has_connect && !ph->connect_ambiguous) utf8_to_wide(ph->connect_address, c->connect_address, 320);
                    awm_wcopy(c->code, 16, code);
                    if (a->manager) native_manager_send(a->manager, c);
                    SecureZeroMemory(c, sizeof(*c)); free(c);
                }
            }
            SecureZeroMemory(code, sizeof(code));
            SetWindowTextW(cs->pin_edit, L"");
            a->chooser_pin_id[0] = 0;
            device_chooser_close(a);
            return 0;
        }
        if (id == 904) {
            wchar_t addr[320] = L""; GetWindowTextW(cs->manual_addr, addr, 320);
            if (!valid_wireless_address(addr)) { ui_set_notice(a, L"Enter a valid IP:port address.", UI_TONE_WARNING); return 0; }
            NativeCommand *c = calloc(1, sizeof(*c));
            if (c) { c->action = N_CONNECT; awm_wcopy(c->address, 320, addr); if (a->manager) native_manager_send(a->manager, c); free(c); }
            device_chooser_close(a);
            return 0;
        }
        if (id == IDCANCEL) { device_chooser_close(a); return 0; }
    }
    if (m == WM_KEYDOWN && w == VK_ESCAPE) { device_chooser_close(a); return 0; }
    if (m == WM_ACTIVATE && LOWORD(w) == WA_INACTIVE && !a->fixture_mode) { device_chooser_close(a); return 0; }
    if (m == WM_NCDESTROY) { if (a->chooser_popup == h) a->chooser_popup = NULL; free(cs); }
    return DefWindowProcW(h, m, w, l);
}

void device_chooser_open(AppUI *a) {
    if (!a) return;
    if (a->chooser_popup) { device_chooser_close(a); return; }
    qr_popup_close(a);
    if (!chooser_cls_registered) {
        WNDCLASSW c = {0}; c.hInstance = a->instance; c.hCursor = LoadCursorW(NULL, IDC_ARROW);
        c.lpfnWndProc = chooser_proc; c.lpszClassName = L"AWMDeviceChooserPopup"; RegisterClassW(&c);
        chooser_cls_registered = true;
    }
    ChooserState *cs = calloc(1, sizeof(*cs)); if (!cs) return;
    cs->a = a; cs->hot_hit = -1; cs->pressed_hit = -1;
    a->chooser_pin_id[0] = 0; a->chooser_manual_open = false; a->chooser_scroll = 0;
    compute_chooser_layout(cs);

    RECT ar; GetWindowRect(a->controls[UI_DEVICE_BTN], &ar);
    int w_px = ui_px(a, cs->lay.w_dip), h_px = ui_px(a, cs->lay.h_dip);
    int x = ar.left, y = ar.bottom + ui_px(a, 2);
    HMONITOR mon = MonitorFromWindow(a->window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {0}; mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {
        if (x + w_px > mi.rcWork.right - 8) x = mi.rcWork.right - w_px - 8;
        if (x < mi.rcWork.left + 8) x = mi.rcWork.left + 8;
        if (y + h_px > mi.rcWork.bottom - 8) y = mi.rcWork.bottom - h_px - 8;
        if (y < mi.rcWork.top + 8) y = mi.rcWork.top + 8;
    }
    HWND pop = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_CONTROLPARENT, L"AWMDeviceChooserPopup", L"", WS_POPUP | WS_CLIPCHILDREN,
                               x, y, w_px, h_px, a->window, NULL, a->instance, cs);
    if (!pop) { free(cs); return; }
    a->chooser_popup = pop;
    apply_chooser_region(a, pop, w_px, h_px);
    ShowWindow(pop, a->fixture_mode ? SW_SHOWNOACTIVATE : SW_SHOW);
    UpdateWindow(pop);
    if (!a->fixture_mode && a->view->features.adb_mdns) ui_send(a, N_MDNS_QUIET);
}

void device_chooser_close(AppUI *a) {
    if (a && a->chooser_popup) { HWND p = a->chooser_popup; a->chooser_popup = NULL; DestroyWindow(p); }
}

void device_chooser_refresh(AppUI *a) {
    if (!a || !a->chooser_popup) return;
    ChooserState *cs = (ChooserState *)GetWindowLongPtrW(a->chooser_popup, GWLP_USERDATA);
    if (cs) resize_and_reposition_chooser(cs, a->chooser_popup);
}
