#include "app_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windowsx.h>

/* Devices & Wireless page matching 08_devices_1120x720.png and 09_devices_compact_800x540.png.
   Responsive breakpoint at usable width >= 920 DIP: 57% left (615) | 16 DIP gutter | 43% right (465);
   below 920 DIP: vertically scrolled single column with zero horizontal overflow. */

enum {
    DEV_HIT_NONE = 0,
    DEV_HIT_ROW,
    DEV_HIT_SELECT,
    DEV_HIT_PROBE,
    DEV_HIT_DISCONNECT,
    DEV_HIT_WL_ACTION
};

typedef struct DevHit {
    int kind, index;
    RECT rect;
    bool enabled;
} DevHit;

static DevHit g_hits[128];
static int g_hit_count = 0;
static int g_hot_hit = -1;
static int g_pressed_hit = -1;

typedef struct DevLayout {
    bool two_col;
    int cw;
    int left_x, left_w, left_y, left_h;
    int list_x, list_y, list_w, list_h;
    int det_x, det_y, det_w, det_h;
    int right_x, right_w, right_y, right_h;
    int wl_list_y;
    int total_h;
} DevLayout;

static DevLayout g_lay;

static void add_hit(int kind, int index, RECT r, bool enabled) {
    if (g_hit_count < 128) g_hits[g_hit_count++] = (DevHit){kind, index, r, enabled};
}

static const Device *active_details_device(const AppUI *a) {
    if (a->inspected.serial[0]) return &a->inspected;
    if (a->selected.serial[0]) return &a->selected;
    if (a->view && a->view->devices.count > 0) return &a->view->devices.items[0];
    return NULL;
}

static bool same_device(const Device *x, const Device *y) {
    return x && y && x->serial[0] && y->serial[0] && !strcmp(x->serial, y->serial) && !strcmp(x->transport_id, y->transport_id);
}

static bool is_dev_pin_target(const AppUI *a, const MdnsPhone *ph) {
    return a->pin_phone_id[0] && ph->pair_address[0] && !strcmp(a->pin_phone_id, ph->pair_address);
}

static void compute_layout(AppUI *a, int cw) {
    memset(&g_lay, 0, sizeof(g_lay));
    g_lay.cw = cw;
    g_lay.two_col = (cw >= 920);
    if (g_lay.two_col) {
        g_lay.left_x = 0;
        g_lay.left_w = (cw - 16) * 57 / 100;
        g_lay.right_x = g_lay.left_w + 16;
        g_lay.right_w = cw - g_lay.right_x;
    } else {
        g_lay.left_x = 0;
        g_lay.left_w = cw;
        g_lay.right_x = 0;
        g_lay.right_w = cw;
    }

    /* Left card: border (1) + padding (12) = 13 DIP inset matching 08_devices_1120x720.png */
    int pad = 13;
    int ly = pad + 30 + 10; /* header + gap -> list starts at y=53 inside card */
    g_lay.list_x = g_lay.left_x + pad;
    g_lay.list_y = ly;
    g_lay.list_w = g_lay.left_w - 2 * pad;
    int list_h = 2;
    if (a->view && a->view->devices.count > 0) {
        for (int i = 0; i < a->view->devices.count; i++) {
            bool sel = same_device(&a->view->devices.items[i], &a->selected);
            list_h += sel ? 48 : 39;
        }
    } else {
        list_h = 44;
    }
    g_lay.list_h = list_h;
    ly += list_h + 10;

    /* Device details sub-card: 151 DIP collapsed height matching 08_devices_1120x720.png */
    g_lay.det_x = g_lay.left_x + pad;
    g_lay.det_y = ly;
    g_lay.det_w = g_lay.left_w - 2 * pad;
    int dh = 151;
    if (a->dev_details_open) dh += 74;
    g_lay.det_h = dh;
    ly += dh + 12;

    /* USB setup disclosure */
    ly += 26;
    if (a->dev_usb_open) ly += 78;
    ly += 12;
    g_lay.left_y = 0;
    g_lay.left_h = ly;

    /* Right card: Nearby wireless phones + Manual IP:port */
    int ry0 = g_lay.two_col ? 0 : (g_lay.left_h + 12);
    int ry = ry0 + pad + 30 + 12;
    g_lay.wl_list_y = ry;
    if (a->view && a->view->phone_count > 0) {
        for (int i = 0; i < a->view->phone_count; i++) {
            ry += 55;
            if (is_dev_pin_target(a, &a->view->phones[i])) ry += a->pin_error[0] ? 52 : 38;
        }
    } else {
        ry += 30;
    }
    ry += 4 + 26; /* Manual IP:port toggle */
    if (a->dev_manual_open) ry += 168;
    ry += 12;
    g_lay.right_y = ry0;
    g_lay.right_h = ry - ry0;

    g_lay.total_h = g_lay.two_col ? (g_lay.left_h > g_lay.right_h ? g_lay.left_h : g_lay.right_h) : (g_lay.right_y + g_lay.right_h);
}

