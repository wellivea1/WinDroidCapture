# WinDroid Capture — Final Windows UI Template & Parity Contract

**Status:** Authoritative Win32/C17 implementation and visual verification template

**Co-authored with:** GPT-6.3-Astra (`xhigh`) from the `TuxDroidCapture` Parity Package (`01_WINDOWS_PARITY_GUIDE.md`, `02_UX_IMPROVEMENTS_AND_LESSONS_LEARNED.md`, `03_KNOWN_WINDOWS_ISSUES.md`, `specs/UI_TEMPLATE.md`, `specs/style.css`, and the 21-image visual reference gallery).

---

## 1. Platform Boundary

- **Match verbatim:** Flat single-color utility surfaces (`<= 2` DIP corner radius, crisp `1` DIP structural and control borders, zero decorative gradients/shadows), exact 22-token Dark / Light / High-Contrast Dark / High-Contrast Light palettes, responsive pixel budgets (`1120×720` DIP default, `800×540` DIP minimum across all 4 pages, `1440×900` DIP wide), Capture-only Outputs strip, full-width bottom action band, unified Device Chooser popup, correlated nearby wireless phones + inline 6-digit Pair & Connect + Pair with QR, centered Settings cards + persistent sticky `Save settings` footer, Diagnostics pipeline summary + sticky stage header + 58%/42% splitter + incremental log, and bounded Test input local receiver dialog.
- **Keep Windows-native subsystems:** Media Foundation Virtual Camera / FrameServer (`awm-camera-source.dll`), WaveRT virtual microphone driver (`drivers/microphone/`), D3D11/D3D11VA hardware decode & GPU shaders, Win32 pure C17 owner-draw controls (zero external UI toolkits), DPAPI encrypted settings, `BCryptGenRandom` + embedded MIT `qrcodegen` for QR pairing, and Windows `adb mdns services` / `host:track-devices-l`.

---

## 2. Exact Win32 `COLORREF` Theme Tokens (`0x00BBGGRR`)

All 22 palette tokens verified 1:1 against `specs/style.css`:

| Token | Dark (`COLORREF`) | Light (`COLORREF`) | HC Dark (`COLORREF`) | HC Light (`COLORREF`) |
| --- | --- | --- | --- | --- |
| `bg` | `0x001E1B19` (`#191B1E`) | `0x00F3F3F3` (`#F3F3F3`) | `0x00000000` | `0x00FFFFFF` |
| `surface` | `0x002C2825` (`#25282C`) | `0x00FFFFFF` (`#FFFFFF`) | `0x00000000` | `0x00FFFFFF` |
| `surface_alt` | `0x00272320` (`#202327`) | `0x00EFECEA` (`#EAECEF`) | `0x00000000` | `0x00FFFFFF` |
| `nav` | `0x00151210` (`#101215`) | `0x00ECE8E5` (`#E5E8EC`) | `0x00000000` | `0x00FFFFFF` |
| `text` | `0x00EDEAE8` (`#E8EAED`) | `0x00202020` (`#202020`) | `0x00FFFFFF` | `0x00000000` |
| `muted` | `0x00B0A69E` (`#9EA6B0`) | `0x006D655F` (`#5F656D`) | `0x00E6E6E6` | `0x00202020` |
| `border` | `0x00544C46` (`#464C54`) | `0x00CBC4BF` (`#BFC4CB`) | `0x00FFFFFF` | `0x00000000` |
| `control_border` | `0x00988B80` (`#808B98`) | `0x00867B73` (`#737B86`) | `0x00FFFFFF` | `0x00000000` |
| `accent` | `0x00B85F00` (`#005FB8`) | `0x00B85F00` (`#005FB8`) | `0x0000FFFF` (`#FFFF00`) | `0x00913F00` (`#003F91`) |
| `on_accent` | `0x00FFFFFF` (`#FFFFFF`) | `0x00FFFFFF` (`#FFFFFF`) | `0x00000000` | `0x00FFFFFF` |
| `accent_hover` | `0x00C96B09` (`#096BC9`) | `0x00A65500` (`#0055A6`) | `0x0000FFFF` | `0x00913F00` |
| `accent_pressed` | `0x00874800` (`#004887`) | `0x00874800` (`#004887`) | `0x00FFFFFF` | `0x00000000` |
| `hover` | `0x003B3530` (`#30353B`) | `0x00F2EDE9` (`#E9EDF2`) | `0x00242424` | `0x00E0E0E0` |
| `pressed` | `0x00433B34` (`#343B43`) | `0x00EBE3DC` (`#DCE3EB`) | `0x00383838` | `0x00C8C8C8` |
| `focus` | `0x00FFB773` (`#73B7FF`) | `0x00B85F00` (`#005FB8`) | `0x00FFFF00` (`#00FFFF`) | `0x00000000` |
| `warning` | `0x0059BDF4` (`#F4BD59`) | `0x0000578A` (`#8A5700`) | `0x0080FFFF` | `0x00004068` |
| `success` | `0x008DDF6B` (`#6BDF8D`) | `0x00337313` (`#137333`) | `0x0080FF80` | `0x00005A00` |
| `info` | `0x00FFB773` (`#73B7FF`) | `0x009E5A00` (`#005A9E`) | `0x00FFDF80` | `0x00913F00` |
| `error` | `0x007D7DFF` (`#FF7D7D`) | `0x001E26B3` (`#B3261E`) | `0x009999FF` | `0x00000090` |
| `preview` | `0x00000000` (`#000000`) | `0x00000000` (`#000000`) | `0x00000000` | `0x00000000` |
| `preview_text` | `0x00DCDCDC` (`#DCDCDC`) | `0x00DCDCDC` (`#DCDCDC`) | `0x00FFFFFF` | `0x00FFFFFF` |
| `meter_track` | `0x00403A34` (`#343A40`) | `0x00E6E1DC` (`#DCE1E6`) | `0x00000000` | `0x00FFFFFF` |

