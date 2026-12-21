# WinDroid Capture — camera/screen native-output test report

[← README](README.md) · [Setup](docs/QUICKSTART.md) · [Frame-time graphs](docs/PERFORMANCE.md) · [Public evidence boundary](docs/PUBLISHING.md)

## 0.3.0-dev.6 scrollbar verification · December 21, 2026

Four new checks reproduced the duplicate scrollbar painting and unnecessary updates in the previous build. After the fix, the Windows UI suite passed 297 of 297 checks and the screenshot run passed 300 of 300. The tests monitored scrollbar messages during 20 stationary updates per page, wheel scrolling, thumb tracking, caret movement, following new entries and clearing the log.

The first synthetic preview test failed to retain the last frame during simulated contention and recorded no frames in its 60 FPS pass. An isolated rerun on the same binaries passed at 30 and 60 FPS, including both contention checks. The cause of the first failure is unconfirmed. This run did not include a sustained phone capture or Discord session.

The full suite passed on rerun. The synthetic preview submitted 135 of 135 warm frames at 30 FPS and 270 of 270 at 60 FPS. The shared video queue recorded no late or dropped frames at either rate.

## 0.3.0-dev.5 automated verification · December 21, 2026

The Windows x64 build and full `scripts/test.ps1` suite passed. The UI suite passed all 283 checks, including ClearType requests for six text styles and refresh icon availability and fit at 100% and 125% scaling. The separate screenshot run passed all 286 checks. We reviewed the light and dark Capture views and the dark view at 125%.

Core, profile, simulated lifecycle, GPU, preview pacing, shared video queue, COM camera and Python timing tests passed. The camera DLL matches dev.4 byte for byte. This UI update did not include a new physical phone or Discord test.

## 0.3.0-dev.4 automated verification · December 21, 2026

The Windows x64 build and `scripts/test.ps1` passed. The run used simulated phone sessions and synthetic frames. Physical phone pairing, video delivery to Discord and microphone operation were outside this run. Earlier hardware results below apply to their original builds.

| Check | Result |
| --- | --- |
| Core, screen, device profiles and simulated lifecycle | 71, 74, 38 and 191 checks passed respectively |
| Win32 layout and behavior | 266 of 266 checks passed |
| GPU rendering | All four scaling filters, rotation, mirroring, zoom and NV12 conversion passed |
| Synthetic preview | 134 of 134 warm frames submitted at 30 FPS and 270 of 270 at 60 FPS |
| Synthetic shared video queue | 90 frames published at each rate with zero late or dropped frames. Smooth mode added one frame of intentional delay. |
| Camera source | COM activation, synthetic frame transfer, stopped image, shutdown and unload passed |
| Timing plots | All seven Python tests passed |

## Earlier builds

### Read the result by layer

| Layer | Latest retained state | Evidence scope |
| --- | --- | --- |
| Core, profiles and simulated lifecycle | **PASS:** 55 + 72 + 38 + 154 checks | Clearly labeled synthetic/fake inputs; no physical success inferred |
| GPU and COM camera component | **PASS** | Real D3D11 (4 scalers, GPU rotate/mirror, GPU NV12, zoomed exact-size BGRA/NV12) and COM v3 SHM / `MEUpdatedStream` with synthetic/stopped frames |
| Shared publication timing | **PASS (synthetic 30 & 60 FPS)** | 0 drops, 0 late (30 FPS SD 11.410→0.312 ms; 60 FPS SD 5.642→0.238 ms) after fixing O(1) pop, lock split, and bounded clock-drift estimator; historical Oct 13 failure retained below |
| UI layout audit (125% DPI) | **PASS:** 0 clipped, 0 overlaps | Measured live across Capture (normal + Advanced), Devices, Settings, Diagnostics |
| Pixel camera to Windows receiver | **VERIFIED VIDEO** | Direct wide source plus ultrawide/telephoto receiver checks; tested modes only |
| Pixel camera to Discord | **VERIFIED earlier local Test Video** | Visible selected-phone feed; latest direct-member changes not retested in Discord |
| Pixel screen to Windows receiver | **VERIFIED VIDEO** | Static/motion tests; latest screen clock-offset refinement not physically retested |
| Own microphone / full native A/V | **NOT RUN** | Unsigned driver not installed or kernel tested; endpoint absent |
| Final Discord smoothness / full mode matrix | **UNRESOLVED** | Micro-stutters remain; no calibrated quality or optical-latency guarantee |
| Phone Lens icon / Windows build | **PASS** | Actual caption icon, ten embedded resources and 100–400% DPI API loads |

> [!IMPORTANT]
> Build/component checks, simulated integration, physical video delivery and receiving-application observations are separate claims. This report retains failed and not-run cases. Raw development evidence stays local; only summaries and reviewed relative numeric performance data are published.

Updated: 2026-10-13. Development build 0.3.0. Windows 11 Pro x64 10.0.26200, build 26200; RTX 5070 Ti. October 12 runs used an authorized USB Pixel 10 Pro XL, Android 17; the phone then became unavailable. It returned for the October 13 direct-camera investigation documented below. Raw device identifiers and phone media are excluded from the published package. The preserved 0.2.0 report is in docs/history.

**Release state:** app-owned camera registration and real phone camera video in Discord's local Test Video were previously verified. Phone screen capture also delivers through the same Windows camera to the explicit local receiver, including static-screen frame reuse. Shared pacing and GPU-processing changes apply to both source modes, with Smooth priority as the default selectable setting. Real screen traces show reduced arrival variation at the integrated preview, with a measured buffering cost and residual receiver jitter. The October 13 build adds physical-member discovery and direct capture for the Pixel, with real camera-mode checks through the current pipeline. The latest screen clock-offset refinement remains physically untested. The custom microphone driver builds and passes static package checks, but is unsigned and not loaded. The webcam-plus-microphone requirement is therefore incomplete. Discord smoothness remains below the user's expectation. No live call, remote transmission or media recording was performed.

