<div align="center">

<img src="src/assets/windroid-capture-256.png" alt="WinDroid Capture logo" width="88" height="88">

# WinDroid Capture

**Your Android camera or screen — right in your Windows webcam menu.**

![Windows 11 x64](https://img.shields.io/badge/Windows_11-x64-0078D4?style=flat-square)
![Early release](https://img.shields.io/badge/status-early_release-DAA520?style=flat-square)

**[Download for Windows](https://github.com/wellivea1/WinDroidCapture/releases/tag/v0.3.0-dev.6)** · **[All releases](https://github.com/wellivea1/WinDroidCapture/releases)** · **[Get started](docs/QUICKSTART.md)** · [Controls](docs/CONTROLS.md) · [Troubleshooting](docs/TROUBLESHOOTING.md)

</div>

---

> [!IMPORTANT]
> This release supports **video only**. Leave **Audio** set to **Off** and use your usual microphone in the calling app.

Use your Android phone as a webcam in Discord, OBS Studio, or a video call. Switch to **Screen** to show a mobile app. Both modes use the same Windows camera.

<p align="center">
  <a href="https://raw.githubusercontent.com/wellivea1/WinDroidCapture/v0.3.0-dev.6/docs/images/app-capture-dark.png">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/wellivea1/WinDroidCapture/v0.3.0-dev.6/docs/images/app-capture-dark.png">
      <img src="https://raw.githubusercontent.com/wellivea1/WinDroidCapture/v0.3.0-dev.6/docs/images/app-capture-light.png" alt="WinDroid Capture window showing built-in output preview, live source controls, and Windows camera outputs">
    </picture>
  </a>
  <br>
  <sub>View full size in <a href="https://raw.githubusercontent.com/wellivea1/WinDroidCapture/v0.3.0-dev.6/docs/images/app-capture-dark.png">dark mode</a> or <a href="https://raw.githubusercontent.com/wellivea1/WinDroidCapture/v0.3.0-dev.6/docs/images/app-capture-light.png">light mode</a>.</sub>
</p>

## Get started

1. [Download WinDroid Capture](https://github.com/wellivea1/WinDroidCapture/releases/tag/v0.3.0-dev.6) and [set up the separate scrcpy 5.0.1 runtime](docs/QUICKSTART.md).
2. Open **Settings → Outputs → Install camera**. If you already installed the camera with dev.4 or dev.5, you can skip this step.
3. Connect your phone over USB or Wi-Fi. On **Capture**, choose **Camera** or **Screen**, leave **Profile** on **Auto**, and click **Start Capture**.
4. Select **Android Webcam Camera (Windows Virtual Camera)** in your calling or recording app.

> [!TIP]
> Checking your setup before joining a call? Click **Test input** in the bottom **Outputs** bar to test **WinDroid Camera** locally inside the app without opening another program.

## Connect your phone

| USB | Wireless |
|---|---|
| Enable **USB debugging**. Connect a data cable and approve the prompt on your phone. | Connect both devices to the same network and enable **Wireless debugging**. Open **Devices** to pair by QR or six-digit code. |

## Make the shot yours

| Control | How to use it |
|---|---|
| **Zoom & pan** | Scroll over the preview to zoom up to 8× and drag to reposition. Double-click or choose **100%** to reset. |
| **Rotate & mirror** | Turn `0°` / `90°` / `180°` / `270°` and flip horizontally |
| **Framing** | Choose **Fit** to keep the entire picture or **Fill** to crop the edges |
| **Pacing** | In **Settings → Video**, choose **Smooth** or **Minimum latency**. Click **Save settings** and restart capture. |
| **Appearance** | Follow your **System** theme or choose **Light** or **Dark** (High Contrast supported) |

<details>
<summary><strong>Live scaling filters</strong></summary>

<br>

In **Settings → Video**, adjust **Preview scaler** and **Output scaler** independently while streaming. Choose **Save settings** to keep your changes.

- **EWA Lanczos Sharp** *(default)* — crisp camera feeds and fine detail
- **Lanczos 3** — clean detail under heavier downscaling
- **Bilinear** — smooth, lightweight scaling
- **Nearest — pixel crisp** — razor-sharp pixels for retro games and UI captures

[Explore all controls and profiles →](docs/CONTROLS.md)

</details>

## Stay in control

- **Hide** collapses the preview while sharing continues. **Stop Capture** ends sharing and replaces the picture with a stopped screen.
- **Screen** shares the selected display, including notifications. Turn on Do Not Disturb before presenting.
- WinDroid Capture runs locally without an account or automatic recording. Diagnostics exports omit device identifiers.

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