### Typography hierarchy

Use ClearType for Windows text. Scale sizes in half-points with `MulDiv(half_points, dpi, 144)` and recreate fonts when the window changes DPI.

- **Body / Controls:** `Segoe UI`, 9.5 pt Regular (`FW_NORMAL`)
- **Tabs and primary buttons** use Segoe UI Semibold at 9.5 pt.
- **Section headings and dialog titles** use Segoe UI Semibold at 10 pt and 11 pt respectively.
- **Hints and timing badges** use Segoe UI at 8.5 pt.
- **Diagnostics log** uses Consolas at 10 pt.
- **Refresh devices** uses the Windows 11 Segoe Fluent Icons refresh glyph (`U+E72C`) at 16 DIP.

---

## 3. Deterministic DIP Layout Contract

All geometry is specified in 96-DPI logical client DIPs and scaled by `MulDiv(dip, dpi, 96)` with edge-preserving rounding (`MulDiv(x + w, dpi, 96) - MulDiv(x, dpi, 96)`).

| Component | Compact `800×540` | Default `1120×720` | Wide `1440×900` |
| --- | ---: | ---: | ---: |
| Navigation bar height | `57` | `43` | `43` |
| Page outer inset | `8` | `12` | `12` |
| Capture toolbar occupied height | `38` | `38` | `38` |
| Usable workspace width | `784` | `1096` | `1416` |
| Workspace gutter | `8` | `12` | `12` |
| Inspector outer width | `288` | `328` | `360` |
| Preview outer box | `488×311` | `756×493` | `1044×673` |
| Preview header strip (inside frame) | `41` | `41` | `41` |
| Hidden-preview bar | `36` | `36` | `36` |
| Outputs strip (Capture only) | `63` | `65` | `65` |
| Bottom action band (all pages) | `55` | `57` | `57` |
| Primary CTA (`Start Capture`) | `154×34` | `154×34` | `154×34` |
| Settings content max-width | `784` | `860` (centered) | `860` (centered) |
| Settings sticky footer | `57` | `57` | `57` |
| Diagnostics pipeline card | `<= 118` | `<= 114` | `<= 114` |
| Receiver dialog (`Test input`) | `700×492` | `700×640` | `700×640` |

### Inspector & Preview Allocation Formula
```c
const bool compact = client_w < 900;
const int inset = compact ? 8 : 12;
const int usable = client_w - 2 * inset;
int inspector = 8 * ((3 * usable + 40) / 80);
if (inspector < 288) inspector = 288;
if (inspector > 360) inspector = 360;
const int preview = usable - inset - inspector;
```