## 0.3.0-dev.2 automated, GPU, COM and UI verification

The 0.3.0-dev.2 update includes performance and automaticity fixes (O(1) pointer-swap video queue with bounded drift estimator, D3D11VA hardware decode with CPU fallback, GPU rotation/mirroring and GPU BGRA→NV12 packing, cross-session SHM camera protocol v3 with v2 fallback and 0-byte stopped replies, fast `<mapping>.Stop` shutdown, adaptive EWA Lanczos downscale fallback, event-driven ADB `host:track-devices-l` tracking, single-pass dual-source probing, structured wireless mDNS picker + chained pair/connect, smart single-device pre-selection without auto-start, live hot-apply transform/zoom/scaling, one-click elevated camera setup, default Audio Off while the microphone driver is unsigned, and interactive hover-scroll/drag zoom & pan with 4 live GPU scaling filters including `Nearest — pixel crisp`).

- **Automated C/Python test suite (`scripts/test.ps1`):** **PASS, 0 failures** across all suites:
  - Core/protocol/settings/ring: `55 checks, 0 failures`
  - Screen/profile/zoom composition/persistence/liveness: `72 checks, 0 failures` (verifies default `audio = false`, zoom/pan math & clamping, `Nearest` scaler persistence)
  - Physical-camera device profiles: `38 checks, 0 failures`
  - Simulated native lifecycle: `154 checks, 0 failures` (verifies single-pass dual-source probe, live transform/zoom/scaler, atomic restart, structured mDNS + pair-connect, USB replug reconnect, required-mic refusal)
  - Actual D3D11 synthetic GPU tests: **PASS** — all 4 selectable filters (1920×1080 → 1280×720 warm means: EWA `1.018 ms`, Lanczos 3 `0.760 ms`, Bilinear `0.705 ms`, Nearest `0.699 ms`), 8 GPU rotate/mirror transforms (0-diff exact), 1080p NV12→BGRA `0.746 ms` mean, 1080p→720p EWA+NV12 `0.855 ms` mean, exact-size zoomed BGRA & NV12 crop+scale, and 6× adaptive EWA downscale
  - Synthetic preview pacing (30/60 FPS): `100.00%` keep, `0` skipped, `0` copy misses
  - Synthetic shared video queue (30/60 FPS): `90/90` published, `0` drops, `0` late (`0.312 ms` / `0.238 ms` SD)
  - Actual COM camera source component: **PASS** — activation, stopped slate, shared re-Start `MEUpdatedStream`, v3 SHM zero-pipe-payload live transfer & 0-byte stopped reply, 30/60 FPS pacer (`0.314` / `0.322 ms` mean wake error), Stop/Shutdown/unload
  - Python timing attribution tests: `7/7 OK`
- **Live 125% DPI (`dpi=120`) UI layout audit:** `clipped=0 overlaps=0` across Capture (normal + Advanced), Devices, Settings, and Diagnostics.
- **Privacy & binary boundary scan:** 0 developer-profile path strings across modified source and all 9 shipped executables/DLLs.
- **Physical phone / Discord / FrameServer runtime delivery:** **NOT RETESTED** for 0.3.0-dev.2; historical physical observations and all remaining blockers below remain explicitly retained.

## October 13 product rename and SVG logo sheet

The controller is now **WinDroid Capture**, built as **WinDroidCapture.exe**. The window title, version-resource ProductName/FileDescription/InternalName/OriginalFilename, manifest, current README, receiver titles, setup text, timing-graph default title, build targets and publish/launch scripts use the new name. Internal AWM protocols, camera CLSID, existing camera/microphone endpoint names and compatibility storage/install directories are retained. No installed source or driver was replaced for this branding change.

The renamed Windows build passed. The microphone INF branding was rebuilt and its validation/catalog generation passed with no reported errors or warnings; it remains unsigned development material. The launched manager reports the new title, Camera Available, and capture stopped. The original encrypted-settings file's SHA256 was unchanged across the rename and relaunch.

The updated generated logo board is docs/design/windroid-capture-logo-concepts-v1.png. The hand-authored vector interpretation is docs/design/windroid-capture-logo-concepts-v1.svg: six concepts, explicit light/dark/monochrome palettes, real 24-pixel samples, editable text, 18 palette-specific vector symbols and 24 valid local references. XML validation passed; there are no embedded raster images, external assets, scripts or CSS custom properties. A browser-rendered preview was inspected for alignment, complete marks and readable labels. The final SVG replaces inherited palette variables with explicit colors and was rendered again using the bundled Sharp image renderer, then visually inspected; that final preview is docs/design/windroid-capture-logo-concepts-v1-svg-render.png. The original concept board is preserved. The generated revision uses the built-in image tool; its exact prompt is saved beside it.

The Phone Lens refinement is saved as windroid-capture-logo-concepts-v2.svg/.png. The SVG and its rendered preview were inspected after reducing the ring and lens together. Geometry validation confirms the entire stroked lens circle is inside the phone screen in the light, dark and monochrome symbols, with equal 5.5-unit horizontal margins in the 200-unit icon viewBox. The other five SVG concepts are unchanged. Earlier revisions are preserved; the revision-2 image-tool prompt is included. At that stage the design refinement did not change capture behavior or select an application icon; the later production-icon integration is documented below.

Automated checks passed for 55 native-core checks, 62 screen/profile/persistence checks, 38 physical-camera profile checks, 138 simulated lifecycle checks, D3D11 synthetic rendering/YUV conversion, synthetic preview pacing at 30/60 FPS, actual COM camera-source activation/stopped-image/cleanup, and seven timing-attribution fixtures. These are not new phone/Discord delivery measurements.

