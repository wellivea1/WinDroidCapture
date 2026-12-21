#include "../src/native/ui/app_ui.h"
#include <commctrl.h>
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wincodec.h>

#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 0x00000002
#endif

static int g_checks = 0, g_failures = 0;

static void check(bool cond, const char *gate, const char *detail) {
    g_checks++;
    if (!cond) {
        g_failures++;
        fprintf(stderr, "FAIL [%s] %s\n", gate, detail);
    }
}

static void pump_messages(void) {
    MSG msg;
    for (int i = 0; i < 64 && PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE); i++) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

static void resize_client(AppUI *a, int w_dip, int h_dip) {
    RECT wr, cr; GetWindowRect(a->window, &wr); GetClientRect(a->window, &cr);
    int fw = (wr.right - wr.left) - (cr.right - cr.left);
    int fh = (wr.bottom - wr.top) - (cr.bottom - cr.top);
    SetWindowPos(a->window, NULL, 40, 40, ui_px(a, w_dip) + fw, ui_px(a, h_dip) + fh, SWP_NOZORDER | SWP_NOACTIVATE);
    ui_layout(a);
    pump_messages();
    UpdateWindow(a->window);
}

static void populate_standard_fixture(AppUI *a, bool with_devices) {
    memset(a->view, 0, sizeof(*a->view));
    native_settings_defaults(&a->view->settings);
    a->view->settings.output_width = 1280;
    a->view->settings.output_height = 720;
    a->view->settings.output_fps = 30;
    a->view->settings.ui_theme = a->theme_mode;
    a->view->persisted_settings = a->view->settings;
    a->view->outputs_checked = true;
    a->view->features.camera = true;
    a->view->features.list_cameras = true;
    a->view->features.list_sizes = true;
    a->view->features.list_encoders = true;
    a->view->features.camera_fps = true;
    a->view->features.zoom = true;
    a->view->features.adb_pair = true;
    a->view->features.adb_mdns = true;
    a->view->features.list_displays = true;
    a->view->features.max_fps = true;
    a->view->features.capture_orientation = true;
    awm_copy(a->view->adb_version, sizeof(a->view->adb_version), "Android Debug Bridge version 1.0.41");
    awm_copy(a->view->scrcpy_version, sizeof(a->view->scrcpy_version), "scrcpy 5.0.1");
    awm_copy(a->view->capture_version, sizeof(a->view->capture_version), "scrcpy-awm 5.0.1");

    if (with_devices) {
        a->view->camera_registered = true;
        a->view->microphone_installed = true;
        awm_wcopy(a->view->camera_name, 256, L"WinDroid Camera");
        awm_wcopy(a->view->microphone_name, 256, L"WinDroid Microphone");

        a->view->devices.count = 2;
        Device *d0 = &a->view->devices.items[0];
        awm_copy(d0->serial, sizeof(d0->serial), "3A141FDH3000AB");
        awm_copy(d0->model, sizeof(d0->model), "Pixel 9 Pro");
        awm_copy(d0->transport_id, sizeof(d0->transport_id), "4");
        awm_copy(d0->android, sizeof(d0->android), "15");
        d0->sdk = 35; d0->state = DEV_AUTHORIZED; d0->transport = TRANSPORT_USB;

        Device *d1 = &a->view->devices.items[1];
        awm_copy(d1->serial, sizeof(d1->serial), "192.168.1.44:41289");
        awm_copy(d1->model, sizeof(d1->model), "Galaxy S24 Ultra");
        awm_copy(d1->transport_id, sizeof(d1->transport_id), "7");
        awm_copy(d1->android, sizeof(d1->android), "15");
        d1->sdk = 35; d1->state = DEV_UNAUTHORIZED; d1->transport = TRANSPORT_WIRELESS;

        a->view->phone_count = 2;
        MdnsPhone *p0 = &a->view->phones[0];
        awm_copy(p0->name, sizeof(p0->name), "adb-pixel9pro-7A2F");
        awm_copy(p0->connect_address, sizeof(p0->connect_address), "192.168.1.40:41289");
        p0->has_connect = true;

        MdnsPhone *p1 = &a->view->phones[1];
        awm_copy(p1->name, sizeof(p1->name), "adb-oneplus13-9C11");
        awm_copy(p1->pair_address, sizeof(p1->pair_address), "192.168.1.52:39411");
        p1->has_pair = true;

        awm_copy(a->view->capabilities_serial, sizeof(a->view->capabilities_serial), d0->serial);
        awm_copy(a->view->capabilities_transport, sizeof(a->view->capabilities_transport), d0->transport_id);
        a->view->capabilities_camera_ok = true;
        a->view->capabilities_screen_ok = true;
        a->view->capabilities.camera_count = 3;
        awm_copy(a->view->capabilities.cameras[0].id, 80, "0"); awm_copy(a->view->capabilities.cameras[0].facing, 32, "back");
        a->view->capabilities.cameras[0].width = 1920; a->view->capabilities.cameras[0].height = 1080;
        awm_copy(a->view->capabilities.cameras[1].id, 80, "1"); awm_copy(a->view->capabilities.cameras[1].facing, 32, "front");
        a->view->capabilities.cameras[1].width = 1920; a->view->capabilities.cameras[1].height = 1080;
        awm_copy(a->view->capabilities.cameras[2].id, 80, "2"); awm_copy(a->view->capabilities.cameras[2].facing, 32, "back");
        a->view->capabilities.cameras[2].width = 3840; a->view->capabilities.cameras[2].height = 2160;
        a->view->displays.count = 1;
        a->view->displays.recognized = true;
        a->view->displays.items[0].id = 0;
        a->view->displays.items[0].width = 1080;
        a->view->displays.items[0].height = 2400;
        a->view->displays.items[0].size_known = true;

        a->selected = *d0;
        a->inspected = *d0;
        native_capture_default(&a->profile, CAPTURE_CAMERA, 0);
        a->profile.audio = true; /* show meter + mute row on populated capture fixture */
        awm_copy(a->view->notice, sizeof(a->view->notice), "Ready to start.");
    } else {
        a->view->camera_registered = false;
        a->view->microphone_installed = false;
        awm_wcopy(a->view->camera_name, 256, L"WinDroid Camera");
        awm_wcopy(a->view->microphone_name, 256, L"WinDroid Microphone");
        memset(&a->selected, 0, sizeof(a->selected));
        memset(&a->inspected, 0, sizeof(a->inspected));
        native_capture_default(&a->profile, CAPTURE_CAMERA, 0);
        a->profile.audio = false;
        a->view->notice[0] = 0;
    }

    awm_copy(a->view->diagnostics, sizeof(a->view->diagnostics),
             "07:00:15  INFO   Configuration · Operation completed · Load settings\r\n"
             "07:00:15  INFO   ADB transport · Operation started · ADB check\r\n"
             "07:00:15  INFO   ADB transport · Operation completed · ADB check\r\n"
             "07:00:15  INFO   Media Foundation camera · Operation started · Camera publication\r\n"
             "07:00:15  INFO   WaveRT microphone · Operation started · Microphone probe\r\n"
             "07:00:15  INFO   ADB transport · Operation started · Device tracking\r\n"
             "07:00:15  INFO   ADB transport · Operation started · Device inspection\r\n"
             "07:00:15  INFO   ADB transport · Operation completed · Device inspection\r\n"
             "07:00:15  INFO   Wireless discovery · Operation started · Discovery\r\n"
             "07:00:15  INFO   Wireless discovery · Operation completed · 2 phones found\r\n");
    a->view->log_entries = 10;
    a->view->log_generation++;

    a->device_key[0] = 0;
    a->caps_key[0] = 0;
    a->hide_preview = false;
    a->advanced_open = false;
    a->dev_details_open = false;
    a->dev_usb_open = false;
    a->dev_manual_open = false;
    a->pin_target_phone = -1;
    a->settings_dirty = with_devices;
    a->settings_pending = false;
    ui_profile_controls(a);
    app_ui_refresh_fixture(a);
    ui_layout(a);
    pump_messages();
}