### Page-by-Page Geometry Rules
1. **Shell (`app_ui.c`, `theme.c`):**
   - Default client size `1120×720` DIP; `WM_GETMINMAXINFO` minimum `800×540` DIP.
   - Top nav bar (`44` DIP regular, `56` DIP compact): 4 flat tabs (`Capture`, `Devices`, `Settings`, `Diagnostics`, `72` DIP min-width regular / `56` DIP compact) + right-aligned 4 clickable semantic status dots (`● ADB`, `● Capture`, `● Camera`, `● Mic`, 2×2 wrapped in compact `<900` DIP). **No `UI_NOTICE` in top nav.**
   - Outputs strip (`64` DIP, Capture ONLY, `#202327` dark / `#EAECEF` light with 1 DIP top border): `Outputs` title (left), 2 compact rows (`● Camera <status>  Android Webcam Camera  [Copy]` and `● Mic <status>  WinDroid Microphone / Not installed  [Copy|Setup]`) with `[Copy]` immediately adjacent (`8` DIP gap), plus right-aligned `☐ Mute`, `[Test input]`, and compact verification status (`Not checked` / `Verified locally` / `Failed`).
   - Bottom action band (`46` DIP, persistent across all 4 pages): left `h-expand` operation message (up to 2 lines, ellipsized with full tooltip) + right contextual secondary button (`Details` or operation cancel) + primary CTA (`min-width: 128`, `height: 32`: `Select device` secondary when unselected, blue `Start Capture` / `Stop Capture` when ready/running).
2. **Capture Page (`capture_page.c`):**
   - Single-row `36` DIP top toolbar: `Device` + unified Device Chooser button (`Pixel 9 Pro · USB · Authorized  ▾`, inline left-aligned) + `↻` Refresh button (`30×28`) + `Source` + flat linked 2-segment toggle `[ Camera | Screen ]` (`locked` during Starting/Running/Reconnecting/Stopping).
   - Preview panel: `1` DIP bordered frame containing `34` DIP header (`Output preview` left, `[−] [100% ▾] [+] [Hide]` right) + full-height `#000000` body (no hardcoded 16:9 box — letterboxes actual video aspect ratio). Hiding preview collapses the canvas into a `36` DIP bar (`Preview hidden` + `[Show]`) and centers the inspector (`<= 680` DIP max width).
   - Inspector (`10` DIP inset, thin non-overlapping scrollbar, zero horizontal scroll): **Source settings** (`Camera` or `Display` + notification hint, `Profile`, `Orientation` in Screen), **Audio** (`Source` defaulting to `Off`, live peak level meter + dBFS readout, `☐ Mute output` `Live`), **Live Transform** (same position in BOTH Camera & Screen: `Rotation` `Live`, `Framing` `Live`, `☐ Horizontal Mirror` `Live`, `[Reset View]`), and collapsed `▸ Advanced` disclosure (Width/Height, FPS, Bitrate, Codec, Encoder, Hardware Zoom + explicit validation border/hint + coalesced Apply). Single Zoom owner (no duplicate inspector zoom or scaler dropdowns!).
3. **Unified Device Chooser Popup (`device_chooser.c`):**
   - Owned `WS_POPUP | WS_BORDER` anchored under the `Device` button; dismisses on outside click, `Esc`, or device selection; bounded height `min(460, floor(0.68 * parent_h))` DIP.
   - Sections: `Connected devices` (hidden when empty), `Nearby wireless phones` (`[Refresh]`, `[Pair with QR ▾]`, correlated rows with `[Wi-Fi]` pill + `[Connect]` or inline 6-digit `[Pair & Connect]`), collapsed `▸ Manual IP:port`, and full-width borderless footer `Open Devices & Wireless…`.
4. **Devices Page (`devices_page.c`, `qr_popup.c`):**
   - Usable width `>= 920` DIP: Left **57%** (`Connected devices` + `Device details` + collapsed `▸ USB setup`) | `16` DIP gutter | Right **43%** (`Nearby wireless phones` + collapsed `▸ Manual IP:port`). Below `920` DIP: single vertically scrolled column (zero horizontal overflow).
   - Selected row (`#005FB8`) colors ONLY row labels white (`#FFFFFF`); child buttons (`Select`, `Probe`, `Disconnect`) retain standard `--td-surface` / `--td-text` contrast (`UI-G13`).
   - **Pair with QR popup:** `BCryptGenRandom` ephemeral `WIFI:T:ADB;S:studio-<10>;P:<16>;;`, embedded MIT `qrcodegen`, integer-scaled crisp `208×208` black-on-white DIB with 4-module quiet zone, 2-line path, blue pending status, `Expires in 02:00` countdown, `[Cancel]`, immediate DIB wipe + `SecureZeroMemory`.