**Remaining timing failure:** the shared-video-queue test failed on its first 30-FPS run with 89 published frames and one drop. An isolated repeat passed 30 FPS with 90 publications/no drops, but failed 60 FPS with 89 publications/one drop. Both failures are retained in evidence/windroid-rename-tests-20261013.log and evidence/windroid-rename-video-queue-retest-20261013.log. The pacing algorithms were unchanged by this rename; a complete passing test-suite run is not claimed. The camera-component and Python tests were then run separately and passed. Physical capture, microphone delivery and Discord retests were **NOT RUN** for this branding/vector-sheet change.

## Automated and component checks retained from October 12

scripts/test.ps1 -SkipBuild, evidence/shared-pacing-complete-final-tests.log (latest complete run after the shared pacing, MMCSS, GPU conversion, frame-identity and clock-offset changes). Final component builds passed in shared-multimedia-final-build.log, pacing-frame-identity-build.log and shared-clock-offset-build.log:

| Category | Result | Scope |
| --- | --- | --- |
| Core/protocol/config/ring checks | PASS, 55 checks, 0 failures | ADB states and transitions, distinct same-model devices/transports, explicit selection, capabilities, command conflicts, headless camera/mic flags, spaces/Unicode, wireless validation, cancellation generations, bounded packet/frame data, stopped hub, missing audio endpoint, DPAPI persistence, both scaler values, rejected malformed settings, v2 migration, simulated microphone-ring underrun/stale/overflow/reset/generation. New ready-event, stable metadata/pixel snapshot, contention and Stop checks preserve frame-hub ABI 3. |
| Screen profiles / persistence / liveness | PASS, 62 checks, 0 failures | Display enumeration, separate SDK/state gates, explicit source-specific command options and conflicts, spaces/Unicode, independent camera/screen profiles, supported migrations through DPAPI v6, backups, theme/pacing persistence, Smooth default for old settings, rejected malformed/future files and invalid pacing value, Fit/Crop composition, synthetic 61-second-old screen content with fresh heartbeat, epoch invalidation and Stop. Synthetic health is not a physical static-screen measurement. |
| Simulated process lifecycle | PASS, 138 checks, 0 failures | Clearly labeled fake ADB/scrcpy/media host in an isolated Unicode path. Start/Stop race, explicit selected phone, process exit, selected transport becoming offline while another phone is authorized, 10 camera/screen switches, unique mappings with retained stopped readers, required-microphone refusal, executable-path validation and owned-process/frame cleanup. Status snapshots report live fake frames, no microphone forwarding in Audio Off, and clear both live flags on Stop/failure/device loss. These are not hardware-delivery evidence. |
| Real D3D11 execution with synthetic images | PASS | All three selectable filters; flat-field preservation and region orientation. Eight YUV layout/range/matrix combinations, padded strides, black/white endpoints, clipping, invalid input refusal and resource resize. Actual GPU, synthetic frames. |
| Event-driven preview pacing / cleanup | PASS | Synthetic moving 1080p source: warm 135/135 updates presented at 30 FPS, 264/270 at 60 FPS. Frame identity defines the denominator, preventing a sampling-window counter race. Healthy image retained under simulated seqlock contention; Stop invalidates preview before potentially slow GPU teardown. These are Present submissions, not displayed frames or phone support. |
| Shared Smooth/Minimum publication queue | PASS | Injected packet jitter at 30/60 FPS; 90 published frames per case, no drops/late publications. Overflow is counted, epoch reconfiguration flushes pending frames, Stop discards pending frames, Minimum publishes immediately, negative PTS rejected. Tests exercise both source-kind tags; phone sensor behavior is not simulated as a hardware success. |
| Timing-data attribution | PASS, 7 labeled fake fixtures | Exact session/frame joins, duplicate redraw distinction, absent/invalid timestamps, warmup, duplicate capture identity refusal, separate receiver cadence and conversion/queue-wait accounting. No invented receiver or phone-to-display latency. |
| Actual COM camera-source component | PASS | Activation/event/sample delivery, release of activation before live source use, RGB full-range metadata, stopped image, Stop/Shutdown and unload. High-resolution timer deadline/cancellation checks at 30/60 FPS. This does not establish Windows registration or phone delivery by itself. |
| Driver build / API / INF / catalog | PASS in the retained driver-build run, package unsigned | C WDM/PortCls/WaveRT .sys built; WDK Universal API check, InfVerif /w, Inf2Cat 10_GE_X64. No INF/catalog errors or warnings. Driver code was unchanged by this pacing work. |
| Unsigned-package installer refusal | PASS | Catalog trust error 0x800B0100, before creating a root device. No security settings changed. Signed update/reuse path has not been exercised. |

Latest synthetic 1920×1080 → 1280×720, 12 warm frames, render plus readback: EWA Lanczos sharp **1.381 ms**, separable Lanczos 3 **1.235 ms**, bilinear **0.909 ms**. Cold GPU initialization plus first EWA render/readback was **202.251 ms**, even with build-time shader bytecode; driver/resource initialization can still cost time. NV12 → BGRA GPU upload/conversion/readback averaged **1.212 ms** for 12 warm 1080p frames. These values exclude capture/transport/decode/receiving presentation/audio. They are not end-to-end latency or a proof of subjective image superiority.

The final shared-queue test reduced injected input-interval standard deviation from **11.413 to 0.249 ms at 30 FPS**, and **5.654 to 0.201 ms at 60 FPS**. Intentional configured delay was 33.333/16.667 ms respectively. The separate camera-pacer timer test measured mean deadline wake errors of **0.913/1.021 ms**. Synthetic timer accuracy did not predict a material improvement in the actual Windows-camera receiver; physical results below remain distinct.

## Physical camera evidence retained from 0.2.0