void devices_page_create(AppUI *a) {
    HWND p = a->pages[1];
    a->devices_viewport = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, p, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->devices_viewport, GWLP_USERDATA, (LONG_PTR)a);
    a->devices_content = CreateWindowExW(WS_EX_CONTROLPARENT, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, a->devices_viewport, NULL, a->instance, NULL);
    SetWindowLongPtrW(a->devices_content, GWLP_USERDATA, (LONG_PTR)a);
    ui_control(a, p, L"SCROLLBAR", L"", SBS_VERT, UI_DEV_SCROLL);
    ui_show_mode(a->controls[UI_DEV_SCROLL], SW_HIDE);

    HWND c = a->devices_content;
    ui_button(a, c, L"Refresh devices", UI_DEV_REFRESH, BTN_STANDARD);
    ui_button(a, c, L"Details", UI_DEV_DETAILS_TOGGLE, BTN_DISCLOSURE);
    ui_button(a, c, L"USB setup", UI_DEV_USB_TOGGLE, BTN_DISCLOSURE);
    ui_control(a, c, L"STATIC",
               L"1. Enable Developer options and USB debugging on the Android device.\n"
               L"2. Connect via USB and accept the RSA key prompt on the phone.\n"
               L"3. Click Refresh devices if the phone stays listed as Unauthorized.",
               SS_LEFT, UI_DEV_USB_TEXT);

    ui_button(a, c, L"Refresh", UI_DEV_WL_REFRESH, BTN_FLAT);
    ui_button(a, c, L"Pair with QR", UI_DEV_WL_QR, BTN_STANDARD);

    ui_edit(a, c, UI_DEV_PIN_EDIT, ES_PASSWORD | ES_NUMBER);
    SendMessageW(a->controls[UI_DEV_PIN_EDIT], EM_SETLIMITTEXT, 6, 0);
    SendMessageW(a->controls[UI_DEV_PIN_EDIT], EM_SETCUEBANNER, TRUE, (LPARAM)L"6-digit code");
    ui_button(a, c, L"Pair", UI_DEV_PIN_SUBMIT, BTN_PRIMARY);
    a->btn_checked[UI_DEV_PIN_SUBMIT] = true;
    ui_button(a, c, L"Cancel", UI_DEV_PIN_CANCEL, BTN_STANDARD);

    ui_button(a, c, L"Manual IP:port", UI_DEV_MANUAL_TOGGLE, BTN_DISCLOSURE);
    ui_control(a, c, L"STATIC", L"Pairing address (IP:port)", SS_LEFT, UI_PAIR_ADDRESS + 128);
    ui_edit(a, c, UI_PAIR_ADDRESS, 0);
    SendMessageW(a->controls[UI_PAIR_ADDRESS], EM_SETCUEBANNER, TRUE, (LPARAM)L"192.168.x.x:pairing_port");
    ui_control(a, c, L"STATIC", L"6-digit pairing code", SS_LEFT, UI_PAIR_CODE + 128);
    ui_edit(a, c, UI_PAIR_CODE, ES_PASSWORD | ES_NUMBER);
    SendMessageW(a->controls[UI_PAIR_CODE], EM_SETLIMITTEXT, 6, 0);
    ui_button(a, c, L"Pair", UI_PAIR, BTN_STANDARD);

    ui_control(a, c, L"STATIC", L"Connection address (IP:port)", SS_LEFT, UI_CONNECT_ADDRESS + 128);
    ui_edit(a, c, UI_CONNECT_ADDRESS, 0);
    SendMessageW(a->controls[UI_CONNECT_ADDRESS], EM_SETCUEBANNER, TRUE, (LPARAM)L"192.168.x.x:connect_port");
    ui_button(a, c, L"Connect", UI_CONNECT, BTN_STANDARD);
    ui_button(a, c, L"Disconnect", UI_DISCONNECT, BTN_STANDARD);
}

void devices_page_scroll(AppUI *a) {
    if (!a->devices_viewport || !a->devices_content) return;
    RECT vr; GetClientRect(a->devices_viewport, &vr);
    int vh = ui_dip(a, vr.bottom);
    int max_s = a->devices_content_height - vh;
    if (max_s < 0) max_s = 0;
    if (a->devices_scroll < 0) a->devices_scroll = 0;
    if (a->devices_scroll > max_s) a->devices_scroll = max_s;
    SCROLLINFO si = {sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS, 0, a->devices_content_height > 0 ? a->devices_content_height - 1 : 0, (UINT)(vh > 0 ? vh : 1), a->devices_scroll, 0};
    SetScrollInfo(a->controls[UI_DEV_SCROLL], SB_CTL, &si, TRUE);
    ui_move(a, a->devices_content, 0, -a->devices_scroll, ui_dip(a, vr.right), a->devices_content_height > vh ? a->devices_content_height : vh);
    InvalidateRect(a->devices_content, NULL, FALSE);
}