5. **Settings Page (`settings_page.c`):**
   - Vertically scrolled `860` DIP centered stack of bordered `.td-section` cards (`Outputs`, `Video`, `Appearance & Session`, `Dependencies`) + persistent `44` DIP sticky footer outside the scroller (`All changes saved` / `Unsaved changes` + `[Save settings]`).
   - `Outputs` card: Windows Virtual Camera (`Install camera` / `Register camera`) + Windows Virtual Microphone (`Microphone setup` / `Driver signing info`).
   - `Video` card: `Preferred output format` (`Next start`), `Presentation pacing` (`Next start`), `Preview scaler` (`Live`, independent), `Output scaler` (`Live`, independent).
6. **Diagnostics Page (`diagnostics_page.c`):**
   - `32` DIP top bar (`[Timing trace]` toggle + status | `[Copy redacted diagnostics]` + `[Save redacted diagnostics…]`).
   - `<= 112` DIP 3-column Windows Pipeline Summary card (`Decode`, `Renderer`, `Preview`, `Decode transfer`, `Camera transfer`, `Camera clients`, `Decode/Render/Output fallback` + `Source | Output | Playout delay`, single-line ellipsized with tooltips; `Unknown`/`Not measured` instead of misleading `0`).
   - `Observed capture stages` with sticky column header synced with horizontal scroll + `8` DIP draggable splitter (`58%` stages / `42%` log, fitting cleanly down to `800×540`) + monospace `Log` (`<N> entries`, `☑ Follow`, `[Clear log]`) updated incrementally (`EM_SETSEL`/`EM_REPLACESEL`) + allowlisted redaction (serials, LAN IPs, hostnames, `%USERPROFILE%`).
7. **Test Input Dialog (`receiver_dialog.c`):**
   - Owned dialog sized `min(700, parent_w - 32)` × `min(600, parent_h - 48)` DIP, scrollable body + persistent bottom footer (`Close` / `Cancel test`), two equal-height side-by-side cards (`WinDroid Camera` + `WinDroid Microphone`), 10-row `Local receiver evidence` grid (`Not requested` until tested), explicit scope honesty note, zero auto-highlighted text on open.

---

## 4. Acceptance Gates (`UI-G01`–`UI-G15`)

Verified automatically by `awm-ui-layout-tests.exe` + DPI-aware rendered PNG visual inspection against `images/target-dark/` and `images/target-light/`:
- `UI-G01`: Zero Win32 layout clips, zero sibling overlaps, zero unexpected errors/crashes.
- `UI-G02`: Clean-state default client size is `1120×720` DIP.
- `UI-G03`: Minimum track size `<= 800×540` DIP fits cleanly across all 4 pages.
- `UI-G04`: Only active page workspace expands vertically; nav, outputs strip, and action band keep fixed heights.
- `UI-G05`: Outputs strip height `<= 76` DIP and visible ONLY on `Capture`.
- `UI-G06`: Capture preview `>= 58%` workspace width and `>= 85%` workspace height when visible; inspector `288–360` DIP (`328` at `1120×720`).
- `UI-G07`: Preview HUD buttons fit inside `34` DIP preview header and never overlap placeholder/canvas.
- `UI-G08`: Hidden preview collapses to `<= 44` DIP bar and inspector reclaims workspace cleanly.
- `UI-G09`: Diagnostics pipeline summary `<= 112` DIP, sticky stage header pinned above vertical scroll, clean fit at `1120×720` and `800×540`.
- `UI-G10`: Devices, Settings, and Test input dialog have zero unintended horizontal overflow.
- `UI-G11`: Dark/Light/High-Contrast themes resolve immediately and switch cleanly at runtime.
- `UI-G12`: Opening and dismissing **Pair with QR** succeeds cleanly with crisp monochrome QR and zero leaks.
- `UI-G13`: Buttons inside selected Device rows retain standard surface/text contrast (never white-on-white).
- `UI-G14`: Device Chooser popup height bounded `<= 480` DIP standard / `<= 380` DIP compact.
- `UI-G15`: Test input dialog fits inside parent window bounds at both `1120×720` and `800×540` with footer actions visible.
- `UI-G16` checks ClearType and verifies that the refresh glyph exists and fits the button at 100% and 125% scaling.
- `UI-G17` checks that Settings and Diagnostics leave stationary scrollbars alone. Scrolling updates the custom thumb without drawing a second native thumb. The log scrollbar tracks caret movement, new entries with Follow enabled, and Clear log.