1. The upstream-based no-window client delivered real phone camera packets and raw microphone PCM to the host. Initial 12-second probe: 340 video frames, 568,320 audio frames, 28.33 average video FPS including startup, peak 0.0431. The own microphone driver flag was 0; this was explicitly a PCM-only test. It did not create a Windows microphone.
2. The installed own camera appeared as **Android Webcam Camera (Windows Virtual Camera)**. Its source DLL's installed hash matched the RGB-range-corrected build at installation.
3. Initial native receiver: 901 frames / 806 changing samples over 30 seconds, 1920×1080, camera HRESULT success. User reported flicker and crushed/distorted colors. That visual result failed.
4. First corrected 180-second run: 5,402 received frames, 5,014 changing samples, 1920×1080, camera HRESULT success. User confirmed flicker was gone; colors remained a bit crushed and the main preview hitched once. This preceded the final RGB metadata/D3D11 changes.
5. Discord listed the own camera, it was explicitly selected, and local Test Video displayed the selected Pixel's real image. The integrated preview and Discord showed the same scene. The user subsequently said “The Discord preview could be smoother.” Final color equivalence was not explicitly confirmed; smoothness is unresolved.
6. Discord video continued while the manager preview was hidden. Stop removed the owned phone client/host and Discord displayed our explicit stopped banner. Existing microphone selection was not changed or tested as if it were phone audio.
7. UI checks exercised both real scaling lists and changed them independently. Both were restored to EWA Lanczos sharp. A stale integrated GPU image on Hide/Stop was found and fixed by recreating only the owned preview child when leaving live rendering; the final Hide check visibly showed the “Preview hidden / Windows output continues independently” placeholder.
8. A second RGB receiver failed with 0xC00D3704 (MF_E_HW_MFT_FAILED_START_STREAMING) while Discord held its local camera test open. Native NV12 also failed during that concurrent use. After explicitly closing Discord's Test Video/settings, the NV12 receiver passed: **446 received frames, 382 changing samples in 15 seconds, 1280×720, camera HRESULT 0**, displayed with D3D11/EWA. The host observed 1920×1080 source frames; the receiver negotiated 1280×720 and resampling was real. This is not labeled native 4K. Evidence: evidence/native-final-nv12-alone.log. The helper still returns a failure exit code because the required own microphone is absent.
9. Live host diagnostics during that camera-only session reported 1280×720 NV12 requests with cumulative processing means decreasing from 2.511 ms (300 requests) to 2.019 ms (2,400 requests); maximum 143.550 ms included first scaler initialization. Build-time HLSL compilation was subsequently implemented and all component/GPU tests passed. This last rendering-binary refinement has not been subjectively approved in Discord; no sustained-smoothness success is inferred from it.

## Physical screen evidence in 0.3.0

1. Display 0 reported 1344×2992. Balanced requested a 1920-pixel long-edge bound and 30 FPS limit; the decoded phone stream was **862×1920**. No lower-size fallback was mislabeled as native resolution or 4K. The 75-second source test logged 2,114 decoded frames (evidence/screen-first-real-source.log). Its explicit 25-second Windows receiver obtained **745 frames, 596 changing samples, 1280×720, camera HRESULT 0** (evidence/screen-first-real-receiver.log). That initial helper still failed its full-test exit requirement because the own microphone was absent; camera and audio results are separate.
2. A 100-second real static-screen session maintained ordered heartbeat health while the source frame count stayed unchanged for a longest logged content age of **46.844 seconds**. It later received new content. The independent 90-second receiver obtained **2,694 frames, 157 changing samples, 1280×720, camera HRESULT 0**; the Android Settings screen was visually present in that receiver. Evidence: screen-static-real-source.log and screen-static-real-receiver.log. This is not a physical continuous-static-60-second success; the synthetic 61-second test is separate.
3. Recent attempts with the phone display OFF timed out with no source frames, kept the UI responsive, and closed the owned capture processes. ADB authorization alone did not imply a usable screen session. The display state was inspected read-only; no phone power or security setting was changed.
4. After the user woke the phone, the final 40-second source check succeeded at **862×1920**, logged a static-content age of **34.203 seconds**, and the explicit video-only receiver succeeded: **739 frames in 25 seconds, 1 changing sample, 1280×720, camera HRESULT 0**. Callback gaps were **p50 31.490 ms, p95 47.428 ms, maximum 305.864 ms**, 738 gaps. These are receiver callback intervals, including startup/processing stalls, not phone latency or a subjective smoothness pass. Microphone was explicitly NOT RUN, with no cable/PC fallback. Evidence: screen-awake-final-source.log and screen-awake-final-receiver.log.
5. The running manager then displayed the real Pixel home screen in its integrated preview. The independent video-only receiver visibly displayed the same phone content and succeeded: **741 frames in 25 seconds, 143 changing samples, 1280×720, camera HRESULT 0**. Callback gaps were **p50 31.431 ms, p95 47.049 ms, maximum 302.008 ms**, 740 gaps (evidence/screen-final-integrated-receiver.log). The output continued while the manager was on Settings; returning to Capture resumed its preview. Hide/Show visibly changed between the explicit hidden placeholder and live phone image. Stop cleared the preview to its stopped placeholder and removed the owned host/client processes. This does not establish microphone delivery, calibrated color equivalence, Discord screen-mode smoothness or the full rotation/profile matrix.

## Physical timing runs and remaining jitter

All measurements below use numeric traces without saving media. Phone PTS is used only for relative source intervals. Anonymous session plus frame identity joins PC packet arrival, decode, conversion, publication and preview submission. A receiver callback has no exposed source identity and is therefore used for cadence only. Full sensor-to-display latency, Discord frame timing and optical latency are not measured. Each motion window is recorded locally in motion-window.json; its first two seconds are excluded. [PERFORMANCE.md](docs/PERFORMANCE.md) explains the plots and repeat procedure.

| Physical screen motion run | Joined frames | Preview interval p95 | Receiver callback interval p95 | PC packet → Present median / p95 |
| --- | ---: | ---: | ---: | ---: |
| Event-driven GPU preview, no smoothing queue | 757 | 48.725 ms | 47.895 ms | 6.975 / 8.132 ms |
| High-resolution camera timer installed, no smoothing queue | 788 | 53.086 ms | 47.261 ms | 11.493 / 13.382 ms |
| Shared Smooth-priority queue and MMCSS, before final clock-offset refinement | 759 | 41.556 ms | 47.525 ms | 44.100 / 49.686 ms |

