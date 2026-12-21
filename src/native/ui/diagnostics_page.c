#include "app_ui.h"
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windowsx.h>

/* Diagnostics page matching 13_diagnostics_1120x720.png & 14_diagnostics_compact_800x540.png:
   - Top 32 DIP action bar (97x30 Timing trace | 183x30 Copy redacted | 191x30 Save redacted)
   - 112 DIP 3-column Windows Pipeline Summary card (23 DIP pitch, left-aligned 3-column footer + tooltip)
   - Observed capture stages: 37 DIP sticky header, 35 DIP uniform surface rows, Stage=164 DIP with extra
     width distributed proportionally across the 8 metric columns (~116 DIP regular, 98 DIP compact min),
     Consolas numeric metrics in pal.text, crisp row dividers, flush 2px white selection outline,
     synchronized horizontal/vertical scroll & keyboard reveal, zero intrusive painted scroll bar over rows
   - Clean 8 DIP draggable splitter (58%/42% split honored at compact 800x540 too)
   - Log section: 74x30 Clear log, 16x16 Follow checkbox, pal.surface interior with 9 DIP left inset,
     real font-metric scrollbar synced on layout/resize/update, safe WriteFile & append error checks */

typedef struct StageCol {
    const wchar_t *title;
    int min_dip;
    bool right_align;
} StageCol;

static const StageCol k_stage_cols[] = {
    {L"Stage",      164, false},
    {L"Samples",     98, true},
    {L"Mean (µs)",   98, true},
    {L"P50 (µs)",    98, true},
    {L"P95 (µs)",    98, true},
    {L"Max (µs)",    98, true},
    {L"Rate (Hz)",   98, true},
    {L"Dropped",     98, true},
    {L"Errors",      98, true}
};

static const wchar_t *k_stage_names[] = {
    L"ADB transport",
    L"Wireless discovery",
    L"Pairing",
    L"Capture export",
    L"Video receive",
    L"Decode",
    L"Color convert",
    L"Preview render",
    L"Camera output",
    L"Microphone output"
};

#define STAGE_COUNT ((int)ARRAYSIZE(k_stage_names))
#define STAGE_COL_COUNT ((int)ARRAYSIZE(k_stage_cols))
#define STAGE_HDR_DIP 37
#define STAGE_ROW_DIP 35

static void compute_stage_cols(const AppUI *a, int avail_px, int col_px[STAGE_COL_COUNT], int *total_out) {
    int sum = 0;
    for (int i = 0; i < STAGE_COL_COUNT; i++) {
        col_px[i] = ui_px(a, k_stage_cols[i].min_dip);
        sum += col_px[i];
    }
    /* Distribute spare width evenly across the 8 metric columns (never bloat Stage column!) */
    int extra = avail_px - sum;
    if (extra > 0) {
        int metric_cols = STAGE_COL_COUNT - 1;
        int per = extra / metric_cols;
        int rem = extra % metric_cols;
        for (int i = 1; i < STAGE_COL_COUNT; i++) {
            col_px[i] += per + (i - 1 < rem ? 1 : 0);
        }
        sum = avail_px;
    }
    if (total_out) *total_out = sum;
}

static void sync_log_scrollbar(AppUI *a) {
    HWND log = a->controls[UI_LOG], sb = a->controls[UI_DIAG_VSCROLL];
    if (!log || !sb) return;
    int lines = (int)SendMessageW(log, EM_GETLINECOUNT, 0, 0);
    int first = (int)SendMessageW(log, EM_GETFIRSTVISIBLELINE, 0, 0);
    RECT lr; GetClientRect(log, &lr);
    int line_h = ui_px(a, 15);
    HDC dc = GetDC(log);
    if (dc) {
        HFONT old = SelectObject(dc, a->mono);
        TEXTMETRICW tm = {0};
        if (GetTextMetricsW(dc, &tm) && tm.tmHeight > 0) line_h = tm.tmHeight + tm.tmExternalLeading;
        SelectObject(dc, old); ReleaseDC(log, dc);
    }
    if (line_h < 10) line_h = 10;
    int vis = (lr.bottom - lr.top) / line_h; if (vis < 1) vis = 1;
    SCROLLINFO si = {0}; si.cbSize = sizeof(si); si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0; si.nMax = lines > 0 ? lines - 1 : 0; si.nPage = (UINT)vis; si.nPos = first;
    SetScrollInfo(sb, SB_CTL, &si, TRUE);
    InvalidateRect(sb, NULL, FALSE);
}