/* Recursively validate that every visible child control fits inside its parent (except scrolled content panes)
   and that no two visible siblings overlap. */
typedef struct SiblingList {
    HWND hwnds[128];
    RECT rects[128];
    int count;
    HWND parent;
    bool check_parent_clip;
    RECT parent_client;
    const char *ctx;
} SiblingList;

static BOOL CALLBACK collect_siblings(HWND h, LPARAM l) {
    SiblingList *s = (SiblingList *)l;
    if (GetParent(h) != s->parent) return TRUE;
    if (!IsWindowVisible(h)) return TRUE;
    RECT r; GetWindowRect(h, &r);
    MapWindowPoints(NULL, s->parent, (POINT *)&r, 2);
    if (s->count < 128) {
        s->hwnds[s->count] = h;
        s->rects[s->count] = r;
        s->count++;
    }
    return TRUE;
}

static void audit_container_geometry(HWND container, bool check_parent_clip, const char *ctx) {
    if (!container || !IsWindowVisible(container)) return;
    SiblingList s = {0};
    s.parent = container;
    s.check_parent_clip = check_parent_clip;
    s.ctx = ctx;
    GetClientRect(container, &s.parent_client);
    EnumChildWindows(container, collect_siblings, (LPARAM)&s);

    for (int i = 0; i < s.count; i++) {
        RECT a = s.rects[i];
        int id_a = GetDlgCtrlID(s.hwnds[i]);
        char msg[256];
        snprintf(msg, sizeof(msg), "%s ctrl %d has positive dimensions (%ldx%ld)", ctx, id_a, a.right - a.left, a.bottom - a.top);
        check(a.right > a.left && a.bottom > a.top, "UI-G01", msg);
        if (check_parent_clip) {
            snprintf(msg, sizeof(msg), "%s ctrl %d inside parent (%ld,%ld,%ld,%ld in %ldx%ld)", ctx, id_a, a.left, a.top, a.right, a.bottom, s.parent_client.right, s.parent_client.bottom);
            check(a.left >= -1 && a.top >= -1 && a.right <= s.parent_client.right + 1 && a.bottom <= s.parent_client.bottom + 1, "UI-G01", msg);
        }
        for (int j = i + 1; j < s.count; j++) {
            RECT b = s.rects[j], inter = {0};
            if (IntersectRect(&inter, &a, &b)) {
                /* Ignore intentional 1px shared borders on segmented toggle buttons */
                if ((inter.right - inter.left) <= 1 || (inter.bottom - inter.top) <= 1) continue;
                int id_b = GetDlgCtrlID(s.hwnds[j]);
                snprintf(msg, sizeof(msg), "%s siblings %d and %d overlap by %ldx%ld", ctx, id_a, id_b, inter.right - inter.left, inter.bottom - inter.top);
                check(false, "UI-G01", msg);
            }
        }
    }
}