void devices_page_layout(AppUI *a, int w, int h) {
    if (!a->devices_viewport) return;
    compute_layout(a, w);
    bool need_scroll = g_lay.total_h > h;
    int sb_w = need_scroll ? 12 : 0;
    int cw = w - (need_scroll ? 14 : 0);
    if (need_scroll) compute_layout(a, cw);

    a->devices_content_height = g_lay.total_h;
    ui_move(a, a->devices_viewport, 0, 0, cw, h);
    ui_show_mode(a->controls[UI_DEV_SCROLL], need_scroll ? SW_SHOW : SW_HIDE);
    if (need_scroll) ui_move(a, a->controls[UI_DEV_SCROLL], w - sb_w, 0, sb_w, h);

    a->dev_left_card = (RECT){ui_px(a, g_lay.left_x), ui_px(a, g_lay.left_y), ui_px(a, g_lay.left_x + g_lay.left_w), ui_px(a, g_lay.left_y + g_lay.left_h)};
    a->dev_right_card = (RECT){ui_px(a, g_lay.right_x), ui_px(a, g_lay.right_y), ui_px(a, g_lay.right_x + g_lay.right_w), ui_px(a, g_lay.right_y + g_lay.right_h)};
    a->dev_details_rect = (RECT){ui_px(a, g_lay.det_x), ui_px(a, g_lay.det_y), ui_px(a, g_lay.det_x + g_lay.det_w), ui_px(a, g_lay.det_y + g_lay.det_h)};

    int pad = 13;
    ui_move(a, a->controls[UI_DEV_REFRESH], g_lay.left_x + g_lay.left_w - pad - 116, g_lay.left_y + pad, 116, 30);

    a->btn_checked[UI_DEV_DETAILS_TOGGLE] = a->dev_details_open;
    ui_move(a, a->controls[UI_DEV_DETAILS_TOGGLE], g_lay.det_x + 13, g_lay.det_y + 114, 120, 24);

    int usb_y = g_lay.det_y + g_lay.det_h + 12;
    a->btn_checked[UI_DEV_USB_TOGGLE] = a->dev_usb_open;
    ui_move(a, a->controls[UI_DEV_USB_TOGGLE], g_lay.left_x + pad, usb_y, 132, 24);
    ui_show_mode(a->controls[UI_DEV_USB_TEXT], a->dev_usb_open ? SW_SHOW : SW_HIDE);
    if (a->dev_usb_open) ui_move(a, a->controls[UI_DEV_USB_TEXT], g_lay.left_x + pad + 16, usb_y + 28, g_lay.left_w - 2 * pad - 16, 70);

    /* Right card header controls */
    int rx_end = g_lay.right_x + g_lay.right_w - pad;
    ui_move(a, a->controls[UI_DEV_WL_QR], rx_end - 120, g_lay.right_y + pad, 120, 30);
    ui_move(a, a->controls[UI_DEV_WL_REFRESH], rx_end - 120 - 68, g_lay.right_y + pad, 60, 30);

    /* Inline PIN row if active (tracked by stable pair_address) */
    int wy = g_lay.wl_list_y;
    bool show_pin = false;
    int pin_y = 0;
    if (a->view && a->view->phone_count > 0) {
        for (int i = 0; i < a->view->phone_count; i++) {
            wy += 55;
            if (is_dev_pin_target(a, &a->view->phones[i])) {
                show_pin = true;
                pin_y = wy;
                wy += a->pin_error[0] ? 52 : 38;
            }
        }
    } else {
        wy += 30;
    }
    ui_show_mode(a->controls[UI_DEV_PIN_EDIT], show_pin ? SW_SHOW : SW_HIDE);
    ui_show_mode(a->controls[UI_DEV_PIN_SUBMIT], show_pin ? SW_SHOW : SW_HIDE);
    ui_show_mode(a->controls[UI_DEV_PIN_CANCEL], show_pin ? SW_SHOW : SW_HIDE);
    if (show_pin) {
        int px = g_lay.right_x + pad + 6;
        ui_move(a, a->controls[UI_DEV_PIN_EDIT], px, pin_y + 2, 136, 28);
        ui_move(a, a->controls[UI_DEV_PIN_SUBMIT], px + 144, pin_y + 2, 68, 28);
        ui_move(a, a->controls[UI_DEV_PIN_CANCEL], px + 220, pin_y + 2, 72, 28);
    }

    int man_y = wy + 4;
    a->btn_checked[UI_DEV_MANUAL_TOGGLE] = a->dev_manual_open;
    ui_move(a, a->controls[UI_DEV_MANUAL_TOGGLE], g_lay.right_x + pad, man_y, 150, 24);

    int m_ids[] = {UI_PAIR_ADDRESS + 128, UI_PAIR_ADDRESS, UI_PAIR_CODE + 128, UI_PAIR_CODE, UI_PAIR,
                   UI_CONNECT_ADDRESS + 128, UI_CONNECT_ADDRESS, UI_CONNECT, UI_DISCONNECT};
    for (unsigned i = 0; i < ARRAYSIZE(m_ids); i++) ui_show_mode(a->controls[m_ids[i]], a->dev_manual_open ? SW_SHOW : SW_HIDE);
    if (a->dev_manual_open) {
        int mx = g_lay.right_x + pad;
        int mw = g_lay.right_w - 2 * pad;
        int fy = man_y + 30;
        ui_move(a, a->controls[UI_PAIR_ADDRESS + 128], mx, fy, mw, 18);
        ui_move(a, a->controls[UI_PAIR_ADDRESS], mx, fy + 20, mw, 28);
        fy += 54;
        int code_w = mw - 86; if (code_w < 100) code_w = 100;
        ui_move(a, a->controls[UI_PAIR_CODE + 128], mx, fy, code_w, 18);
        ui_move(a, a->controls[UI_PAIR_CODE], mx, fy + 20, code_w, 28);
        ui_move(a, a->controls[UI_PAIR], mx + mw - 78, fy + 20, 78, 28);
        fy += 56;
        ui_move(a, a->controls[UI_CONNECT_ADDRESS + 128], mx, fy, mw, 18);
        int addr_w = mw - 186; if (addr_w < 100) addr_w = 100;
        ui_move(a, a->controls[UI_CONNECT_ADDRESS], mx, fy + 20, addr_w, 28);
        ui_move(a, a->controls[UI_CONNECT], mx + addr_w + 8, fy + 20, 82, 28);
        ui_move(a, a->controls[UI_DISCONNECT], mx + addr_w + 98, fy + 20, 88, 28);
    }

    devices_page_scroll(a);
}

