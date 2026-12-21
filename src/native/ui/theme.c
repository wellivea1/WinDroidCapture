#include "app_ui.h"
#include <dwmapi.h>
#include <uxtheme.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <windowsx.h>
#include <wchar.h>
#include <math.h>

int ui_px(const AppUI *a, int dip) { return MulDiv(dip, (int)(a && a->dpi ? a->dpi : 96), 96); }
int ui_dip(const AppUI *a, int pixels) { return MulDiv(pixels, 96, (int)(a && a->dpi ? a->dpi : 96)); }

/* Exact 22-token palettes verified against specs/style.css (0x00BBGGRR). */
void ui_palette_fill(ThemePalette *p, bool dark, bool hc) {
    if (hc && dark) {
        p->bg = 0x00000000; p->surface = 0x00000000; p->surface_alt = 0x00000000; p->nav = 0x00000000;
        p->text = 0x00FFFFFF; p->muted = 0x00E6E6E6;
        p->border = 0x00FFFFFF; p->control_border = 0x00FFFFFF;
        p->accent = 0x0000FFFF; p->on_accent = 0x00000000; p->accent_hover = 0x0000FFFF; p->accent_pressed = 0x00FFFFFF;
        p->hover = 0x00242424; p->pressed = 0x00383838; p->focus = 0x00FFFF00;
        p->warning = 0x0080FFFF; p->success = 0x0080FF80; p->info = 0x00FFDF80; p->error = 0x009999FF;
        p->preview = 0x00000000; p->preview_text = 0x00FFFFFF; p->meter_track = 0x00000000;
    } else if (hc) {
        p->bg = 0x00FFFFFF; p->surface = 0x00FFFFFF; p->surface_alt = 0x00FFFFFF; p->nav = 0x00FFFFFF;
        p->text = 0x00000000; p->muted = 0x00202020;
        p->border = 0x00000000; p->control_border = 0x00000000;
        p->accent = 0x00913F00; p->on_accent = 0x00FFFFFF; p->accent_hover = 0x00913F00; p->accent_pressed = 0x00000000;
        p->hover = 0x00E0E0E0; p->pressed = 0x00C8C8C8; p->focus = 0x00000000;
        p->warning = 0x00004068; p->success = 0x00005A00; p->info = 0x00913F00; p->error = 0x00000090;
        p->preview = 0x00000000; p->preview_text = 0x00FFFFFF; p->meter_track = 0x00FFFFFF;
    } else if (dark) {
        p->bg = 0x001E1B19; p->surface = 0x002C2825; p->surface_alt = 0x00272320; p->nav = 0x00151210;
        p->text = 0x00EDEAE8; p->muted = 0x00B0A69E;
        p->border = 0x00544C46; p->control_border = 0x00988B80;
        p->accent = 0x00B85F00; p->on_accent = 0x00FFFFFF; p->accent_hover = 0x00C96B09; p->accent_pressed = 0x00874800;
        p->hover = 0x003B3530; p->pressed = 0x00433B34; p->focus = 0x00FFB773;
        p->warning = 0x0059BDF4; p->success = 0x008DDF6B; p->info = 0x00FFB773; p->error = 0x007D7DFF;
        p->preview = 0x00000000; p->preview_text = 0x00DCDCDC; p->meter_track = 0x00403A34;
    } else {
        p->bg = 0x00F3F3F3; p->surface = 0x00FFFFFF; p->surface_alt = 0x00EFECEA; p->nav = 0x00ECE8E5;
        p->text = 0x00202020; p->muted = 0x006D655F;
        p->border = 0x00CBC4BF; p->control_border = 0x00867B73;
        p->accent = 0x00B85F00; p->on_accent = 0x00FFFFFF; p->accent_hover = 0x00A65500; p->accent_pressed = 0x00874800;
        p->hover = 0x00F2EDE9; p->pressed = 0x00EBE3DC; p->focus = 0x00B85F00;
        p->warning = 0x0000578A; p->success = 0x00337313; p->info = 0x009E5A00; p->error = 0x001E26B3;
        p->preview = 0x00000000; p->preview_text = 0x00DCDCDC; p->meter_track = 0x00E6E1DC;
    }
}

void ui_fill_rect(HDC dc, const RECT *r, COLORREF color) {
    HBRUSH b = CreateSolidBrush(color);
    FillRect(dc, r, b);
    DeleteObject(b);
}

static COLORREF blend_rgb(COLORREF fg, COLORREF bg, int alpha_255) {
    int inv = 255 - alpha_255;
    int r = (GetRValue(fg) * alpha_255 + GetRValue(bg) * inv + 127) / 255;
    int g = (GetGValue(fg) * alpha_255 + GetGValue(bg) * inv + 127) / 255;
    int b = (GetBValue(fg) * alpha_255 + GetBValue(bg) * inv + 127) / 255;
    return RGB(r, g, b);
}

void ui_draw_border(const AppUI *a, HDC dc, RECT r, COLORREF color) {
    int edge = ui_px(a, 1); if (edge < 1) edge = 1;
    RECT top = {r.left, r.top, r.right, r.top + edge};
    RECT bot = {r.left, r.bottom - edge, r.right, r.bottom};
    RECT lft = {r.left, r.top, r.left + edge, r.bottom};
    RECT rgt = {r.right - edge, r.top, r.right, r.bottom};
    ui_fill_rect(dc, &top, color); ui_fill_rect(dc, &bot, color);
    ui_fill_rect(dc, &lft, color); ui_fill_rect(dc, &rgt, color);
}

/* Crisp flat surface with subtle 1-2px antialiased corner softening matching GTK/CSS 2px radius */
void ui_draw_round_rect(const AppUI *a, HDC dc, RECT r, COLORREF fill, COLORREF border, COLORREF outer_bg) {
    ui_fill_rect(dc, &r, fill);
    ui_draw_border(a, dc, r, border);
    if (r.right - r.left >= 6 && r.bottom - r.top >= 6) {
        COLORREF corner_outer = blend_rgb(border, outer_bg, 64);
        COLORREF corner_inner = blend_rgb(border, fill, 180);
        SetPixelV(dc, r.left, r.top, corner_outer);
        SetPixelV(dc, r.right - 1, r.top, corner_outer);
        SetPixelV(dc, r.left, r.bottom - 1, corner_outer);
        SetPixelV(dc, r.right - 1, r.bottom - 1, corner_outer);
        SetPixelV(dc, r.left + 1, r.top + 1, corner_inner);
        SetPixelV(dc, r.right - 2, r.top + 1, corner_inner);
        SetPixelV(dc, r.left + 1, r.bottom - 2, corner_inner);
        SetPixelV(dc, r.right - 2, r.bottom - 2, corner_inner);
    }
}

void ui_draw_rule(HDC dc, int x, int y, int end, COLORREF color, bool vertical) {
    RECT r = vertical ? (RECT){x, y, x + 1, end} : (RECT){x, y, end, y + 1};
    ui_fill_rect(dc, &r, color);
}

void ui_draw_text(HDC dc, HFONT font, RECT r, const wchar_t *text, COLORREF color, UINT flags) {
    HFONT old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &r, flags);
    SelectObject(dc, old);
}

void ui_draw_dot_on(HDC dc, int x, int y, int d, COLORREF color, COLORREF bg) {
    /* Smooth 4x4 supersampled antialiased circular dot matching Cairo/GTK crisp circles */
    if (d < 4) d = 4;
    double cx = (double)d * 0.5, cy = (double)d * 0.5, rad = (double)d * 0.5;
    for (int py = 0; py < d; py++) {
        for (int px = 0; px < d; px++) {
            int hits = 0;
            for (int sy = 0; sy < 4; sy++) {
                double dy = ((double)py + (sy + 0.5) * 0.25) - cy;
                for (int sx = 0; sx < 4; sx++) {
                    double dx = ((double)px + (sx + 0.5) * 0.25) - cx;
                    if (dx * dx + dy * dy <= rad * rad) hits++;
                }
            }
            if (hits == 16) SetPixelV(dc, x + px, y + py, color);
            else if (hits > 0) SetPixelV(dc, x + px, y + py, blend_rgb(color, bg, (hits * 255) / 16));
        }
    }
}