static bool capture_window_dib(HWND hwnd, bool client_only, int *out_w, int *out_h, void **out_bits, HBITMAP *out_bmp) {
    RECT r = {0};
    if (client_only) GetClientRect(hwnd, &r);
    else { GetWindowRect(hwnd, &r); r.right -= r.left; r.bottom -= r.top; r.left = r.top = 0; }
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) return false;

    HDC screen = GetDC(NULL);
    HDC mem = CreateCompatibleDC(screen);
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = SelectObject(mem, bmp);

    BOOL ok = PrintWindow(hwnd, mem, (client_only ? PW_CLIENTONLY : 0) | PW_RENDERFULLCONTENT);
    /* Check if PrintWindow returned a blank/all-black capture (happens on uncomposed shaped WS_POPUP windows) */
    bool all_zero = true;
    if (ok && bits) {
        const uint32_t *px = (const uint32_t *)bits;
        for (int i = 0; i < w * h; i++) if ((px[i] & 0x00FFFFFFu) != 0) { all_zero = false; break; }
    }
    if (!ok || all_zero) {
        SendMessageW(hwnd, WM_PRINT, (WPARAM)mem, PRF_CLIENT | PRF_CHILDREN | PRF_ERASEBKGND | PRF_NONCLIENT);
        ok = TRUE;
    }

    /* Respect shaped WS_POPUP regions (e.g. pointer shoulders on Device Chooser / QR popup) */
    HRGN wrgn = CreateRectRgn(0, 0, 0, 0);
    bool has_rgn = (!client_only && wrgn && GetWindowRgn(hwnd, wrgn) != ERROR);

    /* Ensure opaque alpha inside window region and transparent outside shaped pointer shoulders */
    bool has_variance = false;
    if (bits) {
        uint32_t *px = (uint32_t *)bits;
        uint32_t first = 0; bool have_first = false;
        for (int py = 0; py < h; py++) {
            for (int px_i = 0; px_i < w; px_i++) {
                int idx = py * w + px_i;
                if (has_rgn && !PtInRegion(wrgn, px_i, py)) {
                    px[idx] = 0x00000000u;
                    continue;
                }
                uint32_t rgb = px[idx] & 0x00FFFFFFu;
                if (!have_first) { first = rgb; have_first = true; }
                else if (rgb != first) has_variance = true;
                px[idx] = rgb | 0xFF000000u;
            }
        }
    }
    if (wrgn) DeleteObject(wrgn);

    SelectObject(mem, old);
    DeleteDC(mem);
    ReleaseDC(NULL, screen);
    if (!ok || !has_variance) { DeleteObject(bmp); return false; }
    *out_w = w; *out_h = h; *out_bits = bits; *out_bmp = bmp;
    return true;
}