These are separate observational runs under desktop load, not a controlled phone-latency benchmark. The manager was maximized during the intermediate run, increasing preview rendering work. The high-resolution timer alone did not materially reduce actual receiver callback jitter. It was installed under existing user authorization after the user handled UAC, then the own camera was registered successfully; installed/tested DLL hashes matched at that installation. Later host/GUI queue changes did not modify the source DLL behavior or require another installer run.

The Smooth-priority test used the Pixel's Settings page, display 0, Balanced/30 FPS requested, observed **862×1920**, and 22 alternating targeted swipes. The independent **1280×720/30** video-only receiver succeeded over 40 seconds: **1,197 frames, 1,192 previewed samples, 809 changing samples, HRESULT 0, exit 0**. The whole-run callback maximum was **115.657 ms**; the selected motion-window maximum was **51.520 ms**. No maximum or static tail is silently discarded from the full trace. Zero invalid frame joins were found; one preview frame absent from the selected capture window was excluded rather than guessed.

Within that motion window, phone PTS interval p95 was **41.496 ms**, complete packet-arrival interval p95 **54.667 ms**, preview interval p95 **41.556 ms**, with **82.298 ms** maximum preview gap. Mean GPU conversion cost was **1.179 ms**, queue wait **34.881 ms**, and publication-to-preview submission **0.893 ms**. The queue's drop counter stayed unchanged during the selected motion window; five cumulative drops predated it. No late publications were reported. The preview followed source timing more closely than packet-arrival timing but retained source gaps. Micro-stutters and independent camera-callback variation remain. The user has not approved final smoothness in Discord.

Real baseline logs measured about **7.8 ms** CPU conversion/publication at 862×1920; the revised GPU conversion/publication was about **1.5 ms** before smoothing was introduced. Frame-ready wakeups, DXGI maximum latency 1, discard uploads, shared buffering and per-thread MMCSS requests all apply to camera and screen where the stages are shared. EWA Lanczos is retained. Software decode and readback remain; this is not a direct GPU-surface transport implementation.

Evidence: evidence/pixel-motion-traces-20261012, evidence/pixel-motion-traces-after-pacing-20261012 and evidence/pixel-smooth-screen-20261012. Anonymized plots and derived data are included in docs/performance/20261012. The latest gentle minimum-arrival clock-offset correction (at most 0.25 ms per frame) passed synthetic tests. Its subsequent screen attempt had no frames because the Pixel was unavailable and is **NOT RUN physically**. The October 12 camera-mode retest was also **NOT RUN** at that time. The October 13 section records the subsequent real camera-mode runs; earlier Discord and screen measurements remain historical evidence.

## October 13: Pixel physical-camera discovery and direct capture

The selected phone was an authorized USB Pixel 10 Pro XL on Android 17. Local upstream scrcpy was 5.0.1; the latest official release was rechecked and also resolved to 5.0.1. Selected ADB was 37.0.1-15733141, protocol 1.0.41. Stock discovery reported only public rear logical ID 0 and front logical ID 1. The app's original parser had not lost extra public IDs. Camera2 physical enumeration through the separate upstream-based server extension reported ten entries: two public groups, six rear members and two front members.

The Pixel profile labels the three rear focal families and their smaller-sensor crop members from characteristics. It does not map fixed camera IDs. Direct identities bind an encoder surface through OutputConfiguration.setPhysicalCameraId, opening its logical parent. The scrcpy wire protocol, settings v6 and frame-hub ABI 3 remain unchanged. The modified server is a separate asset; originals are preserved. Each managed session uses its own phone-side JAR path and the selected ADB. No camera DLL installation, ADB-server restart, OBS change or microphone routing was performed.

### Automated checks

The complete October 13 run in evidence/physical-camera-complete-tests-20261013.log passed: **55 core + 62 screen/profile + 38 new device-profile + 138 simulated lifecycle checks = 293 checks**, plus actual COM/GPU components and seven Python timing-analysis fixtures. The new 38 checks cover Pixel model matching, logical/physical identity validation, metadata-derived lens/crop labels with deliberately different IDs, distinct parents, refused incompatible zoom/server selections, argument quoting, spaces/Unicode and child-only owned-server environment selection with the chosen ADB. These are labeled synthetic/fake checks, not hardware evidence.

All three GPU scaling filters and eight YUV layout/range/matrix cases passed. Warm 1080p-to-720p render/readback means were EWA **1.483 ms**, Lanczos 3 **1.144 ms** and bilinear **1.016 ms**; GPU YUV conversion/readback **0.851 ms**. Cold EWA initialization plus first frame took **249.059 ms**. Synthetic preview submissions were 135/135 at 30 FPS and 271/271 at 60 FPS. Injected queue jitter fell from 17.361 to 1.213 ms SD at 30 FPS and 12.616 to 3.626 ms at 60 FPS; the 60 FPS case had one late publication and no drops. Camera timer mean wake errors were **10.042 / 10.181 ms**, demonstrating desktop-load variation rather than a new timing guarantee. These values do not measure phone-to-display latency or Discord smoothness.

The later session-specific phone-JAR path change passed the targeted 38 checks in physical-camera-owned-server-tests-20261013.log. The final diagnostics-label correction compiled successfully and the 38 checks passed again in pixel-camera-final-profile-tests-20261013.log. Physical probes below exercised that managed client and its final server asset. The diagnostics row order was visually rechecked after the correction.

### Real phone checks

Requests used **1920×1080, camera FPS 30, H.264, 16 Mbps, fixed zoom 1, Audio Off**. No media files were saved. Probe counts are actual published source frames; run averages include startup. Six-second standalone probes use Minimum latency; the manager/receiver runs used persisted Smooth priority. They are different tests.