static void paint_inline_btn(const AppUI *a, HDC dc, RECT r, const wchar_t *label, bool enabled, bool hot, bool pressed, bool regular_font) {
    /* UI-G13: Always paint standard surface/text/control_border contrast even inside a blue selected row!
       Disabled buttons use pal.bg fill matching target-dark/08_devices_1120x720.png. */
    COLORREF fill = !enabled ? a->pal.bg : pressed ? a->pal.pressed : hot ? a->pal.hover : a->pal.surface;
    COLORREF brd = !enabled ? a->pal.border : a->pal.control_border;
    COLORREF fg = !enabled ? a->pal.muted : a->pal.text;
    ui_fill_rect(dc, &r, fill);
    ui_draw_border(a, dc, r, brd);
    ui_draw_text(dc, regular_font ? a->font : a->font_small, r, label, fg, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
}

void devices_page_paint(AppUI *a, HDC dc) {
    RECT cr; GetClientRect(a->devices_content, &cr);
    ui_fill_rect(dc, &cr, a->pal.bg);
    g_hit_count = 0;

    int pad = ui_px(a, 13);

    /* Left Card: Connected devices */
    RECT lc = a->dev_left_card;
    ui_fill_rect(dc, &lc, a->pal.surface);
    ui_draw_border(a, dc, lc, a->pal.border);
    RECT lh = {lc.left + pad, lc.top + pad, lc.right - ui_px(a, 136), lc.top + pad + ui_px(a, 30)};
    ui_draw_text(dc, a->heading, lh, L"Connected devices", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    /* Device List box — structural pal.border outline matching 08_devices_1120x720.png */
    RECT list_r = {ui_px(a, g_lay.list_x), ui_px(a, g_lay.list_y), ui_px(a, g_lay.list_x + g_lay.list_w), ui_px(a, g_lay.list_y + g_lay.list_h)};
    ui_fill_rect(dc, &list_r, a->pal.surface);
    ui_draw_border(a, dc, list_r, a->pal.border);

    bool locked = ui_capture_locked(a);
    COLORREF row_sep = a->dark ? RGB(205, 208, 212) : a->pal.border;
    if (a->view && a->view->devices.count > 0) {
        int ry = list_r.top + 1;
        for (int i = 0; i < a->view->devices.count; i++) {
            const Device *d = &a->view->devices.items[i];
            bool sel = same_device(d, &a->selected);
            int rh = ui_px(a, sel ? 48 : 39);
            RECT row = {list_r.left + 1, ry, list_r.right - 1, ry + rh};
            int row_hit = g_hit_count;
            add_hit(DEV_HIT_ROW, i, row, true);

            if (sel) ui_fill_rect(dc, &row, a->pal.accent);
            else if (g_hot_hit == row_hit) ui_fill_rect(dc, &row, a->pal.hover);

            /* Buttons on right of row (51 Select | 51 Probe | 80 Disconnect) */
            int bw_sel = ui_px(a, 51), bw_prb = ui_px(a, 51), bw_dis = ui_px(a, 80), bgap = ui_px(a, 6), bh = ui_px(a, 26);
            int by = row.top + (rh - bh) / 2;
            int rx_btn = row.right - ui_px(a, 8);
            int total_btns = bw_sel + bgap + bw_prb + bgap + bw_dis;
            int bx_sel = rx_btn - total_btns;

            RECT r_sel = {bx_sel, by, bx_sel + bw_sel, by + bh};
            RECT r_prb = {r_sel.right + bgap, by, r_sel.right + bgap + bw_prb, by + bh};
            bool en_sel = !sel && !locked && d->state == DEV_AUTHORIZED;
            bool en_prb = !locked && !a->view->op_probe && d->state == DEV_AUTHORIZED;
            int hi_sel = g_hit_count; add_hit(DEV_HIT_SELECT, i, r_sel, en_sel);
            int hi_prb = g_hit_count; add_hit(DEV_HIT_PROBE, i, r_prb, en_prb);
            paint_inline_btn(a, dc, r_sel, L"Select", en_sel, g_hot_hit == hi_sel, g_pressed_hit == hi_sel, false);
            paint_inline_btn(a, dc, r_prb, L"Probe", en_prb, g_hot_hit == hi_prb, g_pressed_hit == hi_prb, false);
            if (d->transport == TRANSPORT_WIRELESS) {
                RECT r_dis = {r_prb.right + bgap, by, r_prb.right + bgap + bw_dis, by + bh};
                bool en_dis = !locked;
                int hi_dis = g_hit_count; add_hit(DEV_HIT_DISCONNECT, i, r_dis, en_dis);
                paint_inline_btn(a, dc, r_dis, L"Disconnect", en_dis, g_hot_hit == hi_dis, g_pressed_hit == hi_dis, false);
            }

            /* Auth status label + transport badge (aligned 9 DIP right matching target) */
            int auth_w = ui_px(a, 90), pill_w = ui_px(a, 48);
            RECT auth_r = {bx_sel - auth_w - ui_px(a, 8), row.top, bx_sel - ui_px(a, 8), row.bottom};
            RECT pill_r = {auth_r.left - pill_w - ui_px(a, 10), row.top + (rh - ui_px(a, 21)) / 2, auth_r.left - ui_px(a, 10), row.top + (rh + ui_px(a, 21)) / 2};
            COLORREF pill_fg = sel ? a->pal.on_accent : a->pal.text;
            COLORREF pill_bg = sel ? a->pal.accent : a->pal.surface_alt;
            COLORREF pill_bd = sel ? a->pal.on_accent : a->pal.border;
            ui_draw_badge(a, dc, pill_r, d->transport == TRANSPORT_WIRELESS ? L"Wi-Fi" : L"USB", pill_fg, pill_bg, pill_bd);

            wchar_t st_txt[64]; utf8_to_wide(device_state_name(d->state), st_txt, 64);
            COLORREF st_col = sel ? a->pal.on_accent : (d->state == DEV_AUTHORIZED ? a->pal.success : d->state == DEV_UNAUTHORIZED ? a->pal.warning : a->pal.error);
            ui_draw_text(dc, a->font, auth_r, st_txt, st_col, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

            /* Model · #transport_id (+ Selected subline) */
            wchar_t title[320];
            swprintf(title, 320, L"%hs · #%hs", d->model[0] ? d->model : d->serial, d->transport_id[0] ? d->transport_id : "?");
            if (sel) {
                RECT tr1 = {row.left + ui_px(a, 10), row.top + ui_px(a, 5), pill_r.left - ui_px(a, 8), row.top + ui_px(a, 24)};
                RECT tr2 = {row.left + ui_px(a, 10), row.top + ui_px(a, 25), pill_r.left - ui_px(a, 8), row.bottom - ui_px(a, 4)};
                ui_draw_text(dc, a->font, tr1, title, a->pal.on_accent, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
                ui_draw_text(dc, a->font_small, tr2, L"Selected", a->pal.on_accent, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
            } else {
                RECT tr = {row.left + ui_px(a, 10), row.top, pill_r.left - ui_px(a, 8), row.bottom};
                ui_draw_text(dc, a->font, tr, title, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
            ry += rh;
            ui_draw_rule(dc, list_r.left + 1, ry - 1, list_r.right - 1, row_sep, false);
        }
    } else {
        RECT emp = {list_r.left + ui_px(a, 12), list_r.top, list_r.right - ui_px(a, 12), list_r.bottom};
        ui_draw_text(dc, a->font, emp, L"No Android devices connected.", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    }

    /* Device details sub-card (151 DIP collapsed height, generous spacing matching target) */
    RECT dc_r = a->dev_details_rect;
    ui_fill_rect(dc, &dc_r, a->pal.surface);
    ui_draw_border(a, dc, dc_r, a->pal.border);
    int dx = dc_r.left + pad, dr = dc_r.right - pad;
    ui_draw_text(dc, a->heading, (RECT){dx, dc_r.top + ui_px(a, 12), dr, dc_r.top + ui_px(a, 32)}, L"Device details", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    const Device *det = active_details_device(a);
    if (det) {
        bool is_sel = same_device(det, &a->selected);
        wchar_t head[320];
        swprintf(head, 320, L"%hs · %s · %s", det->model[0] ? det->model : det->serial,
                 det->transport == TRANSPORT_WIRELESS ? L"Wi-Fi" : L"USB",
                 is_sel ? L"Selected" : L"Connected");
        ui_draw_text(dc, a->heading, (RECT){dx, dc_r.top + ui_px(a, 38), dr, dc_r.top + ui_px(a, 58)}, head, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

        wchar_t st[64]; utf8_to_wide(device_state_name(det->state), st, 64);
        COLORREF sc = det->state == DEV_AUTHORIZED ? a->pal.success : det->state == DEV_UNAUTHORIZED ? a->pal.warning : a->pal.error;
        ui_draw_text(dc, a->font, (RECT){dx, dc_r.top + ui_px(a, 62), dr, dc_r.top + ui_px(a, 82)}, st, sc, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

        wchar_t caps[256];
        bool has_caps = a->view && !strcmp(a->view->capabilities_serial, det->serial) &&
                        !strcmp(a->view->capabilities_transport, det->transport_id) &&
                        (a->view->capabilities_camera_ok || a->view->capabilities_screen_ok);
        if (has_caps) {
            swprintf(caps, 256, L"Camera %s (%d)  ·  Screen %s (%d)  ·  Microphone %s",
                     a->view->capabilities_camera_ok ? L"supported" : L"unchecked", a->view->capabilities.camera_count,
                     a->view->capabilities_screen_ok ? L"supported" : L"unchecked", a->view->displays.count,
                     a->view->microphone_installed ? L"supported" : L"unsigned driver");
        } else {
            swprintf(caps, 256, L"Probe device to inspect camera and display capabilities.");
        }
        ui_draw_text(dc, a->font, (RECT){dx, dc_r.top + ui_px(a, 86), dr, dc_r.top + ui_px(a, 108)}, caps, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

        if (a->dev_details_open) {
            wchar_t tech[512];
            swprintf(tech, 512, L"Serial: %hs\nTransport ID: #%hs (%hs)\nAndroid: %hs (API %d)",
                     det->serial, det->transport_id[0] ? det->transport_id : "?", transport_name(det->transport),
                     det->android[0] ? det->android : "Unknown", det->sdk);
            ui_draw_text(dc, a->font_small, (RECT){dx + ui_px(a, 14), dc_r.top + ui_px(a, 144), dr, dc_r.bottom - ui_px(a, 8)}, tech, a->pal.muted, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        }
    } else {
        ui_draw_text(dc, a->font, (RECT){dx, dc_r.top + ui_px(a, 44), dr, dc_r.top + ui_px(a, 70)}, L"Select or connect a device to inspect capabilities.", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    }

    /* Right Card: Nearby wireless phones (extra 6 DIP inner row inset matching target) */
    RECT rc = a->dev_right_card;
    ui_fill_rect(dc, &rc, a->pal.surface);
    ui_draw_border(a, dc, rc, a->pal.border);
    RECT rh_t = {rc.left + pad, rc.top + pad, rc.right - ui_px(a, 200), rc.top + pad + ui_px(a, 30)};
    ui_draw_text(dc, a->heading, rh_t, L"Nearby wireless phones", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

    int wy = ui_px(a, g_lay.wl_list_y);
    int row_in = pad + ui_px(a, 6);
    int rgt = rc.right - row_in;
    if (a->view && a->view->phone_count > 0) {
        for (int i = 0; i < a->view->phone_count; i++) {
            const MdnsPhone *ph = &a->view->phones[i];
            int row_h = ui_px(a, 55);
            bool can_conn = ph->has_connect && !ph->connect_ambiguous && !ph->already_connected;
            bool en_act = !locked && !a->view->op_pair_connect && !ph->already_connected;
            const wchar_t *act_lbl = ph->already_connected ? L"Connected" : can_conn ? L"Connect" : L"Pair & Connect";
            int btn_w = ph->already_connected ? ui_px(a, 84) : can_conn ? ui_px(a, 70) : ui_px(a, 111);
            RECT act_r = {rgt - btn_w, wy + ui_px(a, 7), rgt, wy + ui_px(a, 37)};
            RECT pill_r = {act_r.left - ui_px(a, 42) - ui_px(a, 8), wy + ui_px(a, 12), act_r.left - ui_px(a, 8), wy + ui_px(a, 33)};
            RECT nm_r = {rc.left + row_in, wy + ui_px(a, 6), pill_r.left - ui_px(a, 8), wy + ui_px(a, 27)};
            RECT sub_r = {rc.left + row_in, wy + ui_px(a, 28), pill_r.left - ui_px(a, 8), wy + ui_px(a, 48)};

            wchar_t nm[256]; utf8_to_wide(ph->name, nm, 256);
            ui_draw_text(dc, a->font, nm_r, nm, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            const wchar_t *sub = ph->already_connected ? L"Already connected" : ph->connect_ambiguous ? L"Multiple ports — use Manual IP:port" : can_conn ? L"Available" : L"Pairing available";
            ui_draw_text(dc, a->font_small, sub_r, sub, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            ui_draw_badge(a, dc, pill_r, L"Wi-Fi", a->pal.text, a->pal.surface_alt, a->pal.border);

            int hi_act = g_hit_count; add_hit(DEV_HIT_WL_ACTION, i, act_r, en_act);
            paint_inline_btn(a, dc, act_r, act_lbl, en_act, g_hot_hit == hi_act, g_pressed_hit == hi_act, true);

            wy += row_h;
            if (is_dev_pin_target(a, ph)) {
                if (a->pin_error[0]) {
                    RECT er = {rc.left + row_in, wy + ui_px(a, 32), rgt, wy + ui_px(a, 48)};
                    ui_draw_text(dc, a->font_small, er, a->pin_error, a->pal.error, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
                }
                wy += ui_px(a, a->pin_error[0] ? 52 : 38);
            }
        }
    } else {
        RECT emp = {rc.left + row_in, wy, rgt, wy + ui_px(a, 26)};
        ui_draw_text(dc, a->font, emp, L"No nearby wireless phones discovered.", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    }
}

bool devices_page_mouse(AppUI *a, HWND h, UINT m, WPARAM w, LPARAM l) {
    (void)w;
    if (m == WM_MOUSEMOVE) {
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        int found = -1;
        for (int i = g_hit_count - 1; i >= 0; i--) if (PtInRect(&g_hits[i].rect, pt)) { found = i; break; }
        if (found != g_hot_hit) { g_hot_hit = found; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0}; TrackMouseEvent(&t);
        return false;
    }
    if (m == WM_MOUSELEAVE) {
        if (g_hot_hit != -1) { g_hot_hit = -1; InvalidateRect(h, NULL, FALSE); }
        return false;
    }
    if (m == WM_LBUTTONDOWN) {
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        g_pressed_hit = -1;
        for (int i = g_hit_count - 1; i >= 0; i--) {
            if (g_hits[i].enabled && PtInRect(&g_hits[i].rect, pt)) { g_pressed_hit = i; break; }
        }
        if (g_pressed_hit >= 0) { SetCapture(h); InvalidateRect(h, NULL, FALSE); return true; }
        return false;
    }
    if (m == WM_LBUTTONUP) {
        if (GetCapture() == h) ReleaseCapture();
        int pressed = g_pressed_hit; g_pressed_hit = -1;
        InvalidateRect(h, NULL, FALSE);
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (pressed < 0 || pressed >= g_hit_count || !PtInRect(&g_hits[pressed].rect, pt) || !g_hits[pressed].enabled) return false;
        DevHit hit = g_hits[pressed];
        if (hit.kind == DEV_HIT_ROW && hit.index < a->view->devices.count) {
            a->inspected = a->view->devices.items[hit.index];
            InvalidateRect(h, NULL, FALSE);
            return true;
        }
        if (hit.kind == DEV_HIT_SELECT && hit.index < a->view->devices.count) {
            Device d = a->view->devices.items[hit.index];
            a->inspected = d;
            ui_select_device(a, &d);
            return true;
        }
        if (hit.kind == DEV_HIT_PROBE && hit.index < a->view->devices.count) {
            Device d = a->view->devices.items[hit.index];
            a->inspected = d;
            if (!same_device(&d, &a->selected)) ui_select_device(a, &d);
            else { a->caps_key[0] = 0; a->probe_revision = a->view->probe_revision; a->probing = true; ui_send(a, N_PROBE); }
            return true;
        }
        if (hit.kind == DEV_HIT_DISCONNECT && hit.index < a->view->devices.count) {
            const Device *d = &a->view->devices.items[hit.index];
            NativeCommand *c = calloc(1, sizeof(*c));
            if (c) { c->action = N_DISCONNECT; utf8_to_wide(d->serial, c->address, 320); if (a->manager) native_manager_send(a->manager, c); free(c); }
            return true;
        }
        if (hit.kind == DEV_HIT_WL_ACTION && hit.index < a->view->phone_count) {
            const MdnsPhone *ph = &a->view->phones[hit.index];
            if (ph->has_connect && !ph->connect_ambiguous) {
                NativeCommand *c = calloc(1, sizeof(*c));
                if (c) { c->action = N_CONNECT; utf8_to_wide(ph->connect_address, c->address, 320); if (a->manager) native_manager_send(a->manager, c); free(c); }
            } else if (ph->has_pair) {
                a->pin_error[0] = 0;
                if (is_dev_pin_target(a, ph)) a->pin_phone_id[0] = 0;
                else awm_copy(a->pin_phone_id, sizeof(a->pin_phone_id), ph->pair_address);
                ui_layout(a);
                if (a->pin_phone_id[0]) SetFocus(a->controls[UI_DEV_PIN_EDIT]);
            } else {
                a->dev_manual_open = true;
                ui_layout(a);
            }
            return true;
        }
    }
    return false;
}

void devices_page_update(AppUI *a, bool devices_changed) {
    bool locked = ui_capture_locked(a);
    ui_enable(a->controls[UI_DEV_REFRESH], !a->view->op_discover);
    ui_enable(a->controls[UI_DEV_WL_REFRESH], !a->view->op_pair_connect && a->view->features.adb_mdns);
    ui_enable(a->controls[UI_DEV_WL_QR], !locked && !a->view->op_pair_connect && a->view->features.adb_pair && a->view->features.adb_mdns);
    ui_enable(a->controls[UI_PAIR], !locked && !a->view->op_pair_connect && a->view->features.adb_pair);
    ui_enable(a->controls[UI_CONNECT], !locked && !a->view->op_pair_connect);
    ui_enable(a->controls[UI_DISCONNECT], !locked && !a->view->op_pair_connect);
    bool phones_changed = (a->view->phone_count != a->last_phone_count);
    a->last_phone_count = a->view->phone_count;
    if (devices_changed || phones_changed) {
        RECT pr; GetClientRect(a->pages[1], &pr);
        if (pr.right > 0 && pr.bottom > 0) devices_page_layout(a, ui_dip(a, pr.right), ui_dip(a, pr.bottom));
    }
    if (a->devices_content) InvalidateRect(a->devices_content, NULL, FALSE);
}

bool devices_page_command(AppUI *a, int id, int code) {
    (void)code;
    if (id == UI_DEV_REFRESH) { ui_send(a, N_REFRESH); return true; }
    if (id == UI_DEV_WL_REFRESH) { ui_send(a, N_MDNS); return true; }
    if (id == UI_DEV_WL_QR) { qr_popup_open(a, a->controls[UI_DEV_WL_QR]); return true; }
    if (id == UI_DEV_DETAILS_TOGGLE) { a->dev_details_open = !a->dev_details_open; ui_layout(a); return true; }
    if (id == UI_DEV_USB_TOGGLE) { a->dev_usb_open = !a->dev_usb_open; ui_layout(a); return true; }
    if (id == UI_DEV_MANUAL_TOGGLE) { a->dev_manual_open = !a->dev_manual_open; ui_layout(a); return true; }
    if (id == UI_DEV_PIN_CANCEL) { a->pin_phone_id[0] = 0; a->pin_error[0] = 0; ui_set(a->controls[UI_DEV_PIN_EDIT], L""); ui_layout(a); return true; }
    if (id == UI_DEV_PIN_SUBMIT && a->pin_phone_id[0]) {
        wchar_t code_buf[16] = L""; GetWindowTextW(a->controls[UI_DEV_PIN_EDIT], code_buf, 16);
        if (!valid_pairing_code(code_buf)) {
            awm_wcopy(a->pin_error, 128, L"Enter the 6-digit pairing code shown on your phone.");
            ui_layout(a);
            SetFocus(a->controls[UI_DEV_PIN_EDIT]);
            return true;
        }
        const MdnsPhone *ph = NULL;
        for (int i = 0; i < a->view->phone_count; i++) if (is_dev_pin_target(a, &a->view->phones[i])) { ph = &a->view->phones[i]; break; }
        if (ph) {
            NativeCommand *c = calloc(1, sizeof(*c));
            if (c) {
                c->action = N_PAIR;
                utf8_to_wide(ph->pair_address, c->address, 320);
                if (ph->has_connect && !ph->connect_ambiguous) utf8_to_wide(ph->connect_address, c->connect_address, 320);
                awm_wcopy(c->code, 16, code_buf);
                if (a->manager) native_manager_send(a->manager, c);
                SecureZeroMemory(c, sizeof(*c)); free(c);
            }
        }
        SecureZeroMemory(code_buf, sizeof(code_buf));
        ui_set(a->controls[UI_DEV_PIN_EDIT], L"");
        a->pin_phone_id[0] = 0; a->pin_error[0] = 0;
        ui_layout(a);
        return true;
    }
    if (id == UI_PAIR || id == UI_CONNECT || id == UI_DISCONNECT) {
        NativeCommand *c = calloc(1, sizeof(*c)); if (!c) return true;
        c->action = id == UI_PAIR ? N_PAIR : id == UI_CONNECT ? N_CONNECT : N_DISCONNECT;
        GetWindowTextW(a->controls[id == UI_PAIR ? UI_PAIR_ADDRESS : UI_CONNECT_ADDRESS], c->address, 320);
        if (id == UI_PAIR) {
            GetWindowTextW(a->controls[UI_PAIR_CODE], c->code, 16);
            GetWindowTextW(a->controls[UI_CONNECT_ADDRESS], c->connect_address, 320);
        }
        if (a->manager) native_manager_send(a->manager, c);
        SecureZeroMemory(c, sizeof(*c)); free(c);
        if (id == UI_PAIR) ui_set(a->controls[UI_PAIR_CODE], L"");
        return true;
    }
    return false;
}