static bool save_window_png(HWND hwnd, const wchar_t *path, bool client_only) {
    int w = 0, h = 0; void *bits = NULL; HBITMAP bmp = NULL;
    if (!capture_window_dib(hwnd, client_only, &w, &h, &bits, &bmp)) return false;

    bool saved = false;
    IWICImagingFactory *fac = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&fac))) {
        IWICStream *stream = NULL;
        IWICBitmapEncoder *enc = NULL;
        IWICBitmapFrameEncode *frame = NULL;
        if (SUCCEEDED(IWICImagingFactory_CreateStream(fac, &stream)) &&
            SUCCEEDED(IWICStream_InitializeFromFilename(stream, path, GENERIC_WRITE)) &&
            SUCCEEDED(IWICImagingFactory_CreateEncoder(fac, &GUID_ContainerFormatPng, NULL, &enc)) &&
            SUCCEEDED(IWICBitmapEncoder_Initialize(enc, (IStream *)stream, WICBitmapEncoderNoCache)) &&
            SUCCEEDED(IWICBitmapEncoder_CreateNewFrame(enc, &frame, NULL))) {
            WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
            if (SUCCEEDED(IWICBitmapFrameEncode_Initialize(frame, NULL)) &&
                SUCCEEDED(IWICBitmapFrameEncode_SetSize(frame, (UINT)w, (UINT)h)) &&
                SUCCEEDED(IWICBitmapFrameEncode_SetPixelFormat(frame, &fmt)) &&
                SUCCEEDED(IWICBitmapFrameEncode_WritePixels(frame, (UINT)h, (UINT)(w * 4), (UINT)(w * h * 4), (BYTE *)bits)) &&
                SUCCEEDED(IWICBitmapFrameEncode_Commit(frame)) &&
                SUCCEEDED(IWICBitmapEncoder_Commit(enc))) {
                saved = true;
            }
        }
        if (frame) IWICBitmapFrameEncode_Release(frame);
        if (enc) IWICBitmapEncoder_Release(enc);
        if (stream) IWICStream_Release(stream);
        IWICImagingFactory_Release(fac);
    }

    DeleteObject(bmp);
    return saved;
}

static void render_view(AppUI *a, HWND target, bool client_only, const wchar_t *dir, const wchar_t *filename) {
    (void)a;
    if (!target) return;
    pump_messages();
    RedrawWindow(target, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    pump_messages();
    if (!dir || !dir[0]) {
        /* Even without --render-dir, assert window renders non-blank content! */
        int w = 0, h = 0; void *bits = NULL; HBITMAP bmp = NULL;
        bool ok = capture_window_dib(target, client_only, &w, &h, &bits, &bmp);
        if (bmp) DeleteObject(bmp);
        check(ok, "UI-G01", "rendered window has non-blank visual variance");
        return;
    }
    wchar_t full[MAX_PATH];
    swprintf(full, MAX_PATH, L"%s\\%s", dir, filename);
    bool saved = save_window_png(target, full, client_only);
    check(saved, "UI-G01", "PNG capture succeeded with non-blank visual content");
}

typedef struct ScrollAudit { int writes, native_draws, paints; } ScrollAudit;

static LRESULT CALLBACK audit_scroll_messages(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    (void)id;
    ScrollAudit *audit = (ScrollAudit *)ref;
    if (m == SBM_SETSCROLLINFO) {
        audit->writes++;
        if (w) audit->native_draws++;
    }
    if (m == WM_PAINT) audit->paints++;
    return DefSubclassProc(h, m, w, l);
}

static void audit_scrollbar(AppUI *a, bool diagnostics) {
    HWND bar = a->controls[diagnostics ? UI_DIAG_VSCROLL : UI_SET_SCROLL];
    HWND page = a->pages[diagnostics ? 3 : 2];
    HWND log = a->controls[UI_LOG];
    if (diagnostics) {
        /* Force overflow even when the default fixture log fits the viewport. */
        for (int i = 0; i < 40; ++i) strcat_s(a->view->diagnostics, sizeof(a->view->diagnostics), "Scroll test\r\n");
        diagnostics_page_update(a);
    }
    UpdateWindow(bar);
    ScrollAudit audit = {0};
    check(SetWindowSubclass(bar, audit_scroll_messages, 1, (DWORD_PTR)&audit),
          "UI-G17", "observe scrollbar updates");
    for (int i = 0; i < 20; ++i) {
        if (diagnostics) diagnostics_page_update(a);
        else settings_page_scroll(a);
        UpdateWindow(bar);
    }
    check(!audit.writes && !audit.paints, "UI-G17", diagnostics
          ? "stationary log keeps its scrollbar untouched" : "unchanged Settings viewport skips scrollbar updates");
    int start = GetScrollPos(bar, SB_CTL);
    SendMessageW(page, WM_MOUSEWHEEL, MAKEWPARAM(0, start ? WHEEL_DELTA : -WHEEL_DELTA), 0);
    UpdateWindow(bar);
    int moved = GetScrollPos(bar, SB_CTL);
    int actual = diagnostics ? (int)SendMessageW(log, EM_GETFIRSTVISIBLELINE, 0, 0) : a->settings_scroll;
    check(moved != start && moved == actual && audit.paints > 0, "UI-G17", "wheel repaints and tracks scrolled content");
    SendMessageW(page, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 1), (LPARAM)bar);
    check(GetScrollPos(bar, SB_CTL) == 1, "UI-G17", "thumb tracking updates scroll position");
    if (diagnostics) {
        SendMessageW(log, EM_SETSEL, 0, 0);
        SendMessageW(log, EM_SCROLLCARET, 0, 0);
        check(GetScrollPos(bar, SB_CTL) == 0, "UI-G17", "log scrollbar follows caret scrolling");
        strcat_s(a->view->diagnostics, sizeof(a->view->diagnostics), "Another entry\r\n");
        diagnostics_page_update(a);
        int first = (int)SendMessageW(log, EM_GETFIRSTVISIBLELINE, 0, 0);
        check(first > 0 && GetScrollPos(bar, SB_CTL) == first, "UI-G17", "follow tracks new log entries");
        diagnostics_page_command(a, UI_DIAG_CLEAR, BN_CLICKED);
        check(GetScrollPos(bar, SB_CTL) == 0, "UI-G17", "clearing the log resets its scrollbar");
        UpdateWindow(bar);
        audit.writes = audit.paints = 0;
        diagnostics_page_update(a);
        UpdateWindow(bar);
        check(!audit.writes && !audit.paints, "UI-G17", "empty log has no repeated scrollbar repaint");
    }
    check(!audit.native_draws, "UI-G17", diagnostics
          ? "log never requests native scrollbar painting" : "Settings never requests native scrollbar painting");
    RemoveWindowSubclass(bar, audit_scroll_messages, 1);
    if (!diagnostics) SendMessageW(page, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, start), (LPARAM)bar);
}