| Camera2 binding on this firmware | Real capture evidence | Scope |
| --- | --- | --- |
| Rear wide, logical 0 / physical 2 | Manager observed 1920×1080; 151 frames at five seconds and 298 at ten seconds in a 12-second run. Final standalone probe: 173 frames / 6.032 seconds; physical result ID 2, focal 6.9 mm. | Real C manager, Smooth priority; final standalone startup/delivery. |
| Rear ultrawide, 0 / 3 | 230 frames / 8.016 seconds; physical result ID 3, focal 2.02 mm | Real standalone startup/delivery. |
| Rear telephoto, 0 / 4 | 229 frames / 8.000 seconds; physical result ID 4, focal 17.906 mm | Real standalone startup/delivery. |
| Rear wide crop, 0 / 5 | 170 frames / 6.031 seconds; physical result ID 5, focal 6.9 mm | Real standalone startup/delivery. |
| Rear telephoto crop, 0 / 6 | 165 frames / 6.031 seconds; physical result ID 6, focal 17.906 mm | Real standalone startup/delivery. |
| Rear ultrawide crop, 0 / 9 | 163 frames / 6.000 seconds; physical result ID 9, focal 2.02 mm | Real standalone startup/delivery. |
| Front member, 1 / 7 | 173 frames / 6.000 seconds; physical result ID 7, focal 2.713 mm | Real standalone startup/delivery; no extra front-lens claim. |
| Front member, 1 / 8 | 169 frames / 6.031 seconds; physical result ID 8, focal 2.713 mm | Real standalone startup/delivery; no extra front-lens claim. |

The phone reconnected during testing, changing its ADB transport from 13 to 14. The first manager wide test could not find the explicitly selected old transport and failed discovery; it is retained as a failure in pixel-direct-wide-manager-20261013.log. The new authorized transport was selected explicitly and the second run passed. Early stock direct-probe attempts also had an invalid no-output recipe ("nothing to do"); these are not treated as evidence of a hardware denial. Timed standalone probes may print recorder-close/server-termination messages when their export host exits; positive source counts and selected-member result metadata are the capture evidence, and cleanup applies only to their own process.

The running Camera list visibly exposed all ten entries at 125% DPI, including the distinct rear/crop names. The saved physical identity and Audio Off setting were restored after restarting the manager; capture stayed stopped on launch. Direct ultrawide displayed a lit object in the integrated preview. Diagnostics observed **1920×1080** source frames. An independent receiver explicitly selected **Android Webcam Camera (Windows Virtual Camera)**, with no physical-camera fallback:

| Direct source | Local Windows receiver result | Callback timing |
| --- | --- | --- |
| Ultrawide 0 / 3, 20 seconds | HRESULT 0; 594 received / 580 presented / 530 changing samples; negotiated 1280×720; exit 0 | p50 31.674 ms, p95 54.737 ms, maximum 154.586 ms. |
| Telephoto 0 / 4, 45 seconds | HRESULT 0; 1,345 received / 1,336 presented / 1,185 changing samples; negotiated 1280×720; exit 0 | p50 31.367 ms, p95 49.254 ms, maximum 176.468 ms. |
| Telephoto 0 / 4, 40-second lit-object repeat | HRESULT 0; 1,192 received / 1,185 presented / 1,038 changing samples; negotiated 1280×720; exit 0. Same lit object visibly present in both previews. | p50 31.516 ms, p95 48.288 ms, maximum 207.184 ms. |

These callback gaps include receiver scheduling and startup; they are not optical latency. The initial telephoto preview/receiver were dark. After the user aimed the phone at a lit object, a second short run visibly showed the same object in the integrated preview and the independent receiver. The close subject appeared out of focus, so no optical-quality approval is inferred. Calibrated color equivalence and lens-occlusion confirmation remain unverified. A selected physical result plus received frames establishes the requested binding/delivery, not a claim that every advertised mode is usable or looks better. Source counts and receiver counts are distinct, and 720p receiver output is not labeled native 1080p/4K.

Evidence: direct-physical-ultrawide-first-20261013.log, direct-physical-telephoto-first-20261013.log, pixel-direct-wide-manager-transport14-20261013.log, pixel-direct-awm-physical-*-20261013.log and pixel-direct-*-windows-receiver-20261013.log under local evidence. The raw read-only camera-service dump contains unrelated application history and remains local; it is excluded from published diagnostics/packages. No current Discord subjective retest, 4K/60 member matrix, optical quality comparison, microphone or A/V sync pass is inferred.

## UI verification

The four pages, both appearance palettes, Advanced expansion, native dropdowns and source scrolling were exercised in the running application at **125% DPI (120)**. Geometry-only layout audits reported zero clipped ordinary controls and zero sibling overlaps. Read-only output names remain copyable.

The user confirmed the first flicker reduction, then reported a renewed shifted copy while scrolling. The final correction keeps source fields at fixed coordinates in a single clipped content window; old-client-pixel copying is disabled. Runtime scroll trace confirmed content movement and a constant field-relative position. The user confirmed: **“Moves normally; shifted flash is gone.”** The original gray checker focus blink and complete chevrons remain. Wheel handling was subsequently limited to scrolling the source panel when a source dropdown is closed, rather than changing that dropdown's selection.

The hovered, focused scrollbar now alternates between that original gray checker pattern and blue at the existing blink cadence. The pattern is applied to the gray base rather than inverting blue into a red/orange color. Both phases were visually inspected in the running build at 125% scaling; no capture was started for this UI check.

The subsequent status/focus build removes only the dotted outline around the whole source scrollbar. Focused click, dragging to the bottom and wheel scrolling back to the top were exercised at 125% scaling; the gray checker and blue thumb phases remained visible without the outer rectangle. The new top-right status strip was visually checked in Dark and Light, then restored to Dark. The stopped/unselected state was gray, the enumerated camera Available state green, and the unavailable own microphone red. Full state text was also present in the native accessibility tree. These checks did not start phone capture or repeat Discord delivery tests; automated fake lifecycle checks cover live-state publication and cleanup separately.