void diagnostics_page_create(AppUI *a) {
    HWND p = a->pages[3];
    ui_button(a, p, L"Timing trace", UI_DIAG_TRACE, BTN_STANDARD);
    ui_button(a, p, L"Copy redacted diagnostics", UI_DIAG_COPY, BTN_STANDARD);
    ui_button(a, p, L"Save redacted diagnostics...", UI_DIAG_SAVE, BTN_STANDARD);

    HWND sum = CreateWindowExW(0, L"AWMCompactPane", L"Pipeline summary", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 1, 1, p, (HMENU)(INT_PTR)UI_DIAG_SUMMARY, a->instance, NULL);
    SetWindowLongPtrW(sum, GWLP_USERDATA, (LONG_PTR)a);
    a->controls[UI_DIAG_SUMMARY] = sum;
    ui_tooltip_set(a, sum, L"Observed Windows Media Foundation, D3D11, and named-pipe pipeline state.");

    HWND stg = CreateWindowExW(0, L"AWMCompactPane", L"Observed capture stages", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_TABSTOP, 0, 0, 1, 1, p, (HMENU)(INT_PTR)UI_DIAG_STAGES, a->instance, NULL);
    SetWindowLongPtrW(stg, GWLP_USERDATA, (LONG_PTR)a);
    a->controls[UI_DIAG_STAGES] = stg;

    HWND spl = CreateWindowExW(0, L"AWMCompactPane", L"", WS_CHILD | WS_VISIBLE, 0, 0, 1, 1, p, (HMENU)(INT_PTR)UI_DIAG_SPLITTER, a->instance, NULL);
    SetWindowLongPtrW(spl, GWLP_USERDATA, (LONG_PTR)a);
    a->controls[UI_DIAG_SPLITTER] = spl;

    ui_control(a, p, L"BUTTON", L"Follow", BS_AUTOCHECKBOX | WS_TABSTOP, UI_DIAG_FOLLOW);
    ui_check(a->controls[UI_DIAG_FOLLOW], true);
    a->diag_follow = true;
    ui_button(a, p, L"Clear log", UI_DIAG_CLEAR, BTN_STANDARD);

    HWND log = ui_edit(a, p, UI_LOG, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL);
    SetWindowLongPtrW(log, GWL_EXSTYLE, GetWindowLongPtrW(log, GWL_EXSTYLE) & ~WS_EX_CLIENTEDGE);
    SetWindowPos(log, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    SendMessageW(log, WM_SETFONT, (WPARAM)a->mono, TRUE);
    SendMessageW(log, EM_SETLIMITTEXT, 262144, 0);
    ui_control(a, p, L"SCROLLBAR", L"", SBS_VERT, UI_DIAG_VSCROLL);
}

void diagnostics_page_layout(AppUI *a, int w, int h) {
    if (!a->controls[UI_DIAG_SUMMARY]) return;
    int top_h = 30;
    ui_move(a, a->controls[UI_DIAG_TRACE], 0, 0, 97, top_h);
    int save_w = 191, copy_w = 183;
    ui_move(a, a->controls[UI_DIAG_SAVE], w - save_w, 0, save_w, top_h);
    ui_move(a, a->controls[UI_DIAG_COPY], w - save_w - 8 - copy_w, 0, copy_w, top_h);

    /* Pipeline summary card: 112 DIP (<= 114 DIP matching 13_diagnostics & 14_diagnostics) */
    int sum_y = 38, sum_h = 112;
    ui_move(a, a->controls[UI_DIAG_SUMMARY], 0, sum_y, w, sum_h);
    a->diag_summary_rect = (RECT){0, ui_px(a, sum_y), ui_px(a, w), ui_px(a, sum_y + sum_h)};

    /* Split remaining height cleanly (58% stages / 42% log, honoring compact_layout!) */
    int stg_hdr_h = 26;
    int stg_y = sum_y + sum_h + 10 + stg_hdr_h;
    int spl_h = 8;
    int log_hdr_h = 34;
    int avail = h - stg_y - spl_h - log_hdr_h;
    if (avail < 120) avail = 120;

    int pct = a->diag_split_pct;
    if (pct < 28) pct = 28; if (pct > 75) pct = 75;
    int stg_h = (avail * pct) / 100;
    int min_stg = a->compact_layout ? 92 : 130;
    int min_log = a->compact_layout ? 64 : 96;
    if (stg_h < min_stg) stg_h = min_stg;
    if (avail - stg_h < min_log) stg_h = avail - min_log;
    if (stg_h < 68) stg_h = 68;
    int log_h = avail - stg_h;
    if (log_h < 56) log_h = 56;

    ui_move(a, a->controls[UI_DIAG_STAGES], 0, stg_y, w, stg_h);
    a->diag_stages_rect = (RECT){0, ui_px(a, stg_y), ui_px(a, w), ui_px(a, stg_y + stg_h)};
    a->diag_stage_header_rect = (RECT){0, 0, ui_px(a, w), ui_px(a, STAGE_HDR_DIP)};

    int spl_y = stg_y + stg_h;
    ui_move(a, a->controls[UI_DIAG_SPLITTER], 0, spl_y, w, spl_h);

    int log_hdr_y = spl_y + spl_h;
    ui_move(a, a->controls[UI_DIAG_CLEAR], w - 74, log_hdr_y + 1, 74, 30);
    ui_move(a, a->controls[UI_DIAG_FOLLOW], w - 74 - 78, log_hdr_y + 4, 70, 24);

    int log_y = log_hdr_y + log_hdr_h;
    a->diag_log_frame_rect = (RECT){0, ui_px(a, log_y), ui_px(a, w), ui_px(a, log_y + log_h)};
    int sb_w = 10;
    ui_move(a, a->controls[UI_LOG], 9, log_y + 5, w - sb_w - 13, log_h - 10);
    ui_move(a, a->controls[UI_DIAG_VSCROLL], w - sb_w - 2, log_y + 2, sb_w, log_h - 4);
    sync_log_scrollbar(a);
}

void diagnostics_page_paint_summary(AppUI *a, HDC dc, RECT r) {
    ui_fill_rect(dc, &r, a->pal.surface);
    ui_draw_border(a, dc, r, a->pal.border);

    int pad_x = ui_px(a, 11), pad_y = ui_px(a, 7), col_gap = ui_px(a, 16);
    int col_w = (r.right - 2 * pad_x - 2 * col_gap) / 3;
    if (col_w < 80) col_w = 80;
    int rh = ui_px(a, 23);

    bool active = a->view && a->view->active;
    const wchar_t *dec = !active ? L"Unknown" : a->view->decode_hw ? L"D3D11VA" : L"Software";
    const wchar_t *dec_x = !active ? L"Unknown" : a->view->decode_hw ? L"D3D11 NV12" : L"CPU staging";
    const wchar_t *rend = !active ? L"Unknown" : L"D3D11";
    const wchar_t *cam_x = !active ? L"Unknown" : L"Named pipe v3";
    const wchar_t *prev = (active && !a->hide_preview && a->renderer && preview_worker_live(a->renderer)) ? L"Live" : L"Suspended";
    wchar_t clients[32] = L"Unknown";
    if (active) swprintf(clients, 32, L"%ld", a->view->active_camera_clients);

    struct { const wchar_t *k, *v; } grid[3][3] = {
        { {L"Decode", dec},          {L"Renderer", rend},         {L"Preview", prev} },
        { {L"Decode transfer", dec_x}, {L"Camera transfer", cam_x}, {L"Camera clients", clients} },
        { {L"Decode fallback", L"None reported"}, {L"Render fallback", L"None reported"}, {L"Output fallback", L"None reported"} }
    };

    for (int row = 0; row < 3; row++) {
        int y = pad_y + row * rh;
        for (int col = 0; col < 3; col++) {
            int x = pad_x + col * (col_w + col_gap);
            int val_w = col_w * 54 / 100;
            RECT kr = {x, y, x + col_w - val_w, y + rh};
            RECT vr = {x + col_w - val_w, y, x + col_w, y + rh};
            ui_draw_text(dc, a->font, kr, grid[row][col].k, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
            ui_draw_text(dc, a->font, vr, grid[row][col].v, a->pal.text, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
    }

    int div_y = pad_y + 3 * rh + ui_px(a, 5);
    ui_draw_rule(dc, pad_x, div_y, r.right - pad_x, a->pal.border, false);

    wchar_t src[96], out[96], delay[96];
    if (active && a->view->width && a->view->height) {
        swprintf(src, 96, L"Source: %u × %u · Not measured fps", a->view->width, a->view->height);
    } else {
        awm_wcopy(src, 96, L"Source: Not measured · Not measured fps");
    }
    if (active && a->view->request_width && a->view->request_height) {
        swprintf(out, 96, L"Output: %u × %u · Not measured fps", a->view->request_width, a->view->request_height);
    } else {
        awm_wcopy(out, 96, L"Output: Not measured · Not measured fps");
    }
    if (active && a->view->playout_delay_us > 0) {
        swprintf(delay, 96, L"Playout delay: %llu µs", (unsigned long long)a->view->playout_delay_us);
    } else {
        awm_wcopy(delay, 96, L"Playout delay: Not measured µs");
    }

    /* Left-align all three footer groups on consistent 3-column anchors (matching 13_diagnostics) */
    int foot_y = div_y + ui_px(a, 4);
    int foot_b = r.bottom - ui_px(a, 4);
    int c1_x = pad_x + (r.right - 2 * pad_x) * 35 / 100;
    int c2_x = pad_x + (r.right - 2 * pad_x) * 70 / 100;
    ui_draw_text(dc, a->font, (RECT){pad_x, foot_y, c1_x - ui_px(a, 8), foot_b}, src, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    ui_draw_text(dc, a->font, (RECT){c1_x, foot_y, c2_x - ui_px(a, 8), foot_b}, out, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    ui_draw_text(dc, a->font, (RECT){c2_x, foot_y, r.right - pad_x, foot_b}, delay, a->pal.muted, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

static void trace_push(StageTrace *st, uint64_t us, double rate_hz, uint64_t added_samples) {
    if (!st) return;
    if (added_samples > 0) st->total_samples += added_samples;
    if (us > 0) {
        st->ring[st->head] = us;
        st->head = (st->head + 1u) % 128u;
        if (st->ring_count < 128u) st->ring_count++;
        if (us > st->max_us) st->max_us = us;
    }
    if (rate_hz > 0.0) st->rate_hz = rate_hz;
}

void diagnostics_page_sample(AppUI *a) {
    if (!a || !a->timing_trace_on || !a->view) return;
    ULONGLONG now = GetTickCount64();
    if (!a->view->active) {
        /* Reset session trace state cleanly when capture stops so stale rows never persist */
        if (a->trace_has_rows) {
            memset(a->diag_trace, 0, sizeof(a->diag_trace));
            a->trace_has_rows = false;
            a->trace_prev_frames = a->trace_prev_cam_reqs = a->trace_prev_audio = a->trace_prev_presented = 0;
            a->trace_video_epoch = 0;
            if (a->page == 3) {
                if (a->controls[UI_DIAG_STAGES]) InvalidateRect(a->controls[UI_DIAG_STAGES], NULL, FALSE);
                if (a->pages[3]) InvalidateRect(a->pages[3], NULL, FALSE);
            }
        }
        a->trace_last_sample_ms = now;
        return;
    }
    if (a->trace_video_epoch != a->view->video_epoch) {
        /* New capture session: reset per-stage trace rings cleanly */
        memset(a->diag_trace, 0, sizeof(a->diag_trace));
        a->trace_has_rows = false;
        a->trace_video_epoch = a->view->video_epoch;
        a->trace_prev_frames = a->view->frames;
        a->trace_prev_cam_reqs = a->view->camera_requests;
        a->trace_prev_audio = a->view->audio_samples;
        if (a->renderer) { PreviewStats ps = {0}; preview_worker_stats(a->renderer, &ps); a->trace_prev_presented = ps.presented; }
        else a->trace_prev_presented = 0;
        a->trace_last_sample_ms = now;
        return;
    }
    double dt_s = (a->trace_last_sample_ms && now > a->trace_last_sample_ms)
                  ? (double)(now - a->trace_last_sample_ms) / 1000.0 : 0.1;
    if (dt_s < 0.01) dt_s = 0.01;
    a->trace_last_sample_ms = now;

    bool recorded = false;
    if (a->view->frames > a->trace_prev_frames) {
        uint64_t df = a->view->frames - a->trace_prev_frames;
        double fps = (double)df / dt_s;
        a->trace_prev_frames = a->view->frames;
        /* Video receive: record real arrival count & measured rate only (never substitute configured playout delay) */
        trace_push(&a->diag_trace[4], 0, fps, df);
        recorded = true;
        /* Decode & Color convert: record actual per-frame observed durations (never cumulative means) */
        if (a->view->decode_us_last > 0) {
            trace_push(&a->diag_trace[5], a->view->decode_us_last, fps, df);
        }
        if (a->view->convert_us_last > 0) {
            trace_push(&a->diag_trace[6], a->view->convert_us_last, fps, df);
        }
    }
    if (a->renderer && preview_worker_live(a->renderer)) {
        PreviewStats ps = {0};
        preview_worker_stats(a->renderer, &ps);
        if (ps.presented > a->trace_prev_presented) {
            uint64_t dp = ps.presented - a->trace_prev_presented;
            a->trace_prev_presented = ps.presented;
            uint64_t ren_us = ps.render_ms > 0.0 ? (uint64_t)(ps.render_ms * 1000.0 + 0.5) : 0;
            trace_push(&a->diag_trace[7], ren_us, (double)dp / dt_s, dp);
            a->diag_trace[7].dropped = ps.skipped;
            recorded = true;
        }
    }
    if (a->view->camera_requests > a->trace_prev_cam_reqs) {
        uint64_t dr = a->view->camera_requests - a->trace_prev_cam_reqs;
        a->trace_prev_cam_reqs = a->view->camera_requests;
        trace_push(&a->diag_trace[8], 0, (double)dr / dt_s, dr);
        recorded = true;
    }
    if (a->view->audio_samples > a->trace_prev_audio) {
        uint64_t da = a->view->audio_samples - a->trace_prev_audio;
        a->trace_prev_audio = a->view->audio_samples;
        trace_push(&a->diag_trace[9], 0, (double)da / dt_s, da);
        recorded = true;
    }
    if (recorded) {
        a->trace_has_rows = true;
        if (a->page == 3) {
            if (a->controls[UI_DIAG_STAGES]) InvalidateRect(a->controls[UI_DIAG_STAGES], NULL, FALSE);
            if (a->pages[3]) InvalidateRect(a->pages[3], NULL, FALSE);
        }
    }
}

static void stage_cell_text(const AppUI *a, int row, int col, wchar_t *buf, size_t cap) {
    if (col == 0) { awm_wcopy(buf, cap, k_stage_names[row]); return; }
    if (a->timing_trace_on && row >= 0 && row < STAGE_COUNT && a->diag_trace[row].total_samples > 0) {
        const StageTrace *st = &a->diag_trace[row];
        if (col == 1) { swprintf(buf, cap, L"%llu", (unsigned long long)st->total_samples); return; }
        if (col == 6 && st->rate_hz > 0.0) { swprintf(buf, cap, L"%.1f", st->rate_hz); return; }
        if (col == 7 && row == 7) { swprintf(buf, cap, L"%llu", (unsigned long long)st->dropped); return; }
        if (col == 8 && st->errors > 0) { swprintf(buf, cap, L"%llu", (unsigned long long)st->errors); return; }
        if (st->ring_count > 0 && col >= 2 && col <= 5) {
            uint64_t sorted[128];
            uint32_t n = st->ring_count;
            memcpy(sorted, st->ring, n * sizeof(uint64_t));
            qsort(sorted, n, sizeof(uint64_t), cmp_u64);
            if (col == 2) {
                uint64_t sum = 0; for (uint32_t i = 0; i < n; i++) sum += sorted[i];
                swprintf(buf, cap, L"%llu", (unsigned long long)(sum / n)); return;
            }
            if (col == 3) { swprintf(buf, cap, L"%llu", (unsigned long long)sorted[n / 2]); return; }
            if (col == 4) { swprintf(buf, cap, L"%llu", (unsigned long long)sorted[((n - 1) * 95) / 100]); return; }
            if (col == 5) { swprintf(buf, cap, L"%llu", (unsigned long long)st->max_us); return; }
        }
        awm_wcopy(buf, cap, L"Not measured");
        return;
    }
    bool active = a->view && a->view->active;
    if (active && row == 5 && a->view->decode_us_mean > 0) {
        if (col == 1) swprintf(buf, cap, L"%llu", (unsigned long long)a->view->frames);
        else if (col == 2) swprintf(buf, cap, L"%llu", (unsigned long long)a->view->decode_us_mean);
        else awm_wcopy(buf, cap, L"Not measured");
        return;
    }
    if (active && row == 6 && a->view->convert_us_mean > 0) {
        if (col == 1) swprintf(buf, cap, L"%llu", (unsigned long long)a->view->frames);
        else if (col == 2) swprintf(buf, cap, L"%llu", (unsigned long long)a->view->convert_us_mean);
        else awm_wcopy(buf, cap, L"Not measured");
        return;
    }
    if (active && row == 8 && a->view->camera_requests > 0) {
        /* Never misreport repeated_samples as dropped frames */
        if (col == 1) swprintf(buf, cap, L"%llu", (unsigned long long)a->view->camera_requests);
        else awm_wcopy(buf, cap, L"Not measured");
        return;
    }
    awm_wcopy(buf, cap, L"Not measured");
}

void diagnostics_page_paint_stages(AppUI *a, HDC dc, RECT r) {
    ui_fill_rect(dc, &r, a->pal.surface);

    int hdr_h = ui_px(a, STAGE_HDR_DIP);
    int row_h = ui_px(a, STAGE_ROW_DIP);
    int col_px[STAGE_COL_COUNT], total_w = 0;
    compute_stage_cols(a, r.right - 2, col_px, &total_w);

    int max_sx = total_w - (r.right - 2); if (max_sx < 0) max_sx = 0;
    if (a->diag_stage_scroll_x > max_sx) a->diag_stage_scroll_x = max_sx;
    if (a->diag_stage_scroll_x < 0) a->diag_stage_scroll_x = 0;

    int body_h = r.bottom - hdr_h - 2;
    int max_sy = STAGE_COUNT * row_h - body_h; if (max_sy < 0) max_sy = 0;
    if (a->diag_stage_scroll_y > max_sy) a->diag_stage_scroll_y = max_sy;
    if (a->diag_stage_scroll_y < 0) a->diag_stage_scroll_y = 0;

    /* Sticky column header pinned at y = 1..hdr_h, shifted horizontally in lockstep with rows */
    RECT hdr = {1, 1, r.right - 1, hdr_h};
    a->diag_stage_header_rect = hdr;
    ui_fill_rect(dc, &hdr, a->pal.nav);
    int save_h = SaveDC(dc);
    IntersectClipRect(dc, 1, 1, r.right - 1, hdr_h);
    int cx = 1 - a->diag_stage_scroll_x;
    int cell_pad = ui_px(a, a->compact_layout ? 6 : 10);
    for (int c = 0; c < STAGE_COL_COUNT; c++) {
        RECT cell = {cx + cell_pad, 1, cx + col_px[c] - cell_pad, hdr_h};
        ui_draw_text(dc, a->heading, cell, k_stage_cols[c].title, a->pal.text,
                     DT_SINGLELINE | DT_VCENTER | (k_stage_cols[c].right_align ? DT_RIGHT : DT_LEFT) | DT_NOPREFIX);
        cx += col_px[c];
    }
    RestoreDC(dc, save_h);
    COLORREF sep_col = a->dark ? RGB(205, 208, 212) : a->pal.border;
    ui_draw_rule(dc, 1, hdr_h, r.right - 1, sep_col, false);

    /* Scrolled uniform-surface rows strictly below sticky header (no zebra stripes!) */
    int save_b = SaveDC(dc);
    IntersectClipRect(dc, 1, hdr_h + 1, r.right - 1, r.bottom - 1);
    for (int row = 0; row < STAGE_COUNT; row++) {
        int ry = hdr_h + 1 + row * row_h - a->diag_stage_scroll_y;
        if (ry + row_h < hdr_h || ry > r.bottom) continue;
        bool sel = (row == a->diag_stage_sel);
        RECT rr = {1, ry, r.right - 1, ry + row_h};
        ui_fill_rect(dc, &rr, sel ? a->pal.accent : a->pal.surface);

        int rx = 1 - a->diag_stage_scroll_x;
        for (int c = 0; c < STAGE_COL_COUNT; c++) {
            wchar_t txt[64];
            stage_cell_text(a, row, c, txt, 64);
            bool is_numeric = (c > 0 && txt[0] >= L'0' && txt[0] <= L'9');
            RECT cell = {rx + cell_pad, ry, rx + col_px[c] - cell_pad, ry + row_h};
            ui_draw_text(dc, is_numeric ? a->mono : a->font, cell, txt,
                         sel ? a->pal.on_accent : a->pal.text,
                         DT_SINGLELINE | DT_VCENTER | (k_stage_cols[c].right_align ? DT_RIGHT : DT_LEFT) | DT_NOPREFIX);
            rx += col_px[c];
        }
        if (sel) {
            /* Continuous 2px flush white selection perimeter matching 13_diagnostics_1120x720.png */
            int edge = ui_px(a, 2); if (edge < 2) edge = 2;
            RECT t = {rr.left, rr.top, rr.right, rr.top + edge};
            RECT b = {rr.left, rr.bottom - edge, rr.right, rr.bottom};
            RECT lf = {rr.left, rr.top, rr.left + edge, rr.bottom};
            RECT rg = {rr.right - edge, rr.top, rr.right, rr.bottom};
            ui_fill_rect(dc, &t, a->pal.on_accent); ui_fill_rect(dc, &b, a->pal.on_accent);
            ui_fill_rect(dc, &lf, a->pal.on_accent); ui_fill_rect(dc, &rg, a->pal.on_accent);
        } else {
            ui_draw_rule(dc, 1, ry + row_h - 1, r.right - 1, sep_col, false);
        }
    }
    RestoreDC(dc, save_b);
    ui_draw_border(a, dc, r, a->pal.border);
}

static void ensure_stage_visible(AppUI *a, HWND h) {
    RECT r; GetClientRect(h, &r);
    int hdr_h = ui_px(a, STAGE_HDR_DIP), row_h = ui_px(a, STAGE_ROW_DIP);
    int body_h = r.bottom - hdr_h - 2;
    if (body_h <= 0) return;
    int top = a->diag_stage_sel * row_h;
    int bot = top + row_h;
    if (top < a->diag_stage_scroll_y) a->diag_stage_scroll_y = top;
    else if (bot > a->diag_stage_scroll_y + body_h) a->diag_stage_scroll_y = bot - body_h;
}

bool diagnostics_page_stages_input(AppUI *a, HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_LBUTTONDOWN) {
        SetFocus(h);
        int y = GET_Y_LPARAM(l);
        int hdr_h = ui_px(a, STAGE_HDR_DIP), row_h = ui_px(a, STAGE_ROW_DIP);
        /* Match painted body origin (hdr_h + 1) */
        if (y >= hdr_h + 1) {
            int idx = (y - (hdr_h + 1) + a->diag_stage_scroll_y) / row_h;
            if (idx >= 0 && idx < STAGE_COUNT) {
                a->diag_stage_sel = idx;
                ensure_stage_visible(a, h);
                InvalidateRect(h, NULL, FALSE);
            }
        }
        return true;
    }
    if (m == WM_MOUSEWHEEL) {
        a->diag_wheel_rem += GET_WHEEL_DELTA_WPARAM(w);
        int steps = a->diag_wheel_rem / WHEEL_DELTA;
        a->diag_wheel_rem %= WHEEL_DELTA;
        if (steps != 0) {
            if (GetKeyState(VK_SHIFT) & 0x8000) a->diag_stage_scroll_x -= steps * ui_px(a, 56);
            else a->diag_stage_scroll_y -= steps * ui_px(a, 42);
            InvalidateRect(h, NULL, FALSE);
        }
        return true;
    }
    if (m == WM_MOUSEHWHEEL) {
        a->diag_stage_scroll_x += (GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA) * ui_px(a, 56);
        InvalidateRect(h, NULL, FALSE);
        return true;
    }
    if (m == WM_KEYDOWN) {
        if (w == VK_UP && a->diag_stage_sel > 0) { a->diag_stage_sel--; ensure_stage_visible(a, h); InvalidateRect(h, NULL, FALSE); return true; }
        if (w == VK_DOWN && a->diag_stage_sel + 1 < STAGE_COUNT) { a->diag_stage_sel++; ensure_stage_visible(a, h); InvalidateRect(h, NULL, FALSE); return true; }
        if (w == VK_LEFT) { a->diag_stage_scroll_x -= ui_px(a, 56); InvalidateRect(h, NULL, FALSE); return true; }
        if (w == VK_RIGHT) { a->diag_stage_scroll_x += ui_px(a, 56); InvalidateRect(h, NULL, FALSE); return true; }
    }
    return false;
}

/* Extract strictly numeric semantic version (`major.minor.patch`) from tool stdout;
   never emit arbitrary raw stdout lines or filesystem paths in redacted exports. */
static void parse_numeric_ver(const char *raw, char *out, size_t cap) {
    if (!raw || !raw[0]) { awm_copy(out, cap, "Not validated"); return; }
    for (const char *p = raw; *p; p++) {
        if (*p >= '0' && *p <= '9') {
            int a = 0, b = 0, c = 0;
            if (sscanf(p, "%d.%d.%d", &a, &b, &c) == 3) { snprintf(out, cap, "%d.%d.%d", a, b, c); return; }
            if (sscanf(p, "%d.%d", &a, &b) == 2) { snprintf(out, cap, "%d.%d", a, b); return; }
        }
    }
    awm_copy(out, cap, "Validated");
}

/* Strictly allowlisted structured diagnostics export: omits raw free-form log lines,
   unrestricted notice strings, raw tool stdout, device serials, IPv4/IPv6 addresses,
   hostnames, mDNS names, filesystem paths, and pairing secrets. */
static void build_redacted_report(AppUI *a, char *out, size_t cap) {
    if (!a || !a->view || !out || cap == 0) return;
    char adb_ver[32], scrcpy_ver[32], client_ver[32];
    parse_numeric_ver(a->view->adb_version, adb_ver, sizeof(adb_ver));
    parse_numeric_ver(a->view->scrcpy_version, scrcpy_ver, sizeof(scrcpy_ver));
    parse_numeric_ver(a->view->capture_version, client_ver, sizeof(client_ver));

    const char *phase_s = a->view->phase == N_RUNNING ? "Running"
                        : a->view->phase == N_STARTING ? "Starting"
                        : a->view->phase == N_STOPPING ? "Stopping"
                        : a->view->phase == N_RECONNECTING ? "Reconnecting"
                        : a->view->phase == N_ERROR ? "Error" : "Idle";
    int n = snprintf(out, cap,
             "WinDroid Capture Diagnostics (Allowlisted Redacted Export)\r\n"
             "Policy: Structured allowlisted fields only; raw logs, free-form notices, serials, IPv4/IPv6 addresses, hostnames, paths, and pairing secrets omitted.\r\n\r\n"
             "[Tools & Outputs]\r\n"
             "ADB version: %s (protocol %d)\r\n"
             "scrcpy version: %s\r\n"
             "Managed client version: %s\r\n"
             "Camera registered: %s\r\n"
             "Microphone installed: %s\r\n"
             "Settings writable: %s | Last profile saved: %s\r\n"
             "Preferred output: %ux%u @ %u fps | Pacing: %s | Theme: %u\r\n\r\n"
             "[Pipeline Summary]\r\n"
             "Phase: %s | Active: %s | Source live: %s | Decode: %s | Camera clients: %ld\r\n"
             "Source: %ux%u | Requested output: %ux%u | Playout delay: %llu us\r\n"
             "Frames: %llu | Requests: %llu | Repeated: %llu | Audio samples: %llu\r\n"
             "Timing trace: %s | Log entries (omitted): %u\r\n\r\n"
             "[Device Inventory (Anonymized)]\r\n"
             "Connected count: %d | Discovered wireless count: %d\r\n",
             adb_ver, a->view->adb_protocol,
             scrcpy_ver,
             client_ver,
             a->view->camera_registered ? "Yes" : "No",
             a->view->microphone_installed ? "Yes" : "No",
             a->view->settings_writable ? "Yes" : "No",
             a->view->profile_saved ? "Yes" : "No",
             a->view->settings.output_width, a->view->settings.output_height, a->view->settings.output_fps,
             a->view->settings.video_buffer ? "Smooth" : "Minimum latency",
             a->view->settings.ui_theme,
             phase_s, a->view->active ? "Yes" : "No",
             a->view->source_live ? "Yes" : "No",
             !a->view->active ? "Unknown" : a->view->decode_hw ? "D3D11VA" : "Software",
             a->view->active_camera_clients,
             a->view->width, a->view->height,
             a->view->request_width, a->view->request_height,
             (unsigned long long)a->view->playout_delay_us,
             (unsigned long long)a->view->frames,
             (unsigned long long)a->view->camera_requests,
             (unsigned long long)a->view->repeated_samples,
             (unsigned long long)a->view->audio_samples,
             !a->timing_trace_on ? "Off" : a->trace_has_rows ? "Recording (active)" : "Recording (waiting)",
             a->view->log_entries,
             a->view->devices.count, a->view->phone_count);
    if (n < 0 || (size_t)n >= cap) return;
    size_t pos = (size_t)n;
    for (int i = 0; i < a->view->devices.count && pos + 96 < cap; i++) {
        const Device *d = &a->view->devices.items[i];
        int w = snprintf(out + pos, cap - pos, "  Device #%d: transport=%s state=%s sdk=%d\r\n",
                         i + 1, transport_name(d->transport), device_state_name(d->state), d->sdk);
        if (w > 0) pos += (size_t)w;
    }
    if (pos + 64 < cap) {
        int w = snprintf(out + pos, cap - pos, "\r\n[Observed Capture Stages]\r\n");
        if (w > 0) pos += (size_t)w;
    }
    for (int r = 0; r < STAGE_COUNT && pos + 160 < cap; r++) {
        wchar_t wc[9][64];
        char utf[9][64];
        for (int c = 0; c < STAGE_COL_COUNT; c++) {
            stage_cell_text(a, r, c, wc[c], 64);
            wide_to_utf8(wc[c], utf[c], 64);
        }
        int w = snprintf(out + pos, cap - pos, "  %s: samples=%s mean_us=%s p50_us=%s p95_us=%s max_us=%s rate_hz=%s dropped=%s errors=%s\r\n",
                         utf[0], utf[1], utf[2], utf[3], utf[4], utf[5], utf[6], utf[7], utf[8]);
        if (w > 0) pos += (size_t)w;
    }
}

void diagnostics_page_update(AppUI *a) {
    HWND log = a->controls[UI_LOG];
    if (log && a->view) {
        size_t cur_len = strlen(a->view->diagnostics);
        if (a->view->log_generation != a->last_log_gen || cur_len < a->last_log_len) {
            a->last_log_gen = a->view->log_generation;
            a->last_log_len = cur_len;
            ui_text(log, a->view->diagnostics);
            if (a->diag_follow) {
                int end = GetWindowTextLengthW(log);
                SendMessageW(log, EM_SETSEL, end, end);
                SendMessageW(log, EM_SCROLLCARET, 0, 0);
            }
        } else if (cur_len > a->last_log_len) {
            const char *delta = a->view->diagnostics + a->last_log_len;
            int need = MultiByteToWideChar(CP_UTF8, 0, delta, -1, NULL, 0);
            if (need > 0) {
                wchar_t *wbuf = malloc((size_t)need * sizeof(wchar_t));
                if (wbuf && MultiByteToWideChar(CP_UTF8, 0, delta, -1, wbuf, need) > 0) {
                    DWORD s0 = 0, s1 = 0;
                    SendMessageW(log, EM_GETSEL, (WPARAM)&s0, (LPARAM)&s1);
                    int first_vis = (int)SendMessageW(log, EM_GETFIRSTVISIBLELINE, 0, 0);
                    int end = GetWindowTextLengthW(log);
                    SendMessageW(log, EM_SETSEL, end, end);
                    SendMessageW(log, EM_REPLACESEL, FALSE, (LPARAM)wbuf);
                    if (a->diag_follow) {
                        int nend = GetWindowTextLengthW(log);
                        SendMessageW(log, EM_SETSEL, nend, nend);
                        SendMessageW(log, EM_SCROLLCARET, 0, 0);
                    } else {
                        SendMessageW(log, EM_SETSEL, s0, s1);
                        int cur_vis = (int)SendMessageW(log, EM_GETFIRSTVISIBLELINE, 0, 0);
                        SendMessageW(log, EM_LINESCROLL, 0, first_vis - cur_vis);
                    }
                    a->last_log_len = cur_len;
                }
                free(wbuf);
            }
        }
        sync_log_scrollbar(a);
    }
    if (a->controls[UI_DIAG_SUMMARY]) InvalidateRect(a->controls[UI_DIAG_SUMMARY], NULL, FALSE);
    if (a->controls[UI_DIAG_STAGES]) InvalidateRect(a->controls[UI_DIAG_STAGES], NULL, FALSE);
    if (a->pages[3]) InvalidateRect(a->pages[3], NULL, FALSE);
}

bool diagnostics_page_command(AppUI *a, int id, int code) {
    (void)code;
    if (id == UI_DIAG_TRACE) {
        a->timing_trace_on = !a->timing_trace_on;
        a->btn_checked[UI_DIAG_TRACE] = a->timing_trace_on;
        memset(a->diag_trace, 0, sizeof(a->diag_trace));
        a->trace_has_rows = false;
        a->trace_last_sample_ms = GetTickCount64();
        if (a->view) {
            a->trace_prev_frames = a->view->frames;
            a->trace_prev_cam_reqs = a->view->camera_requests;
            a->trace_prev_audio = a->view->audio_samples;
        }
        if (a->renderer) {
            PreviewStats ps = {0}; preview_worker_stats(a->renderer, &ps);
            a->trace_prev_presented = ps.presented;
        } else {
            a->trace_prev_presented = 0;
        }
        InvalidateRect(a->controls[UI_DIAG_TRACE], NULL, FALSE);
        if (a->controls[UI_DIAG_STAGES]) InvalidateRect(a->controls[UI_DIAG_STAGES], NULL, FALSE);
        InvalidateRect(a->pages[3], NULL, FALSE);
        return true;
    }
    if (id == UI_DIAG_FOLLOW) {
        a->diag_follow = (SendMessageW(a->controls[UI_DIAG_FOLLOW], BM_GETCHECK, 0, 0) == BST_CHECKED);
        if (a->diag_follow && a->controls[UI_LOG]) {
            int end = GetWindowTextLengthW(a->controls[UI_LOG]);
            SendMessageW(a->controls[UI_LOG], EM_SETSEL, end, end);
            SendMessageW(a->controls[UI_LOG], EM_SCROLLCARET, 0, 0);
            sync_log_scrollbar(a);
        }
        return true;
    }
    if (id == UI_DIAG_CLEAR) {
        a->last_log_len = 0;
        ui_set(a->controls[UI_LOG], L"");
        if (a->fixture_mode && a->view) { a->view->diagnostics[0] = 0; a->view->log_entries = 0; a->view->log_generation++; }
        else ui_send(a, N_CLEAR_LOG);
        sync_log_scrollbar(a);
        InvalidateRect(a->pages[3], NULL, FALSE);
        return true;
    }
    if (id == UI_DIAG_COPY) {
        char *buf = calloc(AWM_TEXT + 2048, 1);
        if (buf) {
            build_redacted_report(a, buf, AWM_TEXT + 2048);
            int need = MultiByteToWideChar(CP_UTF8, 0, buf, -1, NULL, 0);
            if (need > 0) {
                wchar_t *wbuf = malloc((size_t)need * sizeof(wchar_t));
                if (wbuf) {
                    MultiByteToWideChar(CP_UTF8, 0, buf, -1, wbuf, need);
                    ui_copy(a, wbuf);
                    free(wbuf);
                    ui_set_notice(a, L"Copied allowlisted redacted diagnostics (structured telemetry only; raw logs, serials, IPs, hostnames, and paths omitted).", UI_TONE_NEUTRAL);
                }
            }
            free(buf);
        }
        return true;
    }
    if (id == UI_DIAG_SAVE) {
        wchar_t file[AWM_PATH] = L"WinDroidCapture-diagnostics.txt";
        OPENFILENAMEW f = {0};
        f.lStructSize = sizeof(f); f.hwndOwner = a->window;
        f.lpstrFilter = L"Text\0*.txt\0\0"; f.lpstrFile = file; f.nMaxFile = AWM_PATH;
        f.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST; f.lpstrDefExt = L"txt";
        if (GetSaveFileNameW(&f)) {
            char *buf = calloc(AWM_TEXT + 2048, 1);
            if (buf) {
                build_redacted_report(a, buf, AWM_TEXT + 2048);
                DWORD len = (DWORD)strlen(buf), wrote = 0;
                HANDLE out = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
                bool ok = (out != INVALID_HANDLE_VALUE) && WriteFile(out, buf, len, &wrote, NULL) && wrote == len;
                if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
                if (ok) ui_set_notice(a, L"Saved allowlisted redacted diagnostics (structured telemetry only; raw logs, serials, IPs, hostnames, and paths omitted).", UI_TONE_NEUTRAL);
                else ui_set_notice(a, L"Failed to write diagnostics file.", UI_TONE_FAILURE);
                free(buf);
            }
        }
        return true;
    }
    return false;
}