static void audit_toolbar_fonts(AppUI *a) {
    HFONT text[] = {a->font, a->font_med, a->heading, a->font_small, a->font_title, a->mono};
    for (unsigned i = 0; i < ARRAYSIZE(text); ++i) {
        LOGFONTW lf;
        check(GetObjectW(text[i], sizeof(lf), &lf) && lf.lfQuality == CLEARTYPE_QUALITY,
              "UI-G16", "all text styles request ClearType");
    }
    HWND button = a->controls[UI_CAPTURE_REFRESH];
    HDC dc = GetDC(button);
    HFONT old = SelectObject(dc, a->icons);
    WORD glyph = 0;
    SIZE size = {0};
    RECT client;
    GetClientRect(button, &client);
    check(GetGlyphIndicesW(dc, UI_ICON_REFRESH, 1, &glyph, GGI_MARK_NONEXISTING_GLYPHS) == 1 &&
          glyph != 0 && glyph != 0xffff, "UI-G16", "refresh glyph available in the selected font");
    check(GetTextExtentPoint32W(dc, UI_ICON_REFRESH, 1, &size) && size.cx >= ui_px(a, 14) &&
          size.cx < client.right && size.cy < client.bottom, "UI-G16", "refresh icon scales and fits its button");
    SelectObject(dc, old);
    ReleaseDC(button, dc);
}