Capture explanations were removed from the capture workspace, Hide preview moved into its header, Windows inputs moved under the larger preview, and Source settings extended down the full right column. Status/operation messages moved to the top right. Normal, maximized and restored windows were visually inspected after resize-background invalidation; obsolete footer divider lines were absent. The main tabs share the top bar's baseline; both main and Settings tab strips draw their outer left edge at the control boundary. Setup buttons are now inside labeled Windows-input, session-behavior and microphone-driver panels. Geometry audits remained at zero clipped ordinary controls and zero sibling overlaps. No UI mockup is used as hardware evidence.

A physical screen test exposed a retained flip-model D3D surface after Stop. The corrected UI hides the canvas whenever its placeholder owns the preview rectangle and requests one fresh renderer update when the canvas is shown again. Live return, Hide/Show and Stop were then visually checked with real phone content. This is independent of camera-output delivery.

Technical logs remain local under evidence. The package includes source, notices and this report, not captured phone pictures/audio, credentials or raw device logs. Historical OBS/VB-CABLE results do not validate these native outputs.

The new Settings → Output presentation-pacing selector was exercised in the running dark UI at 125% DPI. Selecting Minimum latency reported settings saved; Smooth priority was then selected and saved again. The five left-column settings fit their panel with complete controls. Capture was stopped throughout this check. DPAPI v6 automated persistence/migration tests separately cover saving both choices.

## October 13: Output-settings dropdown regression

The reported hover flash came from the 100 ms snapshot refresh calling CB_SETCURSEL while a native dropdown was open. Native list hover changes its provisional selection, so the old helper repeatedly restored the saved index. The shared selection helper now defers those writes while CB_GETDROPPEDSTATE is true. All five Output menus were exercised: preferred output, preview scaling, pipeline scaling, presentation pacing and appearance. Hover highlights remained on the pointed option; the preview-scaling highlight was explicitly held for 1.6 seconds across repeated timer refreshes.

Output settings now accept CBN_SELENDOK, plus CBN_SELCHANGE for closed-list keyboard selection. Duplicate notifications are coalesced. A keyboard/Escape test of the first correction exposed a second problem: the Appearance polling fallback interpreted the canceled native index as acceptance. That fallback was removed. In the final build, open-list keyboard navigation to Light followed by Escape returned to Dark after refresh and left the encrypted settings file byte-for-byte unchanged. Explicit Light selection then applied the Light palette and saved; a closed-list keyboard change restored Dark.

Mouse acceptance, Enter acceptance, closed-list keyboard changes and hover/Escape cancellation were checked in the running application. The app was restarted between corrections, confirming the original persisted preferences: 1920×1080 / 30, EWA for both scaling lists, Smooth priority and Dark. These preferences were restored after the checks. The targeted screen/profile/theme/persistence suite passed **62 checks with zero failures**; it is synthetic and does not establish hardware delivery. Both incremental application builds passed. Final 125% DPI layout audits reported zero clipped controls and zero overlaps. No capture, driver installation or receiving-application test was performed for this UI-only correction.

Local evidence: output-dropdown-build-20261013.log, output-dropdown-cancel-build-20261013.log, output-dropdown-persistence-tests-20261013.log, output-dropdown-cancel-persistence-20261013.log, output-dropdown-final-layout-20261013.log and output-dropdown-ui-observations-20261013.json. The observation file retains the intermediate cancellation failure as well as the final pass. Native notification behavior was checked against Microsoft's [selection acceptance](https://learn.microsoft.com/en-us/windows/win32/controls/cbn-selendok) and [selection change](https://learn.microsoft.com/en-us/windows/win32/controls/cbn-selchange) documentation.

## October 13: Phone Lens application-icon integration

The selected Phone Lens mark from revision 2 of the editable logo sheet is now the production icon in `src/assets/windroid-capture.svg`. Its lens ring remains completely inside the phone opening. The Windows variant uses the existing white/blue artwork on a charcoal tile with transparent outer corners. The SVG generates ten 32-bit PNG/ICO sizes: 16, 20, 24, 32, 40, 48, 64, 96, 128 and 256 pixels. Each size is independently rendered from the vector at 4× resolution, then downsampled once with Lanczos 3; the optional artwork script is not required to build or run the C application.

The native and archived legacy controller resource builds now embed icon group 101. The native window sets independently owned large/small icons at creation and on DPI changes, releasing replaced handles and final handles at shutdown. These loads are outside the status/preview refresh path. This avoids the size-insensitive shared-resource cache described in Microsoft's [LoadImageW documentation](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-loadimagew). CMake/Ninja records the ICO as a resource dependency so artwork changes trigger recompilation.

| Check | Result and scope |
| --- | --- |
| Native C application build | **PASS:** final owned-icon-handle build compiled and linked `WinDroidCapture.exe`. The initial compile exposed the Windows SDK `small` macro colliding with a local variable name; the final code uses distinct names. |
| Standalone SVG/PNG/ICO validation | **PASS:** ten images decode at the declared sizes, with transparent outer corners and opaque interiors. Master artwork and the size montage were visually inspected. |
| Final executable resources | **PASS:** all ten embedded icon payloads exactly match the generated PNG exports. Windows `LoadImageW`/`GetIconInfo` decoded every entry as a 32-bit icon at its requested dimensions. |
| DPI-specific icon loading | **PASS:** independently owned large/small pairs loaded at 96, 120, 144, 168, 192, 240, 288 and 384 DPI (100–400%), including Windows-selected intermediate sizes. This exercises actual resource APIs without creating or manipulating a window; physical multi-monitor DPI transitions were not run. |
| Running app | **PASS:** after activation, the real application title bar visibly showed the Phone Lens mark. Capture remained stopped, with no selected device. The encrypted preferences file remained byte-for-byte unchanged. Initial screenshot-helper snapshots showed a different foreground surface and were not used as application evidence; activation corrected the target snapshot. |
| Capture, virtual inputs, Discord and performance | **NOT RUN for this branding change:** icon integration does not alter or validate phone capture, output drivers, receiver delivery or pacing. Earlier results and remaining blockers below still apply. |