void ui_draw_dot(HDC dc, int x, int y, int d, COLORREF color) {
    COLORREF bg = GetPixel(dc, x, y);
    if (bg == CLR_INVALID) bg = RGB(16, 18, 21);
    ui_draw_dot_on(dc, x, y, d, color, bg);
}

void ui_draw_badge(const AppUI *a, HDC dc, RECT r, const wchar_t *text, COLORREF fg, COLORREF bg, COLORREF border) {
    ui_fill_rect(dc, &r, bg);
    ui_draw_border(a, dc, r, border);
    ui_draw_text(dc, a->font_small, r, text, fg, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
}

void ui_draw_chevron(const AppUI *a, HDC dc, RECT bounds, int dir, COLORREF color) {
    /* Crisp 10x5 downward dropdown chevron and 5x10 right-pointing disclosure arrow */
    int cx = (bounds.left + bounds.right) / 2, cy = (bounds.top + bounds.bottom) / 2;
    POINT pts[3];
    if (dir == 0) { /* down: 10x5 DIP */
        int hw = ui_px(a, 5); if (hw < 4) hw = 4;
        int hh = ui_px(a, 2); if (hh < 2) hh = 2;
        pts[0] = (POINT){cx - hw, cy - hh};
        pts[1] = (POINT){cx + hw, cy - hh};
        pts[2] = (POINT){cx, cy + hh + 1};
    } else if (dir == 1) { /* up: 10x5 DIP */
        int hw = ui_px(a, 5); if (hw < 4) hw = 4;
        int hh = ui_px(a, 2); if (hh < 2) hh = 2;
        pts[0] = (POINT){cx - hw, cy + hh};
        pts[1] = (POINT){cx + hw, cy + hh};
        pts[2] = (POINT){cx, cy - hh - 1};
    } else { /* right: 5x10 DIP disclosure */
        int hw = ui_px(a, 2); if (hw < 2) hw = 2;
        int hh = ui_px(a, 5); if (hh < 4) hh = 4;
        pts[0] = (POINT){cx - hw, cy - hh};
        pts[1] = (POINT){cx - hw, cy + hh};
        pts[2] = (POINT){cx + hw + 1, cy};
    }
    HBRUSH b = CreateSolidBrush(color), ob = SelectObject(dc, b);
    HPEN p = CreatePen(PS_SOLID, 1, color), op = SelectObject(dc, p);
    Polygon(dc, pts, 3);
    SelectObject(dc, op); SelectObject(dc, ob);
    DeleteObject(p); DeleteObject(b);
}

void ui_draw_refresh_icon(const AppUI *a, HDC dc, RECT bounds, COLORREF color) {
    /* Crisp 12x12 DIP two-arc circular refresh icon with arrowheads (replaces tiny Unicode glyph) */
    int cx = (bounds.left + bounds.right) / 2, cy = (bounds.top + bounds.bottom) / 2;
    int r = ui_px(a, 5); if (r < 4) r = 4;
    int stroke = ui_px(a, 1); if (stroke < 1) stroke = 1;
    HPEN p = CreatePen(PS_SOLID, stroke, color), op = SelectObject(dc, p);
    HBRUSH nb = GetStockObject(NULL_BRUSH), ob = SelectObject(dc, nb);
    /* Top-right to bottom-left upper arc & bottom-left to top-right lower arc */
    Arc(dc, cx - r, cy - r, cx + r + 1, cy + r + 1, cx + r, cy - 1, cx - r + 1, cy - 1);
    Arc(dc, cx - r, cy - r, cx + r + 1, cy + r + 1, cx - r, cy + 1, cx + r - 1, cy + 1);
    /* Two crisp arrowheads */
    HBRUSH fb = CreateSolidBrush(color); SelectObject(dc, fb);
    int aw = ui_px(a, 3); if (aw < 2) aw = 2;
    POINT top_arr[3] = { {cx + r + 1, cy - 1}, {cx + r - aw, cy - 1 - aw}, {cx + r - aw, cy - 1 + 1} };
    POINT bot_arr[3] = { {cx - r - 1, cy + 1}, {cx - r + aw, cy + 1 + aw}, {cx - r + aw, cy + 1 - 1} };
    Polygon(dc, top_arr, 3);
    Polygon(dc, bot_arr, 3);
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(fb); DeleteObject(p);
}

COLORREF ui_tone_color(const AppUI *a, UIStatusTone tone) {
    switch (tone) {
    case UI_TONE_READY: return a->pal.success;
    case UI_TONE_PENDING: return a->pal.info;
    case UI_TONE_WARNING: return a->pal.warning;
    case UI_TONE_FAILURE: return a->pal.error;
    default: return a->pal.muted;
    }
}

bool ui_heading_id(int id) {
    return id == UI_SOURCE_TITLE || id == UI_AUDIO_TITLE || id == UI_TRANSFORM_TITLE;
}

typedef struct ControlPaint { HDC output, dc; HBITMAP bitmap, previous; PAINTSTRUCT ps; RECT bounds; bool begun; int saved; } ControlPaint;
static bool control_begin(ControlPaint *p, HWND h, UINT message, WPARAM target) {
    memset(p, 0, sizeof(*p)); GetClientRect(h, &p->bounds);
    p->begun = message == WM_PAINT && !target;
    p->output = p->begun ? BeginPaint(h, &p->ps) : (HDC)target;
    if (!p->output) return false;
    p->dc = CreateCompatibleDC(p->output);
    p->bitmap = CreateCompatibleBitmap(p->output, p->bounds.right > 0 ? p->bounds.right : 1, p->bounds.bottom > 0 ? p->bounds.bottom : 1);
    if (p->dc && p->bitmap) p->previous = SelectObject(p->dc, p->bitmap);
    else { if (p->dc) DeleteDC(p->dc); if (p->bitmap) DeleteObject(p->bitmap); p->dc = p->output; p->bitmap = NULL; p->saved = SaveDC(p->output); }
    return true;
}
static void control_end(ControlPaint *p, HWND h) {
    if (p->bitmap) {
        BitBlt(p->output, 0, 0, p->bounds.right, p->bounds.bottom, p->dc, 0, 0, SRCCOPY);
        SelectObject(p->dc, p->previous); DeleteObject(p->bitmap); DeleteDC(p->dc);
    } else if (p->saved) RestoreDC(p->output, p->saved);
    if (p->begun) EndPaint(h, &p->ps);
}

static bool show_focus(HWND h) { return GetFocus() == h && !(SendMessageW(h, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS); }

static void draw_focus_outline(const AppUI *a, HDC dc, RECT r, bool on_accent) {
    int edge = ui_px(a, 2); if (edge < 2) edge = 2;
    COLORREF c = on_accent ? a->pal.on_accent : a->pal.focus;
    InflateRect(&r, -ui_px(a, 2), -ui_px(a, 2));
    RECT top = {r.left, r.top, r.right, r.top + edge};
    RECT bot = {r.left, r.bottom - edge, r.right, r.bottom};
    RECT lft = {r.left, r.top, r.left + edge, r.bottom};
    RECT rgt = {r.right - edge, r.top, r.right, r.bottom};
    ui_fill_rect(dc, &top, c); ui_fill_rect(dc, &bot, c);
    ui_fill_rect(dc, &lft, c); ui_fill_rect(dc, &rgt, c);
}

/* Status Strip: right-aligned 4 clickable semantic dots + category + value.
   Matches target-dark/01_capture_1120x720.png: neutral values use pal.muted, generous 20 DIP spacing,
   antialiased circular dots, and 2x2 right-aligned wrap in compact mode (<900 DIP). */
static void paint_status(AppUI *a, HDC dc, RECT bounds) {
    ui_fill_rect(dc, &bounds, a->pal.nav);
    int d = ui_px(a, 6), lead = ui_px(a, 11), col_gap = ui_px(a, a->compact_layout ? 18 : 22);
    int right_pad = ui_px(a, 4);
    HFONT use_font = a->font;
    HFONT old = SelectObject(dc, use_font);
    int cat_w[4], val_w[4], item_w[4];
    for (int i = 0; i < 4; i++) {
        SIZE cs = {0}, vs = {0};
        GetTextExtentPoint32W(dc, a->status[i].label, (int)wcslen(a->status[i].label), &cs);
        GetTextExtentPoint32W(dc, a->status[i].value, (int)wcslen(a->status[i].value), &vs);
        cat_w[i] = cs.cx + ui_px(a, 5);
        val_w[i] = vs.cx;
        item_w[i] = lead + cat_w[i] + val_w[i];
    }
    SelectObject(dc, old);

    if (a->compact_layout) {
        int c0 = item_w[0] > item_w[2] ? item_w[0] : item_w[2];
        int c1 = item_w[1] > item_w[3] ? item_w[1] : item_w[3];
        int total_w = c0 + col_gap + c1;
        int x0 = bounds.right - right_pad - total_w; if (x0 < 0) x0 = 0;
        int rh = bounds.bottom / 2;
        for (int i = 0; i < 4; i++) {
            int row = i / 2, col = i % 2;
            int x = x0 + (col ? c0 + col_gap : 0);
            int y0 = row * rh, y1 = y0 + rh;
            RECT hit = {x - ui_px(a, 4), y0, x + (col ? c1 : c0) + ui_px(a, 4), y1};
            if (a->hot_status == i) ui_fill_rect(dc, &hit, a->pal.hover);
            COLORREF tone = ui_tone_color(a, a->status[i].tone);
            ui_draw_dot_on(dc, x, y0 + (rh - d) / 2, d, tone, a->hot_status == i ? a->pal.hover : a->pal.nav);
            RECT cr = {x + lead, y0, x + lead + cat_w[i], y1};
            RECT vr = {cr.right, y0, x + (col ? c1 : c0), y1};
            ui_draw_text(dc, use_font, cr, a->status[i].label, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
            ui_draw_text(dc, use_font, vr, a->status[i].value, a->status[i].tone == UI_TONE_NEUTRAL ? a->pal.muted : tone, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            a->status[i].hit = hit;
        }
    } else {
        int total_w = item_w[0] + item_w[1] + item_w[2] + item_w[3] + 3 * col_gap;
        int x = bounds.right - right_pad - total_w; if (x < 0) x = 0;
        for (int i = 0; i < 4; i++) {
            RECT hit = {x - ui_px(a, 4), ui_px(a, 2), x + item_w[i] + ui_px(a, 4), bounds.bottom - ui_px(a, 2)};
            if (a->hot_status == i) ui_fill_rect(dc, &hit, a->pal.hover);
            COLORREF tone = ui_tone_color(a, a->status[i].tone);
            ui_draw_dot_on(dc, x, (bounds.bottom - d) / 2, d, tone, a->hot_status == i ? a->pal.hover : a->pal.nav);
            RECT cr = {x + lead, 0, x + lead + cat_w[i], bounds.bottom};
            RECT vr = {cr.right, 0, x + item_w[i], bounds.bottom};
            ui_draw_text(dc, use_font, cr, a->status[i].label, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
            ui_draw_text(dc, use_font, vr, a->status[i].value, a->status[i].tone == UI_TONE_NEUTRAL ? a->pal.muted : tone, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            a->status[i].hit = hit;
            x += item_w[i] + col_gap;
        }
    }
}

static LRESULT CALLBACK status_strip(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    AppUI *a = (AppUI *)ref; (void)id;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        ControlPaint paint;
        if (control_begin(&paint, h, m, w)) { paint_status(a, paint.dc, paint.bounds); control_end(&paint, h); }
        return 0;
    }
    if (m == WM_MOUSEMOVE) {
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        int found = -1;
        for (int i = 0; i < 4; i++) if (PtInRect(&a->status[i].hit, pt)) { found = i; break; }
        if (found != a->hot_status) { a->hot_status = found; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0}; TrackMouseEvent(&t);
        return 0;
    }
    if (m == WM_MOUSELEAVE) {
        if (a->hot_status != -1) { a->hot_status = -1; InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    if (m == WM_LBUTTONUP) {
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        static const int target_page[4] = {1, 0, 2, 2};
        for (int i = 0; i < 4; i++) {
            if (PtInRect(&a->status[i].hit, pt)) { ui_switch_page(a, target_page[i]); break; }
        }
        return 0;
    }
    if (m == WM_SETCURSOR) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
    LRESULT r = DefSubclassProc(h, m, w, l);
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, status_strip, 8);
    return r;
}

static LRESULT CALLBACK navigation(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    AppUI *a = (AppUI *)ref; (void)id;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        ControlPaint paint; if (!control_begin(&paint, h, m, w)) return 0;
        HDC dc = paint.dc; RECT client = paint.bounds;
        ui_fill_rect(dc, &client, a->pal.nav);
        int current = TabCtrl_GetCurSel(h);
        int count = TabCtrl_GetItemCount(h);
        for (int i = 0; i < count; i++) {
            RECT r; TabCtrl_GetItemRect(h, i, &r);
            r.top = 0; r.bottom = client.bottom - 1;
            if (i == 0) r.left = 0;
            wchar_t name[80] = L""; TCITEMW t = {0}; t.mask = TCIF_TEXT; t.pszText = name; t.cchTextMax = 80;
            TabCtrl_GetItem(h, i, &t);
            bool active = (i == current);
            bool hot = (!active && a->hot_tab == i);
            ui_fill_rect(dc, &r, active ? a->pal.accent : hot ? a->pal.hover : a->pal.nav);
            if (!active) {
                ui_draw_rule(dc, r.left, r.top, r.right, a->pal.border, false);
                if (i == 0) ui_draw_rule(dc, r.left, r.top, r.bottom, a->pal.border, true);
                ui_draw_rule(dc, r.right - 1, r.top, r.bottom, a->pal.border, true);
            } else {
                ui_draw_border(a, dc, r, a->pal.accent);
            }
            ui_draw_text(dc, a->font_med, r, name, active ? a->pal.on_accent : a->pal.text,
                         DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
            if (active && show_focus(h)) draw_focus_outline(a, dc, r, true);
        }
        ui_draw_rule(dc, 0, client.bottom - 1, client.right, a->pal.border, false);
        control_end(&paint, h); return 0;
    }
    if (m == WM_MOUSEMOVE) {
        TCHITTESTINFO hi = {{GET_X_LPARAM(l), GET_Y_LPARAM(l)}, 0};
        int idx = TabCtrl_HitTest(h, &hi);
        if (idx != a->hot_tab) { a->hot_tab = idx; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0}; TrackMouseEvent(&t);
    } else if (m == WM_MOUSELEAVE) {
        if (a->hot_tab != -1) { a->hot_tab = -1; InvalidateRect(h, NULL, FALSE); }
    }
    LRESULT r = DefSubclassProc(h, m, w, l);
    if (m == TCM_SETCURSEL || m == TCM_SETCURFOCUS || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_KEYDOWN || m == WM_LBUTTONUP) InvalidateRect(h, NULL, FALSE);
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, navigation, 1);
    return r;
}

static LRESULT CALLBACK combo_face(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    AppUI *a = (AppUI *)ref; (void)id;
    if (m == WM_MOUSEWHEEL && !SendMessageW(h, CB_GETDROPPEDSTATE, 0, 0)) {
        HWND parent = GetParent(h);
        if (parent == a->property_content) return SendMessageW(a->inspector_panel, m, w, l);
        if (parent == a->settings_content) return SendMessageW(a->pages[2], m, w, l);
        if (h == a->controls[UI_LOG]) return SendMessageW(a->pages[3], m, w, l);
    }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        ControlPaint paint; if (!control_begin(&paint, h, m, w)) return 0;
        HDC dc = paint.dc; RECT r = paint.bounds;
        bool disabled = !IsWindowEnabled(h), focused = show_focus(h), hot = (a->hot_ctrl == h);
        int cid = GetDlgCtrlID(h);
        bool invalid = (cid > 0 && cid < 256 && a->ctrl_invalid[cid]);
        COLORREF fill = disabled ? a->pal.bg : hot ? a->pal.hover : a->pal.surface;
        COLORREF brd = invalid ? a->pal.error : focused ? a->pal.focus : disabled ? a->pal.border : a->pal.control_border;
        ui_fill_rect(dc, &r, fill);
        ui_draw_border(a, dc, r, brd);
        RECT arrow = {r.right - ui_px(a, 28), r.top, r.right - ui_px(a, 6), r.bottom};
        wchar_t name[512] = L""; GetWindowTextW(h, name, 512);
        RECT text = {r.left + ui_px(a, 9), r.top, arrow.left - ui_px(a, 4), r.bottom};
        ui_draw_text(dc, a->font, text, name, disabled ? a->pal.muted : a->pal.text,
                     DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        ui_draw_chevron(a, dc, arrow, 0, disabled ? a->pal.muted : a->pal.text);
        if (focused) draw_focus_outline(a, dc, r, false);
        control_end(&paint, h); return 0;
    }
    if (m == WM_MOUSEMOVE) {
        if (a->hot_ctrl != h) { a->hot_ctrl = h; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0}; TrackMouseEvent(&t);
    } else if (m == WM_MOUSELEAVE) {
        if (a->hot_ctrl == h) { a->hot_ctrl = NULL; InvalidateRect(h, NULL, FALSE); }
    }
    LRESULT r = DefSubclassProc(h, m, w, l);
    if (m == CB_SETCURSEL || m == WM_ENABLE || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_KEYUP || m == WM_LBUTTONUP) InvalidateRect(h, NULL, FALSE);
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, combo_face, 2);
    return r;
}

static LRESULT CALLBACK checkbox(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    AppUI *a = (AppUI *)ref; (void)id;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        ControlPaint paint; if (!control_begin(&paint, h, m, w)) return 0;
        HDC dc = paint.dc; RECT r = paint.bounds;
        HWND parent = GetParent(h);
        COLORREF bg = (parent == a->property_content || parent == a->settings_content || parent == a->devices_content) ? a->pal.surface
                    : (parent == a->controls[UI_OUTPUT_STRIP]) ? a->pal.surface_alt : a->pal.bg;
        ui_fill_rect(dc, &r, bg);
        bool disabled = !IsWindowEnabled(h), checked = SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED, focused = show_focus(h);
        int sz = ui_px(a, 16);
        RECT box = {0, (r.bottom - sz) / 2, sz, (r.bottom + sz) / 2};
        ui_fill_rect(dc, &box, checked && !disabled ? a->pal.accent : disabled ? a->pal.bg : a->pal.surface);
        ui_draw_border(a, dc, box, checked && !disabled ? a->pal.accent : disabled ? a->pal.border : a->pal.control_border);
        if (checked) {
            HPEN p = CreatePen(PS_SOLID, ui_px(a, 2) > 1 ? ui_px(a, 2) : 2, disabled ? a->pal.muted : a->pal.on_accent), op = SelectObject(dc, p);
            MoveToEx(dc, box.left + ui_px(a, 3), box.top + ui_px(a, 8), NULL);
            LineTo(dc, box.left + ui_px(a, 6), box.top + ui_px(a, 11));
            LineTo(dc, box.left + ui_px(a, 12), box.top + ui_px(a, 4));
            SelectObject(dc, op); DeleteObject(p);
        }
        wchar_t name[256] = L""; GetWindowTextW(h, name, 256);
        RECT tr = {sz + ui_px(a, 10), 0, r.right, r.bottom};
        ui_draw_text(dc, a->font, tr, name, disabled ? a->pal.muted : a->pal.text,
                     DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        if (focused) draw_focus_outline(a, dc, r, false);
        control_end(&paint, h); return 0;
    }
    LRESULT r = DefSubclassProc(h, m, w, l);
    if (m == BM_SETCHECK || m == WM_ENABLE || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_KEYUP || m == WM_LBUTTONUP) InvalidateRect(h, NULL, FALSE);
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, checkbox, 3);
    return r;
}

static void paint_button(AppUI *a, HWND h, HDC dc, RECT r, bool pressed, bool focused) {
    int cid = GetDlgCtrlID(h);
    UiButtonKind kind = (cid > 0 && cid < 256) ? a->btn_kind[cid] : BTN_STANDARD;
    bool checked = (cid > 0 && cid < 256) ? a->btn_checked[cid] : false;
    bool disabled = !IsWindowEnabled(h), hot = (a->hot_ctrl == h);
    wchar_t text[512] = L""; GetWindowTextW(h, text, 512);

    if (kind == BTN_DISCLOSURE) {
        HWND parent = GetParent(h);
        COLORREF bg = (parent == a->property_content || parent == a->devices_content || parent == a->settings_content) ? a->pal.surface : a->pal.bg;
        if (hot && !disabled) bg = a->pal.hover;
        ui_fill_rect(dc, &r, bg);
        RECT chev = {r.left, r.top, r.left + ui_px(a, 16), r.bottom};
        ui_draw_chevron(a, dc, chev, checked ? 0 : 2, disabled ? a->pal.muted : a->pal.text);
        RECT tr = {chev.right + ui_px(a, 2), r.top, r.right, r.bottom};
        ui_draw_text(dc, a->font_med, tr, text, disabled ? a->pal.muted : a->pal.text,
                     DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        if (focused) draw_focus_outline(a, dc, r, false);
        return;
    }

    if (kind == BTN_FLAT) {
        HWND parent = GetParent(h);
        COLORREF bg = (parent == a->devices_content || parent == a->settings_content) ? a->pal.surface : a->pal.bg;
        if (pressed && !disabled) bg = a->pal.pressed;
        else if (hot && !disabled) bg = a->pal.hover;
        ui_fill_rect(dc, &r, bg);
        if (cid == UI_CAPTURE_REFRESH) {
            ui_draw_refresh_icon(a, dc, r, disabled ? a->pal.muted : a->pal.text);
        } else {
            ui_draw_text(dc, a->font, r, text, disabled ? a->pal.muted : a->pal.text,
                         DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
        }
        if (focused) draw_focus_outline(a, dc, r, false);
        return;
    }

    if (kind == BTN_CHOOSER) {
        COLORREF fill = disabled ? a->pal.bg : pressed ? a->pal.pressed : hot ? a->pal.hover : a->pal.surface;
        COLORREF brd = focused ? a->pal.focus : disabled ? a->pal.border : a->pal.control_border;
        ui_fill_rect(dc, &r, fill);
        ui_draw_border(a, dc, r, brd);
        RECT arrow = {r.right - ui_px(a, 28), r.top, r.right - ui_px(a, 6), r.bottom};
        ui_draw_chevron(a, dc, arrow, 0, disabled ? a->pal.muted : a->pal.text);
        /* Split "Pixel 9 Pro · USB · Authorized" so primary name is normal text and route is muted inline. */
        RECT tr = {r.left + ui_px(a, 9), r.top, arrow.left - ui_px(a, 4), r.bottom};
        wchar_t *sep = wcsstr(text, L" · ");
        if (sep && !disabled) {
            wchar_t head[256]; size_t hl = (size_t)(sep - text); if (hl >= 256) hl = 255;
            memcpy(head, text, hl * sizeof(wchar_t)); head[hl] = 0;
            HFONT old = SelectObject(dc, a->font); SIZE sz = {0}; GetTextExtentPoint32W(dc, head, (int)hl, &sz); SelectObject(dc, old);
            RECT hr = tr; if (hr.left + sz.cx < hr.right) hr.right = hr.left + sz.cx;
            ui_draw_text(dc, a->font, hr, head, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            RECT sr = {hr.right, tr.top, tr.right, tr.bottom};
            if (sr.right > sr.left + 8) ui_draw_text(dc, a->font, sr, sep, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        } else {
            ui_draw_text(dc, a->font, tr, text, disabled ? a->pal.muted : (a->selected.serial[0] ? a->pal.text : a->pal.muted),
                         DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
        if (focused) draw_focus_outline(a, dc, r, false);
        return;
    }

    bool accent = (kind == BTN_PRIMARY && !disabled && checked) || ((kind == BTN_SEGMENT_LEFT || kind == BTN_SEGMENT_RIGHT) && checked) || (kind == BTN_STANDARD && cid == UI_DIAG_TRACE && checked);
    COLORREF fill = accent ? (disabled ? a->pal.border : pressed ? a->pal.accent_pressed : hot ? a->pal.accent_hover : a->pal.accent)
                  : disabled ? a->pal.bg : pressed ? a->pal.pressed : hot ? a->pal.hover : a->pal.surface;
    COLORREF brd = accent ? (disabled ? a->pal.border : pressed ? a->pal.accent_pressed : hot ? a->pal.accent_hover : a->pal.accent)
                 : kind == BTN_DESTRUCTIVE && !disabled ? a->pal.error
                 : focused ? a->pal.focus : disabled ? a->pal.border : a->pal.control_border;
    COLORREF fg = accent ? a->pal.on_accent : disabled ? a->pal.muted : kind == BTN_DESTRUCTIVE ? a->pal.error : a->pal.text;
    ui_fill_rect(dc, &r, fill);
    ui_draw_border(a, dc, r, brd);
    /* Prevent inactive linked segment from drawing a gray left border over active Camera segment */
    if (kind == BTN_SEGMENT_RIGHT && !checked && a->btn_checked[UI_SRC_CAMERA]) {
        ui_fill_rect(dc, &(RECT){r.left, r.top, r.left + ui_px(a, 1), r.bottom}, fill);
        ui_fill_rect(dc, &(RECT){r.left, r.top, r.left + ui_px(a, 1), r.top + ui_px(a, 1)}, brd);
        ui_fill_rect(dc, &(RECT){r.left, r.bottom - ui_px(a, 1), r.left + ui_px(a, 1), r.bottom}, brd);
    } else if (kind == BTN_SEGMENT_LEFT && !checked && a->btn_checked[UI_SRC_SCREEN]) {
        ui_fill_rect(dc, &(RECT){r.right - ui_px(a, 1), r.top, r.right, r.bottom}, fill);
        ui_fill_rect(dc, &(RECT){r.right - ui_px(a, 1), r.top, r.right, r.top + ui_px(a, 1)}, brd);
        ui_fill_rect(dc, &(RECT){r.right - ui_px(a, 1), r.bottom - ui_px(a, 1), r.right, r.bottom}, brd);
    }

    HFONT use_font = (kind == BTN_COMPACT) ? a->font : (accent || kind == BTN_PRIMARY) ? a->font_med : a->font;
    RECT caption = {r.left + ui_px(a, 8), r.top, r.right - ui_px(a, 8), r.bottom};
    if (cid == UI_ZOOM_MENU || cid == UI_DEV_WL_QR) {
        RECT arrow = {r.right - ui_px(a, 24), r.top, r.right - ui_px(a, 6), r.bottom};
        caption.right = arrow.left;
        ui_draw_chevron(a, dc, arrow, 0, fg);
        ui_draw_text(dc, use_font, caption, text, fg, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    } else {
        ui_draw_text(dc, use_font, caption, text, fg, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    if (focused) draw_focus_outline(a, dc, r, accent);
}

static LRESULT CALLBACK button_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    AppUI *a = (AppUI *)ref; (void)id;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        ControlPaint paint; if (!control_begin(&paint, h, m, w)) return 0;
        paint_button(a, h, paint.dc, paint.bounds, (SendMessageW(h, BM_GETSTATE, 0, 0) & BST_PUSHED) != 0, show_focus(h));
        control_end(&paint, h); return 0;
    }
    if (m == WM_MOUSEMOVE) {
        if (a->hot_ctrl != h) { a->hot_ctrl = h; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0}; TrackMouseEvent(&t);
    } else if (m == WM_MOUSELEAVE) {
        if (a->hot_ctrl == h) { a->hot_ctrl = NULL; InvalidateRect(h, NULL, FALSE); }
    }
    LRESULT r = DefSubclassProc(h, m, w, l);
    if (m == BM_SETSTATE || m == WM_ENABLE || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_KEYUP || m == WM_LBUTTONUP || m == WM_SETTEXT) InvalidateRect(h, NULL, FALSE);
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, button_proc, 7);
    return r;
}

/* Thin flat scrollbar matching 01_capture_1120x720.png (6 DIP slider, no chunky arrows). */
typedef struct ScrollInteraction { AppUI *ui; bool dragging, hot; int grab_offset; } ScrollInteraction;
typedef struct ScrollGeometry { RECT bounds; SCROLLINFO info; int top, bottom, travel, maximum; } ScrollGeometry;
static bool scroll_geometry(AppUI *a, HWND h, ScrollGeometry *g) {
    memset(g, 0, sizeof(*g)); GetClientRect(h, &g->bounds);
    g->info.cbSize = sizeof(g->info); g->info.fMask = SIF_ALL;
    if (!GetScrollInfo(h, SB_CTL, &g->info)) return false;
    int pad = ui_px(a, 2), track = g->bounds.bottom - 2 * pad; if (track < 1) track = 1;
    int range = g->info.nMax - g->info.nMin + 1;
    int size = range > 0 ? MulDiv((int)g->info.nPage, track, range) : track;
    int min_sz = ui_px(a, 24); if (size < min_sz) size = min_sz; if (size > track) size = track;
    g->maximum = g->info.nMax - (int)g->info.nPage + 1; if (g->maximum < g->info.nMin) g->maximum = g->info.nMin;
    g->travel = track - size;
    g->top = pad + (g->maximum > g->info.nMin ? MulDiv(g->info.nPos - g->info.nMin, g->travel, g->maximum - g->info.nMin) : 0);
    g->bottom = g->top + size;
    return true;
}
static void scroll_notify(HWND h, int code, int pos) { SendMessageW(GetParent(h), WM_VSCROLL, MAKEWPARAM(code, pos), (LPARAM)h); }

static LRESULT CALLBACK scrollbar_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    ScrollInteraction *st = (ScrollInteraction *)ref; AppUI *a = st->ui; (void)id;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        ControlPaint paint; if (!control_begin(&paint, h, m, w)) return 0;
        HWND parent = GetParent(h);
        COLORREF track_bg = (parent == a->inspector_panel || h == a->controls[UI_DIAG_VSCROLL]) ? a->pal.surface : a->pal.bg;
        ui_fill_rect(paint.dc, &paint.bounds, track_bg);
        ScrollGeometry g;
        if (scroll_geometry(a, h, &g) && g.bottom > g.top && g.maximum > g.info.nMin) {
            int w_sl = ui_px(a, 6); if (w_sl < 4) w_sl = 4;
            int left = (paint.bounds.right - w_sl) / 2;
            RECT thumb = {left, g.top, left + w_sl, g.bottom};
            COLORREF tc = (st->dragging || st->hot) ? a->pal.control_border : blend_rgb(a->pal.border, track_bg, 160);
            ui_fill_rect(paint.dc, &thumb, tc);
        }
        control_end(&paint, h); return 0;
    }
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) {
        ScrollGeometry g; if (!scroll_geometry(a, h, &g)) return 0;
        int y = GET_Y_LPARAM(l); SetCapture(h);
        if (y >= g.top && y < g.bottom) { st->dragging = true; st->grab_offset = y - g.top; }
        else scroll_notify(h, y < g.top ? SB_PAGEUP : SB_PAGEDOWN, 0);
        InvalidateRect(h, NULL, FALSE); return 0;
    }
    if (m == WM_MOUSEMOVE) {
        ScrollGeometry g; if (!scroll_geometry(a, h, &g)) return 0;
        int y = GET_Y_LPARAM(l);
        if (st->dragging && GetCapture() == h && g.travel > 0) {
            int off = y - st->grab_offset - ui_px(a, 2);
            if (off < 0) off = 0; if (off > g.travel) off = g.travel;
            int pos = g.info.nMin + MulDiv(off, g.maximum - g.info.nMin, g.travel);
            scroll_notify(h, SB_THUMBTRACK, pos);
        }
        bool hot = y >= g.top && y < g.bottom;
        if (hot != st->hot) { st->hot = hot; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0}; TrackMouseEvent(&t); return 0;
    }
    if (m == WM_MOUSELEAVE) { st->hot = false; InvalidateRect(h, NULL, FALSE); return 0; }
    if (m == WM_LBUTTONUP || m == WM_CANCELMODE || m == WM_CAPTURECHANGED) {
        st->dragging = false; if (m != WM_CAPTURECHANGED && GetCapture() == h) ReleaseCapture();
        InvalidateRect(h, NULL, FALSE); return 0;
    }
    if (m == WM_MOUSEWHEEL) { SendMessageW(GetParent(h), m, w, l); return 0; }
    LRESULT r = DefSubclassProc(h, m, w, l);
    if (m == SBM_SETSCROLLINFO || m == WM_SIZE) InvalidateRect(h, NULL, FALSE);
    if (m == WM_NCDESTROY) { RemoveWindowSubclass(h, scrollbar_proc, 5); free(st); }
    return r;
}

static LRESULT CALLBACK edit_frame(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    AppUI *a = (AppUI *)ref; (void)id;
    if (m == WM_MOUSEWHEEL) {
        HWND parent = GetParent(h);
        if (parent == a->property_content) return SendMessageW(a->inspector_panel, m, w, l);
        if (parent == a->settings_content) return SendMessageW(a->pages[2], m, w, l);
        if (h == a->controls[UI_LOG]) return SendMessageW(a->pages[3], m, w, l);
    }
    LRESULT r = DefSubclassProc(h, m, w, l);
    if (m == WM_NCPAINT) {
        HDC dc = GetWindowDC(h);
        if (dc) {
            RECT wr; GetWindowRect(h, &wr); wr.right -= wr.left; wr.bottom -= wr.top; wr.left = wr.top = 0;
            int cid = GetDlgCtrlID(h);
            bool invalid = (cid > 0 && cid < 256 && a->ctrl_invalid[cid]);
            COLORREF brd = invalid ? a->pal.error : show_focus(h) ? a->pal.focus : IsWindowEnabled(h) ? a->pal.control_border : a->pal.border;
            HBRUSH b = CreateSolidBrush(brd); FrameRect(dc, &wr, b); DeleteObject(b);
            InflateRect(&wr, -1, -1);
            HBRUSH ib = CreateSolidBrush(IsWindowEnabled(h) ? a->pal.surface : a->pal.bg); FrameRect(dc, &wr, ib); DeleteObject(ib);
            ReleaseDC(h, dc);
        }
    }
    if (m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_ENABLE) RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_FRAME);
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, edit_frame, 6);
    return r;
}

/* Custom audio input level peak meter + tabular dBFS readout */
static LRESULT CALLBACK audio_meter_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    AppUI *a = (AppUI *)ref; (void)id;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        ControlPaint paint; if (!control_begin(&paint, h, m, w)) return 0;
        HDC dc = paint.dc; RECT r = paint.bounds;
        ui_fill_rect(dc, &r, a->pal.surface);
        int val_w = ui_px(a, 64), bar_h = ui_px(a, 10);
        RECT track = {0, (r.bottom - bar_h) / 2, r.right - val_w - ui_px(a, 8), (r.bottom + bar_h) / 2};
        if (track.right > track.left + 10) {
            ui_fill_rect(dc, &track, a->pal.meter_track);
            float peak = (a->view && a->view->active && a->profile.audio) ? a->view->peak : 0.0f;
            if (peak > 0.0001f) {
                if (peak > 1.0f) peak = 1.0f;
                int fill_w = (int)((float)(track.right - track.left - 2) * peak);
                RECT bar = {track.left + 1, track.top + 1, track.left + 1 + fill_w, track.bottom - 1};
                COLORREF fc = peak > 0.92f ? a->pal.error : peak > 0.70f ? a->pal.warning : a->pal.success;
                ui_fill_rect(dc, &bar, fc);
            }
            ui_draw_border(a, dc, track, a->pal.control_border);
        }
        wchar_t db_txt[32] = L"—";
        if (a->view && a->view->active && a->profile.audio && a->view->peak > 0.0001f) {
            double db = 20.0 * log10((double)a->view->peak);
            if (db < -60.0) db = -60.0;
            swprintf(db_txt, 32, L"%.1f dBFS", db);
        }
        RECT tr = {r.right - val_w, 0, r.right, r.bottom};
        ui_draw_text(dc, a->font_small, tr, db_txt, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
        control_end(&paint, h); return 0;
    }
    LRESULT r = DefSubclassProc(h, m, w, l);
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, audio_meter_proc, 9);
    return r;
}

void ui_theme_attach(AppUI *a, HWND h, const wchar_t *cls, DWORD style) {
    if (!h) return;
    int cid = GetDlgCtrlID(h);
    if (!wcscmp(cls, L"STATIC") && cid == UI_STATUS) { SetWindowSubclass(h, status_strip, 8, (DWORD_PTR)a); return; }
    if (!wcscmp(cls, L"STATIC") && cid == UI_AUDIO_METER) { SetWindowSubclass(h, audio_meter_proc, 9, (DWORD_PTR)a); return; }
    if (!wcscmp(cls, WC_TABCONTROLW)) { SetWindowTheme(h, L"", L""); SetWindowSubclass(h, navigation, 1, (DWORD_PTR)a); }
    else if (!wcscmp(cls, L"COMBOBOX")) { SetWindowTheme(h, L"", L""); SetWindowSubclass(h, combo_face, 2, (DWORD_PTR)a); }
    else if (!wcscmp(cls, L"BUTTON") && (style & BS_TYPEMASK) == BS_AUTOCHECKBOX) SetWindowSubclass(h, checkbox, 3, (DWORD_PTR)a);
    else if (!wcscmp(cls, L"BUTTON")) SetWindowSubclass(h, button_proc, 7, (DWORD_PTR)a);
    else if (!wcscmp(cls, L"EDIT")) { SetWindowTheme(h, L"", L""); SetWindowSubclass(h, edit_frame, 6, (DWORD_PTR)a); }
    else if (!wcscmp(cls, L"SCROLLBAR")) {
        ScrollInteraction *st = calloc(1, sizeof(*st));
        if (st) { st->ui = a; SetWindowTheme(h, L"", L""); if (!SetWindowSubclass(h, scrollbar_proc, 5, (DWORD_PTR)st)) free(st); }
    }
}

void ui_theme_update(AppUI *a, unsigned mode, bool force) {
    HIGHCONTRASTW hc = {0}; hc.cbSize = sizeof(hc); SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0);
    bool high = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    DWORD light = 1, sz = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &sz);
    bool dark = (mode == 2) || (mode == 0 && !light);
    if (high) dark = (GetRValue(GetSysColor(COLOR_WINDOW)) + GetGValue(GetSysColor(COLOR_WINDOW)) + GetBValue(GetSysColor(COLOR_WINDOW))) < 384;
    if (!force && a->theme_ready && mode == a->theme_mode && dark == a->dark && high == a->high_contrast) return;
    a->theme_mode = mode; a->dark = dark; a->high_contrast = high; a->theme_ready = true;
    ui_palette_fill(&a->pal, dark, high);

    if (a->bg_brush) DeleteObject(a->bg_brush);
    if (a->surface_brush) DeleteObject(a->surface_brush);
    if (a->surface_alt_brush) DeleteObject(a->surface_alt_brush);
    if (a->nav_brush) DeleteObject(a->nav_brush);
    a->bg_brush = CreateSolidBrush(a->pal.bg);
    a->surface_brush = CreateSolidBrush(a->pal.surface);
    a->surface_alt_brush = CreateSolidBrush(a->pal.surface_alt);
    a->nav_brush = CreateSolidBrush(a->pal.nav);

    BOOL cap = dark;
    if (a->window) DwmSetWindowAttribute(a->window, DWMWA_USE_IMMERSIVE_DARK_MODE, &cap, sizeof(cap));
    if (a->receiver_dialog) DwmSetWindowAttribute(a->receiver_dialog, DWMWA_USE_IMMERSIVE_DARK_MODE, &cap, sizeof(cap));
    if (a->window) RedrawWindow(a->window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
    if (a->chooser_popup) InvalidateRect(a->chooser_popup, NULL, TRUE);
    if (a->qr_popup) InvalidateRect(a->qr_popup, NULL, TRUE);
    if (a->receiver_dialog) RedrawWindow(a->receiver_dialog, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

static void paint_outputs_strip(AppUI *a, HDC dc, RECT r) {
    ui_fill_rect(dc, &r, a->pal.surface_alt);
    ui_draw_rule(dc, 0, 0, r.right, a->pal.border, false);
    int pad_x = ui_px(a, a->compact_layout ? 8 : 12);
    RECT title_r = {pad_x, 0, pad_x + ui_px(a, 60), r.bottom};
    ui_draw_text(dc, a->heading, title_r, L"Outputs", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    int col_x = title_r.right + ui_px(a, 6);
    int d = ui_px(a, 6), lead = ui_px(a, 10);
    int st_w = ui_px(a, 118);

    RECT cbtn = {0}, mbtn = {0}, tbtn = {0};
    if (a->controls[UI_OUT_COPY_CAM]) { GetWindowRect(a->controls[UI_OUT_COPY_CAM], &cbtn); MapWindowPoints(NULL, a->controls[UI_OUTPUT_STRIP], (POINT *)&cbtn, 2); }
    if (a->controls[UI_OUT_COPY_MIC]) { GetWindowRect(a->controls[UI_OUT_COPY_MIC], &mbtn); MapWindowPoints(NULL, a->controls[UI_OUTPUT_STRIP], (POINT *)&mbtn, 2); }
    if (a->controls[UI_OUT_TEST]) { GetWindowRect(a->controls[UI_OUT_TEST], &tbtn); MapWindowPoints(NULL, a->controls[UI_OUTPUT_STRIP], (POINT *)&tbtn, 2); }

    /* Row 0: Camera aligned precisely to UI_OUT_COPY_CAM vertical bounds */
    int y0 = cbtn.bottom > cbtn.top ? cbtn.top : ui_px(a, 6);
    int h0 = cbtn.bottom > cbtn.top ? (cbtn.bottom - cbtn.top) : ui_px(a, 26);
    bool cam_ok = a->view && a->view->camera_registered;
    ui_draw_dot_on(dc, col_x, y0 + (h0 - d) / 2, d, a->pal.muted, a->pal.surface_alt);
    RECT cr = {col_x + lead, y0, col_x + lead + st_w, y0 + h0};
    ui_draw_text(dc, a->font, cr, cam_ok ? L"Camera Available" : L"Camera Unavailable", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    const wchar_t *cam_name = (a->view && a->view->camera_name[0]) ? a->view->camera_name : L"WinDroid Camera";
    RECT cnr = {cr.right + ui_px(a, 6), y0, cbtn.left > cr.right + 12 ? cbtn.left - ui_px(a, 8) : cr.right + ui_px(a, 160), y0 + h0};
    ui_draw_text(dc, a->font, cnr, cam_name, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

    /* Row 1: Mic aligned precisely to UI_OUT_COPY_MIC vertical bounds */
    int y1 = mbtn.bottom > mbtn.top ? mbtn.top : (y0 + h0 + ui_px(a, 2));
    int h1 = mbtn.bottom > mbtn.top ? (mbtn.bottom - mbtn.top) : ui_px(a, 26);
    bool mic_ok = a->view && a->view->microphone_installed;
    ui_draw_dot_on(dc, col_x, y1 + (h1 - d) / 2, d, a->pal.muted, a->pal.surface_alt);
    RECT mr = {col_x + lead, y1, col_x + lead + st_w, y1 + h1};
    ui_draw_text(dc, a->font, mr, mic_ok ? L"Mic Available" : L"Mic Unavailable", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    const wchar_t *mic_name = (a->view && a->view->microphone_name[0]) ? a->view->microphone_name : L"WinDroid Microphone";
    RECT mnr = {mr.right + ui_px(a, 6), y1, mbtn.left > mr.right + 12 ? mbtn.left - ui_px(a, 8) : mr.right + ui_px(a, 160), y1 + h1};
    ui_draw_text(dc, a->font, mnr, mic_name, mic_ok ? a->pal.text : a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

    /* Right verification status directly beneath Test input */
    if (tbtn.right > tbtn.left) {
        RECT srect = {tbtn.left - ui_px(a, 20), tbtn.bottom + ui_px(a, 2), r.right - pad_x, r.bottom - ui_px(a, 3)};
        ui_draw_text(dc, a->font_small, srect, a->receiver_summary[0] ? a->receiver_summary : L"Not checked", a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
}

static void paint_surface(AppUI *a, HWND h, HDC dc) {
    RECT r; GetClientRect(h, &r);
    if (h == a->window) {
        ui_fill_rect(dc, &r, a->pal.bg);
        int nav_h = ui_px(a, a->compact_layout ? 57 : 43);
        RECT nav = {0, 0, r.right, nav_h};
        ui_fill_rect(dc, &nav, a->pal.nav);
        ui_draw_rule(dc, 0, nav_h - 1, r.right, a->pal.border, false);
        int act_top = r.bottom - ui_px(a, a->compact_layout ? 55 : 57);
        ui_draw_rule(dc, 0, act_top, r.right, a->pal.border, false);
    } else if (h == a->controls[UI_OUTPUT_STRIP]) {
        paint_outputs_strip(a, dc, r);
    } else if (h == a->preview_panel) {
        ui_fill_rect(dc, &r, a->pal.surface);
        ui_draw_border(a, dc, r, a->pal.border);
    } else if (h == a->preview_header) {
        ui_fill_rect(dc, &r, a->pal.surface_alt);
        ui_draw_rule(dc, 0, r.bottom - 1, r.right, a->pal.border, false);
        RECT tr = {ui_px(a, 8), 0, r.right - ui_px(a, 224), r.bottom};
        ui_draw_text(dc, a->heading, tr, L"Output preview", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    } else if (h == a->preview_collapsed_bar) {
        ui_fill_rect(dc, &r, a->pal.surface_alt);
        ui_draw_border(a, dc, r, a->pal.border);
        RECT tr = {ui_px(a, 10), 0, r.right - ui_px(a, 80), r.bottom};
        ui_draw_text(dc, a->heading, tr, L"Preview hidden", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    } else if (h == a->inspector_panel) {
        ui_fill_rect(dc, &r, a->pal.surface);
        ui_draw_border(a, dc, r, a->pal.border);
    } else if (h == a->property_viewport || h == a->property_content) {
        ui_fill_rect(dc, &r, a->pal.surface);
        if (h == a->property_content) {
            /* Section dividers & right-aligned timing labels aligned cleanly to full field right edge */
            int cw = r.right;
            const int timing_ids[] = {UI_SELECTOR, UI_PRESET, UI_ORIENTATION, UI_AUDIO, UI_AUDIO_MUTE, UI_ROTATION, UI_FRAMING, UI_MIRROR};
            for (unsigned i = 0; i < ARRAYSIZE(timing_ids); i++) {
                int cid = timing_ids[i];
                HWND ctrl = a->controls[cid]; if (!ctrl || !IsWindowVisible(ctrl)) continue;
                HWND lbl = a->controls[cid + 128];
                RECT lr = {0};
                if (cid == UI_AUDIO_MUTE || cid == UI_MIRROR) { GetWindowRect(ctrl, &lr); MapWindowPoints(NULL, h, (POINT *)&lr, 2); }
                else if (lbl && IsWindowVisible(lbl)) { GetWindowRect(lbl, &lr); MapWindowPoints(NULL, h, (POINT *)&lr, 2); }
                else continue;
                bool is_live = (cid == UI_AUDIO_MUTE || cid == UI_ROTATION || cid == UI_FRAMING || cid == UI_MIRROR);
                RECT tr = {cw - ui_px(a, 64), lr.top, cw, lr.bottom};
                ui_draw_text(dc, a->font_small, tr, is_live ? L"Live" : L"Restart", is_live ? a->pal.info : a->pal.warning,
                             DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
            }
            /* Thin rules above Audio and Live Transform titles extending full field width */
            int sec_ids[] = {UI_AUDIO_TITLE, UI_TRANSFORM_TITLE};
            for (int i = 0; i < 2; i++) {
                HWND st = a->controls[sec_ids[i]];
                if (st && IsWindowVisible(st)) {
                    RECT sr; GetWindowRect(st, &sr); MapWindowPoints(NULL, h, (POINT *)&sr, 2);
                    ui_draw_rule(dc, 0, sr.top - ui_px(a, 11), cw, a->pal.border, false);
                }
            }
        }
    } else if (h == a->pages[0]) {
        ui_fill_rect(dc, &r, a->pal.bg);
        /* Draw inline toolbar labels ("Device" and "Source") in primary text color */
        if (a->controls[UI_DEVICE_BTN]) {
            RECT dr; GetWindowRect(a->controls[UI_DEVICE_BTN], &dr); MapWindowPoints(NULL, h, (POINT *)&dr, 2);
            RECT lb = {0, dr.top, dr.left - ui_px(a, 6), dr.bottom};
            ui_draw_text(dc, a->font, lb, L"Device", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        }
        if (a->controls[UI_SRC_CAMERA]) {
            RECT sr; GetWindowRect(a->controls[UI_SRC_CAMERA], &sr); MapWindowPoints(NULL, h, (POINT *)&sr, 2);
            RECT lb = {sr.left - ui_px(a, 54), sr.top, sr.left - ui_px(a, 8), sr.bottom};
            ui_draw_text(dc, a->font, lb, L"Source", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
        }
    } else if (h == a->devices_content) {
        devices_page_paint(a, dc);
    } else if (h == a->settings_content) {
        settings_page_paint(a, dc);
    } else if (h == a->settings_footer) {
        ui_fill_rect(dc, &r, a->pal.bg);
        ui_draw_rule(dc, 0, 0, r.right, a->pal.border, false);
    } else if (h == a->controls[UI_DIAG_SUMMARY]) {
        diagnostics_page_paint_summary(a, dc, r);
    } else if (h == a->controls[UI_DIAG_STAGES]) {
        diagnostics_page_paint_stages(a, dc, r);
    } else if (h == a->controls[UI_DIAG_SPLITTER]) {
        /* Clean resting gap matching 13_diagnostics_1120x720.png (no intrusive resting line) */
        ui_fill_rect(dc, &r, a->pal.bg);
    } else if (h == a->pages[3]) {
        ui_fill_rect(dc, &r, a->pal.bg);
        /* Diagnostics section headings ("Observed capture stages" and "Log") + status text */
        if (a->controls[UI_DIAG_TRACE]) {
            RECT tr; GetWindowRect(a->controls[UI_DIAG_TRACE], &tr); MapWindowPoints(NULL, h, (POINT *)&tr, 2);
            RECT st = {tr.right + ui_px(a, 8), tr.top, r.right - ui_px(a, 386), tr.bottom};
            const wchar_t *state_lbl = !a->timing_trace_on ? L"Off · Rows Not requested"
                                     : a->trace_has_rows ? L"Recording · Rows Active"
                                     : L"Recording · Waiting for stream";
            ui_draw_text(dc, a->font, st, state_lbl, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
        if (a->diag_stages_rect.bottom > a->diag_stages_rect.top) {
            RECT sh = {0, a->diag_stages_rect.top - ui_px(a, 24), r.right, a->diag_stages_rect.top - ui_px(a, 4)};
            ui_draw_text(dc, a->heading, sh, L"Observed capture stages", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        }
        if (a->diag_log_frame_rect.bottom > a->diag_log_frame_rect.top) {
            RECT lh = {0, a->diag_log_frame_rect.top - ui_px(a, 34), ui_px(a, 100), a->diag_log_frame_rect.top - ui_px(a, 4)};
            ui_draw_text(dc, a->heading, lh, L"Log", a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
            wchar_t ec[64]; swprintf(ec, 64, L"%u entries", a->view ? a->view->log_entries : 0u);
            RECT er = {lh.right, lh.top, r.right - ui_px(a, 166), lh.bottom};
            ui_draw_text(dc, a->font, er, ec, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
            ui_fill_rect(dc, &a->diag_log_frame_rect, a->pal.surface);
            ui_draw_border(a, dc, a->diag_log_frame_rect, a->pal.border);
        }
    } else {
        ui_fill_rect(dc, &r, a->pal.bg);
    }
}

bool ui_theme_message(AppUI *a, HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *result) {
    if (m == WM_ERASEBKGND) { *result = 1; return true; }
    if (m == WM_PAINT || m == WM_PRINTCLIENT) {
        ControlPaint paint;
        if (control_begin(&paint, h, m, w)) { paint_surface(a, h, paint.dc); control_end(&paint, h); }
        *result = 0; return true;
    }
    if (m == WM_CTLCOLORSTATIC || m == WM_CTLCOLOREDIT || m == WM_CTLCOLORLISTBOX || m == WM_CTLCOLORBTN || m == WM_CTLCOLORSCROLLBAR) {
        HDC dc = (HDC)w; HWND ctrl = (HWND)l;
        wchar_t cls[40] = L""; GetClassNameW(ctrl, cls, 40);
        int cid = GetDlgCtrlID(ctrl);
        bool is_edit = !_wcsicmp(cls, L"EDIT") || cid == UI_LOG || m == WM_CTLCOLORLISTBOX;
        HWND parent = GetParent(ctrl);
        bool on_surface = is_edit || parent == a->property_content || parent == a->settings_content || parent == a->devices_content;
        COLORREF fg = a->pal.text;
        if (cid == UI_NOTICE) fg = ui_tone_color(a, a->notice_tone);
        else if (cid == UI_VALIDATION_HINT) fg = a->pal.error;
        else if (cid == UI_SCREEN_HINT || cid == UI_SET_SAVE_STATUS || cid == UI_VERSIONS || cid == UI_DEV_USB_TEXT) fg = a->pal.muted;
        else if (is_edit && !IsWindowEnabled(ctrl)) fg = a->pal.muted;
        COLORREF bg = (is_edit && !IsWindowEnabled(ctrl)) ? a->pal.bg : on_surface ? a->pal.surface : a->pal.bg;
        HBRUSH br = (is_edit && !IsWindowEnabled(ctrl)) ? a->bg_brush : on_surface ? a->surface_brush : a->bg_brush;
        SetTextColor(dc, fg); SetBkColor(dc, bg);
        *result = (LRESULT)br; return true;
    }
    if (m == WM_MEASUREITEM) {
        MEASUREITEMSTRUCT *v = (MEASUREITEMSTRUCT *)l;
        if (v->CtlType == ODT_COMBOBOX) { v->itemHeight = (UINT)ui_px(a, 24); *result = TRUE; return true; }
    }
    if (m == WM_DRAWITEM) {
        DRAWITEMSTRUCT *v = (DRAWITEMSTRUCT *)l; RECT r = v->rcItem;
        if (v->CtlType == ODT_BUTTON) {
            ControlPaint paint;
            if (control_begin(&paint, v->hwndItem, WM_PRINTCLIENT, (WPARAM)v->hDC)) {
                paint_button(a, v->hwndItem, paint.dc, paint.bounds, (v->itemState & ODS_SELECTED) != 0, (v->itemState & ODS_FOCUS) && !(v->itemState & ODS_NOFOCUSRECT));
                control_end(&paint, v->hwndItem);
            }
            *result = TRUE; return true;
        }
        if (v->CtlType == ODT_COMBOBOX) {
            if (v->itemState & ODS_COMBOBOXEDIT) {
                ControlPaint paint;
                if (control_begin(&paint, v->hwndItem, WM_PRINTCLIENT, (WPARAM)v->hDC)) {
                    paint.bounds = r;
                    ui_fill_rect(paint.dc, &r, IsWindowEnabled(v->hwndItem) ? a->pal.surface : a->pal.bg);
                    control_end(&paint, v->hwndItem);
                }
                *result = TRUE; return true;
            }
            bool sel = (v->itemState & ODS_SELECTED) != 0;
            ui_fill_rect(v->hDC, &r, sel ? a->pal.accent : a->pal.surface);
            wchar_t text[512] = L"";
            if (v->itemID != (UINT)-1) SendMessageW(v->hwndItem, CB_GETLBTEXT, v->itemID, (LPARAM)text);
            r.left += ui_px(a, 8); r.right -= ui_px(a, 6);
            ui_draw_text(v->hDC, a->font, r, text, sel ? a->pal.on_accent : a->pal.text,
                         DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            *result = TRUE; return true;
        }
    }
    return false;
}