int wmain(int argc, wchar_t **argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX ic = {sizeof(ic), ICC_STANDARD_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&ic);

    const wchar_t *render_dir = NULL, *readme_dir = NULL;
    for (int i = 1; i + 1 < argc; i++) {
        if (!wcscmp(argv[i], L"--render-dir")) render_dir = argv[i + 1];
        else if (!wcscmp(argv[i], L"--render-readme")) readme_dir = argv[i + 1];
    }
    if (render_dir) CreateDirectoryW(render_dir, NULL);
    if (readme_dir) CreateDirectoryW(readme_dir, NULL);

    /* UI-G02: Default clean-state client size 1120x720 at 96 DIP (Dark theme = 2) */
    AppUI *a = app_ui_create_fixture(GetModuleHandleW(NULL), 1120, 720, 96, 2);
    check(a != NULL && a->window != NULL, "UI-G01", "fixture main window created");
    if (!a) return 1;

    RECT cr; GetClientRect(a->window, &cr);
    check(ui_dip(a, cr.right) == 1120 && ui_dip(a, cr.bottom) == 720, "UI-G02", "default client size is 1120x720 DIP");

    /* Show off-focus so PrintWindow captures complete live controls */
    ShowWindow(a->window, SW_SHOWNOACTIVATE);
    pump_messages();

    /* 1. Capture Populated 1120x720 Dark */
    populate_standard_fixture(a, true);
    ui_switch_page(a, 0);
    resize_client(a, 1120, 720);
    audit_container_geometry(a->window, true, "dark-1120-shell");
    audit_container_geometry(a->pages[0], true, "dark-1120-capture");
    audit_container_geometry(a->preview_header, true, "dark-1120-preview-hdr");
    audit_container_geometry(a->property_content, false, "dark-1120-inspector");
    audit_container_geometry(a->controls[UI_OUTPUT_STRIP], true, "dark-1120-outputs");

    check(ui_dip(a, a->output_strip_rect.bottom - a->output_strip_rect.top) <= 76 && IsWindowVisible(a->controls[UI_OUTPUT_STRIP]), "UI-G05", "Outputs strip <=76 DIP and visible on Capture");
    HWND tab_spin = FindWindowExW(a->controls[UI_TABS], NULL, UPDOWN_CLASSW, NULL);
    check(!tab_spin || !IsWindowVisible(tab_spin), "UI-G01", "Navigation tabs fit cleanly without horizontal spin arrows");
    int insp_w = ui_dip(a, a->inspector_rect.right - a->inspector_rect.left);
    int prev_w = ui_dip(a, a->preview_rect.right - a->preview_rect.left);
    int prev_h = ui_dip(a, a->preview_rect.bottom - a->preview_rect.top);
    check(insp_w == 328, "UI-G06", "Inspector width == 328 DIP at 1120x720");
    check(prev_w == 756 && prev_h == 493, "UI-G06", "Preview outer frame == 756x493 DIP at 1120x720");
    check(ui_dip(a, a->preview_header_rect.bottom - a->preview_header_rect.top) == 41, "UI-G07", "Preview header is 41 DIP");
    render_view(a, a->window, true, render_dir, L"dark_01_capture_1120x720.png");
    audit_toolbar_fonts(a);

    /* 2. Capture Empty 1120x720 Dark */
    populate_standard_fixture(a, false);
    ui_switch_page(a, 0);
    resize_client(a, 1120, 720);
    audit_container_geometry(a->pages[0], true, "dark-1120-capture-empty");
    render_view(a, a->window, true, render_dir, L"dark_02_capture_empty_1120x720.png");

    /* 3. Capture Screen Mode 1120x720 Dark */
    populate_standard_fixture(a, true);
    native_capture_default(&a->profile, CAPTURE_SCREEN, 0);
    a->profile.audio = true;
    ui_profile_controls(a);
    capture_page_update(a);
    ui_layout(a);
    audit_container_geometry(a->property_content, false, "dark-1120-capture-screen");
    render_view(a, a->window, true, render_dir, L"dark_03_capture_screen_1120x720.png");

    /* 4. Capture Hidden Preview 1120x720 Dark (UI-G08) */
    native_capture_default(&a->profile, CAPTURE_CAMERA, 0);
    a->profile.audio = true;
    ui_profile_controls(a);
    capture_page_update(a);
    capture_toggle_preview(a);
    RECT pbar; GetWindowRect(a->preview_collapsed_bar, &pbar);
    check(a->hide_preview && ui_dip(a, pbar.bottom - pbar.top) <= 44, "UI-G08", "Hidden preview collapses to <= 44 DIP bar");
    check(ui_dip(a, a->inspector_rect.right - a->inspector_rect.left) <= 680 && ui_dip(a, a->inspector_rect.right - a->inspector_rect.left) >= 500, "UI-G08", "Inspector expands & clamps <= 680 DIP when preview hidden");
    render_view(a, a->window, true, render_dir, L"dark_04_capture_hidden_preview_1120x720.png");
    capture_toggle_preview(a);

    /* 5. Capture Wide 1440x900 Dark */
    resize_client(a, 1440, 900);
    check(ui_dip(a, a->inspector_rect.right - a->inspector_rect.left) == 360, "UI-G06", "Inspector width == 360 DIP at 1440x900");
    audit_container_geometry(a->pages[0], true, "dark-1440-capture");
    render_view(a, a->window, true, render_dir, L"dark_05_capture_wide_1440x900.png");

    /* 6. Capture Compact 800x540 Dark (UI-G03) */
    resize_client(a, 800, 540);
    check(ui_dip(a, a->inspector_rect.right - a->inspector_rect.left) == 288, "UI-G06", "Inspector width == 288 DIP at 800x540");
    check(ui_dip(a, a->preview_rect.right - a->preview_rect.left) == 488 && ui_dip(a, a->preview_rect.bottom - a->preview_rect.top) == 311, "UI-G06", "Preview outer frame == 488x311 DIP at 800x540");
    check(ui_dip(a, a->nav_rect.bottom - a->nav_rect.top) == 57, "UI-G04", "Compact nav bar height == 57 DIP at 800x540");
    audit_container_geometry(a->window, true, "dark-800-shell");
    audit_container_geometry(a->pages[0], true, "dark-800-capture");
    audit_container_geometry(a->preview_header, true, "dark-800-preview-hdr");
    render_view(a, a->window, true, render_dir, L"dark_06_capture_compact_800x540.png");

    /* 7. Device Chooser Popover (UI-G14) */
    device_chooser_open(a);
    pump_messages();
    RECT chr_compact; GetWindowRect(a->chooser_popup, &chr_compact);
    check(a->chooser_popup != NULL && ui_dip(a, chr_compact.bottom - chr_compact.top) <= 380, "UI-G14", "Device Chooser height <= 380 DIP at 800x540");
    device_chooser_close(a);

    resize_client(a, 1120, 720);
    device_chooser_open(a);
    pump_messages();
    RECT chr_std; GetWindowRect(a->chooser_popup, &chr_std);
    check(a->chooser_popup != NULL && ui_dip(a, chr_std.right - chr_std.left) == 442 && ui_dip(a, chr_std.bottom - chr_std.top) == 397, "UI-G14", "Device Chooser exact size 442x397 DIP at 1120x720");
    render_view(a, a->chooser_popup, false, render_dir, L"dark_07_device_chooser_popover.png");
    device_chooser_close(a);

    /* 8 & 9. Devices Page 1120x720 & 800x540 Dark (UI-G05, UI-G10, UI-G13) */
    ui_switch_page(a, 1);
    check(!IsWindowVisible(a->controls[UI_OUTPUT_STRIP]), "UI-G05", "Outputs strip hidden on Devices page");
    check(a->pal.surface != a->pal.accent && a->pal.text != a->pal.surface, "UI-G13", "Selected-row child buttons retain standard surface/text contrast");
    audit_container_geometry(a->devices_content, false, "dark-1120-devices");
    render_view(a, a->window, true, render_dir, L"dark_08_devices_1120x720.png");

    resize_client(a, 800, 540);
    audit_container_geometry(a->devices_content, false, "dark-800-devices");
    render_view(a, a->window, true, render_dir, L"dark_09_devices_compact_800x540.png");

    /* 10. Pair with QR Popover (UI-G12) */
    resize_client(a, 1120, 720);
    qr_popup_open(a, a->controls[UI_DEV_WL_QR]);
    pump_messages();
    check(a->qr_popup != NULL && a->qr_code.size >= 21, "UI-G12", "Pair with QR opens and generates valid QR module matrix");
    check(awm_qr_get_module(&a->qr_code, 0, 0) && !awm_qr_get_module(&a->qr_code, 1, 1) && awm_qr_get_module(&a->qr_code, 2, 2), "UI-G12", "QR top-left finder pattern valid");
    render_view(a, a->qr_popup, false, render_dir, L"dark_10_pair_qr_popover.png");
    qr_popup_close(a);
    check(a->qr_popup == NULL && a->qr_password[0] == 0 && a->qr_service[0] == 0 && a->qr_code.size == 0, "UI-G12", "Pair with QR dismisses and wipes secret state");

    /* 11 & 12. Settings Page 1120x720 & 800x540 Dark (UI-G05, UI-G10) */
    ui_switch_page(a, 2);
    check(!IsWindowVisible(a->controls[UI_OUTPUT_STRIP]), "UI-G05", "Outputs strip hidden on Settings page");
    check(ui_dip(a, a->set_cards[0].left) == 118 && ui_dip(a, a->set_cards[0].right - a->set_cards[0].left) == 860, "UI-G10", "Settings 860 DIP stack centered symmetrically in 1096 DIP usable page");
    RECT save_btn_r; GetWindowRect(a->controls[UI_SET_SAVE], &save_btn_r);
    check(ui_dip(a, save_btn_r.right - save_btn_r.left) >= 114, "UI-G10", "Settings Save settings button wide enough to avoid caption ellipsis");
    audit_container_geometry(a->settings_footer, true, "dark-1120-settings-footer");
    audit_container_geometry(a->settings_content, false, "dark-1120-settings");
    render_view(a, a->window, true, render_dir, L"dark_11_settings_1120x720.png");

    resize_client(a, 800, 540);
    audit_container_geometry(a->settings_footer, true, "dark-800-settings-footer");
    render_view(a, a->window, true, render_dir, L"dark_12_settings_compact_800x540.png");
    audit_scrollbar(a, false);

    /* 13 & 14. Diagnostics Page 1120x720 & 800x540 Dark (UI-G05, UI-G09) */
    resize_client(a, 1120, 720);
    ui_switch_page(a, 3);
    check(!IsWindowVisible(a->controls[UI_OUTPUT_STRIP]), "UI-G05", "Outputs strip hidden on Diagnostics page");
    check(ui_dip(a, a->diag_summary_rect.bottom - a->diag_summary_rect.top) <= 114, "UI-G09", "Diagnostics pipeline summary <= 114 DIP");
    audit_container_geometry(a->pages[3], true, "dark-1120-diagnostics");
    render_view(a, a->window, true, render_dir, L"dark_13_diagnostics_1120x720.png");

    resize_client(a, 800, 540);
    audit_container_geometry(a->pages[3], true, "dark-800-diagnostics");
    render_view(a, a->window, true, render_dir, L"dark_14_diagnostics_compact_800x540.png");

    /* 15. Test Input Dialog (UI-G15 at 800x540 and 1120x720) */
    ui_switch_page(a, 0);
    receiver_dialog_open(a);
    pump_messages();
    RECT par800, dlg800; GetWindowRect(a->window, &par800); GetWindowRect(a->receiver_dialog, &dlg800);
    check(a->receiver_dialog != NULL && dlg800.left >= par800.left && dlg800.right <= par800.right && dlg800.top >= par800.top && dlg800.bottom <= par800.bottom,
          "UI-G15", "Test input dialog fits inside 800x540 parent bounds");
    receiver_dialog_close(a);

    resize_client(a, 1120, 720);
    receiver_dialog_open(a);
    pump_messages();
    RECT par1120, dlg1120, rcv_cli; GetWindowRect(a->window, &par1120); GetWindowRect(a->receiver_dialog, &dlg1120); GetClientRect(a->receiver_dialog, &rcv_cli);
    check(a->receiver_dialog != NULL && dlg1120.left >= par1120.left && dlg1120.right <= par1120.right && dlg1120.top >= par1120.top && dlg1120.bottom <= par1120.bottom,
          "UI-G15", "Test input dialog fits inside 1120x720 parent bounds");
    check(ui_dip(a, rcv_cli.right) == 700 && ui_dip(a, rcv_cli.bottom) == 640, "UI-G15", "Test input dialog client area == 700x640 DIP at 1120x720");
    render_view(a, a->receiver_dialog, true, render_dir, L"dark_15_test_input_dialog.png");
    receiver_dialog_close(a);

    /* Light Theme 4 Pages (UI-G11) */
    a->view->settings.ui_theme = 1;
    a->view->persisted_settings.ui_theme = 1;
    a->settings_dirty = false;
    ui_theme_update(a, 1, true);
    settings_page_update(a);
    a->settings_dirty = true;
    check(!a->dark && a->pal.bg == 0x00F3F3F3 && a->pal.surface == 0x00FFFFFF && a->pal.accent == 0x00B85F00, "UI-G11", "Light theme palette tokens match exact spec");
    ui_switch_page(a, 0); render_view(a, a->window, true, render_dir, L"light_01_capture_1120x720.png");
    ui_switch_page(a, 1); render_view(a, a->window, true, render_dir, L"light_02_devices_1120x720.png");
    ui_switch_page(a, 2); render_view(a, a->window, true, render_dir, L"light_03_settings_1120x720.png");
    ui_switch_page(a, 3); render_view(a, a->window, true, render_dir, L"light_04_diagnostics_1120x720.png");

    /* Verify High-Contrast palette tokens directly */
    ThemePalette hcd, hcl;
    ui_palette_fill(&hcd, true, true);
    ui_palette_fill(&hcl, false, true);
    check(hcd.bg == 0x00000000 && hcd.text == 0x00FFFFFF && hcl.bg == 0x00FFFFFF && hcl.text == 0x00000000, "UI-G11", "High-contrast Dark & Light tokens match spec");

    /* Optional public README screenshot export reflecting honest Windows default state (Audio Off, Mic unavailable) */
    if (readme_dir) {
        populate_standard_fixture(a, true);
        a->view->microphone_installed = false;
        a->profile.audio = false;
        a->view->settings.ui_theme = 2;
        a->view->persisted_settings.ui_theme = 2;
        a->settings_dirty = false;
        ui_profile_controls(a);
        ui_theme_update(a, 2, true);
        app_ui_refresh_fixture(a);
        ui_switch_page(a, 0);
        resize_client(a, 1120, 720);
        render_view(a, a->window, true, readme_dir, L"app-capture-dark.png");
        render_view(a, a->window, true, readme_dir, L"app-capture.png");

        a->view->settings.ui_theme = 1;
        a->view->persisted_settings.ui_theme = 1;
        ui_theme_update(a, 1, true);
        app_ui_refresh_fixture(a);
        render_view(a, a->window, true, readme_dir, L"app-capture-light.png");
    }

    /* Recreate fonts as Windows does when moving the window to a 125% display. */
    ui_switch_page(a, 0);
    ui_theme_update(a, 2, true);
    RECT suggested;
    GetWindowRect(a->window, &suggested);
    SendMessageW(a->window, WM_DPICHANGED, MAKELONG(120, 120), (LPARAM)&suggested);
    resize_client(a, 1120, 720);
    audit_toolbar_fonts(a);
    render_view(a, a->window, true, render_dir, L"dark_capture_125pct.png");
    ui_switch_page(a, 3);
    audit_scrollbar(a, true);
    app_ui_destroy_fixture(a);
    CoUninitialize();

    printf("awm-ui-layout-tests: %d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures ? 1 : 0;
}
