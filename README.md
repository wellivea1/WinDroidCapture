<div align="center">

<img src="src/assets/windroid-capture-256.png" alt="WinDroid Capture logo" width="88" height="88">

# WinDroid Capture

**Your Android camera or screen — right in your Windows webcam menu.**

![Windows 11 x64](https://img.shields.io/badge/Windows_11-x64-0078D4?style=flat-square)
![Early release](https://img.shields.io/badge/status-early_release-DAA520?style=flat-square)

**[Download for Windows](https://github.com/wellivea1/WinDroidCapture/releases/tag/v0.3.0-dev.4)** · **[All releases](https://github.com/wellivea1/WinDroidCapture/releases)** · **[Get started](docs/QUICKSTART.md)** · [Controls](docs/CONTROLS.md) · [Troubleshooting](docs/TROUBLESHOOTING.md)

</div>

---

> [!IMPORTANT]
> This early release supports **video only**. **Audio** defaults to **Off** while the phone microphone kernel driver remains unsigned and in development. See [current limitations](docs/TROUBLESHOOTING.md).

Point your phone's rear camera at a desk project. Switch to the front camera for a video call. Share your phone screen to walk someone through a mobile app.

**WinDroid Capture** is a native Windows 11 desktop app that turns your Android phone into a standard **Android Webcam Camera (Windows Virtual Camera)** — ready for Discord, OBS Studio, browsers, and conferencing apps with no cloud accounts or external virtual cables.

<p align="center">
  <a href="docs/images/app-capture-dark.png">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="docs/images/app-capture-dark.png">
      <img src="docs/images/app-capture-light.png" alt="WinDroid Capture window showing built-in output preview, live source controls, and Windows camera outputs" width="980">
    </picture>
  </a>
  <br>
  <sub>Native Windows interface in dark and light appearance, with capture stopped. Click to view full size.</sub>
</p>

## How it works

| What you want to share | Source in WinDroid Capture | Select in your Windows app |
|---|---|---|
| A face, a room, or an overhead shot | **Camera** *(rear, front, or direct lens)* | **Android Webcam Camera (Windows Virtual Camera)** |
| What's happening on your phone | **Screen** | **Android Webcam Camera (Windows Virtual Camera)** |

> [!TIP]
> Checking your setup before joining a call? Click **Test input** in the bottom **Outputs** bar to test **WinDroid Camera** locally inside the app without opening another program.

## Connect in seconds

| USB | Wireless |
|---|---|
| Plug in your phone and approve USB debugging. | Keep your phone and PC on the same local network. |
| A single authorized phone is pre-selected automatically. | Nearby phones appear automatically in **Device** and **Devices**. |
| Capture only begins when you click **Start Capture**. | **Connect** in one click, enter a **6-digit code**, or **Pair with QR**. |

**[Follow the setup guide →](docs/QUICKSTART.md)** — download the matching `scrcpy 5.0.1` runtime, click **Install camera** once in **Settings**, pair over USB or QR, and select the camera in Discord or OBS.

## Make the shot yours

Adjust your framing and image quality live without dropping your call:

| Control | What you can do live |
|---|---|
| **Zoom & pan** | Scroll `1.0×`–`8.0×` toward the cursor and drag to reposition; double-click or choose `100%` to reset |
| **Rotate & mirror** | Turn `0°` / `90°` / `180°` / `270°` and flip horizontally |
| **Framing** | Switch between **Fit** and **Crop to fill** |
| **Pacing** | Choose **Smooth** for steady video calls or **Minimum latency** for live screen demos |
| **Hide preview** | Reclaim window space while your virtual camera keeps streaming |
| **Appearance** | Follow your **System** theme or choose **Light** or **Dark** (High Contrast supported) |

<details>
<summary><strong>Live scaling filters</strong></summary>

<br>

Switch between four GPU scaling filters on the fly in **Settings → Video**:

- **EWA Lanczos Sharp** *(default)* — crisp camera feeds and fine detail
- **Lanczos 3** — clean detail under heavier downscaling
- **Bilinear** — smooth, lightweight scaling
- **Nearest — pixel crisp** — razor-sharp pixels for retro games and UI captures

[Explore all controls and profiles →](docs/CONTROLS.md)

</details>

## Stay in control

- **Stop Capture** clears the preview and replaces the Windows camera with a neutral stopped slate immediately.
- **Hide preview** collapses the video canvas so you can keep working while capture continues.
- **Private & local:** No account, telemetry, or automatic recording. Live video stays in memory (never written to disk), wireless pairing codes and QR passwords are never logged or saved, and Diagnostics exports redact identifiers automatically.

> [!IMPORTANT]
> Hiding the preview saves screen space while capture continues. Click **Stop Capture** whenever you finish sharing.

## Guides & help

| I want to… | Read |
|---|---|
| Download, install the Windows camera, and connect over USB or QR | [Setup guide](docs/QUICKSTART.md) |
| Fine-tune zoom, framing, pacing, and scaling filters | [Controls & profiles](docs/CONTROLS.md) |
| Pick direct wide, ultrawide, or telephoto lenses on Pixel 10 Pro XL | [Pixel 10 Pro XL cameras](docs/PIXEL_CAMERAS.md) |
| Fix a missing device, camera issue, or inspect **Diagnostics** | [Troubleshooting](docs/TROUBLESHOOTING.md) |

---

<details>
<summary><strong>For developers: building, architecture &amp; test results</strong></summary>

<br>

WinDroid Capture is written in pure C17/Win32 with Direct3D 11 rendering, D3D11VA hardware decode, and an app-owned Media Foundation Virtual Camera. Technical documentation lives in the guides below:

- [Build from source](docs/BUILDING.md)
- [Architecture and output paths](ARCHITECTURE.md)
- [Windows UI layout template](docs/WINDOWS_UI_TEMPLATE.md)
- [Rendering, scaling and mpv references](docs/RENDERING.md)
- [Measured frame timing and graphs](docs/PERFORMANCE.md)
- [Automated checks, physical results and remaining blockers](TEST_REPORT.md)
- [Public-source review](docs/PUBLISHING.md)
- [Dependency versions and notices](THIRD_PARTY_NOTICES.md)
- [Editable Phone Lens artwork](src/assets/windroid-capture.svg) and [logo concept sheet](docs/design/windroid-capture-logo-concepts-v2.svg)

No project-wide license has been selected. Existing dependency licenses are included in the [notices](THIRD_PARTY_NOTICES.md).

</details>

<p align="center">
  <sub>
    <a href="docs/QUICKSTART.md">Setup guide</a>
    ·
    <a href="docs/CONTROLS.md">Controls</a>
    ·
    <a href="docs/TROUBLESHOOTING.md">Troubleshooting</a>
    ·
    <a href="docs/BUILDING.md">Build from source</a>
    ·
    <a href="THIRD_PARTY_NOTICES.md">Third-party notices</a>
  </sub>
</p>