Local evidence: `phone-lens-icon-generation-20261013.log`, `phone-lens-icon-format-validation-20261013.log`, `phone-lens-icon-sizes-20261013.png`, `phone-lens-icon-owned-handles-build-20261013.log`, `phone-lens-icon-resource-validation-final-20261013.log` and `phone-lens-icon-ui-observations-20261013.json`. The resource harness reads the executable as data and uses owned icon handles; it does not automate Windows input or start capture.

## October 13: Public-source preparation

The GitHub publication review checks the actual tracked source and reviewed images, excludes entire local tools/build/evidence/dist directories, checks public document links and preserves raw diagnostics/credentials/settings locally. Results and exact scope are in [PUBLISHING.md](docs/PUBLISHING.md). The Windows package now copies tracked source rather than development directory contents, includes documentation with valid source-relative links, and omits generated Python bytecode and unsigned kernel binaries.

The managed scrcpy client was rebuilt with source-prefix mappings after 31 absolute developer paths were found in its log macros. The rebuilt client contains zero developer-profile path matches and its version/help smoke checks pass. It still reports upstream 5.0.1, export protocol 3 and AWM camera API 1. A deliberately unsupported query was refused by the owned-export guard without starting capture. This is build/publication validation, not a new physical camera, screen, microphone or Discord test. The existing pacing failure and all earlier not-run cases remain.

## Not run and remaining blockers

| Check | State and exact reason |
| --- | --- |
| Own Windows microphone delivery / Discord Input Device / phone-specific speak/tap | **NOT RUN:** kernel package is unsigned; own endpoint is absent. No PC/cable/default microphone substitution. |
| Full native A/V clap sync and sustained drift | **NOT RUN:** no loaded own microphone driver. Source timestamps and independent Windows clocks still require validation and correction where needed. |
| Kernel functional safety / Verifier / PnP/power / HVCI / multiple-client timing / malformed IOCTL / HLK | **NOT RUN:** driver has never been loaded in an isolated driver development environment. Static compile/package checks cannot prove kernel behavior. |
| Microsoft signing and production installation | **BLOCKED externally:** requires the publisher's Hardware Developer account/signing submission, certificate and applicable validation. No local fake signature or weakened signature enforcement was used. |
| Final explicit color-equivalence and subjective smoothness approval | **NOT PASSED:** user asked for smoother Discord video; no final calibrated comparison or frame-time measurement of Discord has established smooth output. |
| Receiving app negotiated FPS/dimensions | **NOT MEASURED in Discord:** camera presence and visible feed were checked. A nominal camera media type or manager observed source size is not Discord's negotiated output. |
| Native 4K / 60 FPS, output rotation/mirroring with real receiver | **NOT RUN for final native chain:** only Standard was physically exercised. Command construction and synthetic orientation checks pass. Historical scrcpy/OBS mode checks are not native-output validation. |
| Screen Native/Motion, Follow/Lock through controlled phone rotation, real Crop/Mirror | **NOT RUN physically:** Balanced/static screen was exercised; UI debugging interrupted the planned controlled rotation/profile matrix. The options and synthetic composition checks pass, without a physical support claim. |
| Continuous unchanged physical screen for 60+ seconds | **NOT PASSED:** longest logged real unchanged-content age was 46.844 seconds; a separate synthetic 61-second case passed. |
| Controlled screen-motion comparison in Discord | **NOT RUN:** final integrated preview and independent camera receiver visibly displayed matching phone content; no controlled Discord screen-mode motion/quality comparison was performed. |
| Latest clock-offset refinement with real screen input / updated camera-mode pacing | **Screen refinement NOT RUN physically:** October 12 phone unavailability interrupted that retest. **Camera delivery retested October 13** with direct members and Smooth priority through the native receiver; callback jitter remains. The controlled mode/quality/Discord smoothness matrix is still unverified. |
| Optical sensor/phone-to-receiver displayed latency | **NOT RUN:** no sufficiently fast external camera measurement or explicitly authorized recording was available. Numeric PC traces omit phone capture/encoding and display scanout. |
| DPI beyond 125%, high contrast and multi-monitor DPI transitions | **NOT RUN physically:** current desktop UI checks used 120 DPI. Documented DPI/high-contrast paths exist, but no broader visual support claim is made. |
| Controlled unplug/replug and wireless pairing/loss | **NOT RUN physically:** an uncontrolled USB disappearance was observed with failed capture/disconnected status and cleared preview; no controlled reconnect-delivery sequence was completed. Fake selected-device-loss cleanup passed. Wireless UI and argument validation implemented, not a wireless hardware test. |
| Long thermal/latency/quality measurements | **NOT RUN:** no objective camera comparison, synchronized clocks or long thermal run. |
| Signed microphone repeated install/update and uninstall | **NOT RUN:** unsigned installer refusal verified; trusted-package path cannot be exercised without an accepted signed package. |
| Browser / Zoom / other receiving applications | **NOT RUN:** native receiver and Discord local Test Video only. No call or transmission authorized. |
| Concurrent receiving applications | **FAILED on this configuration:** a standalone receiver could not start while Discord held Test Video open, for RGB and native NV12 (0xC00D3704). It passed once Discord's camera test was closed. Close other camera consumers before using Test inputs until sharing/negotiation is corrected. |

Normal capture runs without elevation. Only output installation requires elevation. OBS, VB-CABLE and the shared ADB server were not terminated or repurposed by the refactor.

Remaining implementation limits: CPU decoding, GPU readback for decoded BGRA/shared transport and resized camera frames, CPU BGRA → NV12 camera packing, SDR/8-bit formats, bounded scaling footprints, unverified receiver negotiation beyond tested modes, residual source/receiver cadence variation, incomplete shared A/V clock work, and kernel release validation/signing. A selected quality filter does not establish genuine 4K or better sensor image quality.
