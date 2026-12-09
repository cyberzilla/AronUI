# AronUI — Modern C11 Desktop UI Framework Design Spec

**Date:** 2026-12-09  
**Location:** `c:\Users\Cyberzilla\Documents\GitProject\peripheral\AronUI`  
**Status:** Ready for User Approval

---

## 1. Intent & Why

Modern C desktop applications on Windows typically face an unpleasant trade-off:
1. **Classic Win32 / Nuklear-style immediate-mode GUIs** produce small standalone `.exe` binaries, but look dated ("norak"), lack smooth animations and typography hierarchy, and require heavy manual painting to feel modern.
2. **WinUI 3 / WebView2 / Electron** produce modern Fluent visuals, but pull in C++/C# or JS runtimes, multi-megabyte bundles (100 MB+ for self-contained WinUI 3 single-file extraction), or runtime dependencies.

**AronUI** bridges this gap by porting the architectural concepts of `justrach/nanoui` (ergonomic immediate-mode declaration, flexbox layout, design-token theming, smooth spring/ease animations, zero-polling idle loop, and headless PNG snapshot testing) into a clean, **easy-to-use, low-boilerplate ("no ribet") C11 framework**. Version 1 targets **Windows** with **WinUI 3-caliber visuals** (sharp typography, rounded elevation cards, smooth transitions, custom Windows 11 title bar, optional Mica/Acrylic backdrop) while remaining **lightweight** and compiling to a **single static standalone `.exe`** (`/MT`, zero non-OS DLLs), and keeping a strict **Core vs Platform vs Backend** separation so Linux/macOS or pure GPU shader backends can be added cleanly in v2+.

---

## 2. Goals, Non-Goals, and Anti-Goals

### Goals
- **"No Ribet" C11 Ergonomics (`include/aronui/aronui.h`):** Launching a modern Windows 11 app takes a single `aron_run(&cfg)` call. Interactive widgets use immediate-mode return values (`if (aron_button(ui, "Save")) { ... }`, `aron_textbox(ui, "Key", buf, sizeof(buf))`) backed by Core-retained state (animations, focus, text caret/selection, scroll, open popups) so callers manage zero widget allocations or callback boilerplate.
- **Combined Portable + Windows-Sharp Architecture:**
  - **Portable C11 Core** (`aron_core`): Flexbox layout, backend-neutral `AronCmdList`, design tokens/theme engine, animation engine, input/focus router, and mainstream widget library — zero Windows/DirectX headers.
  - **Pluggable Backend & Platform Layer** (`aron_platform`, `aron_backend`): v1 implements **Win32 + DWM + DirectComposition** windowing and **DXGI/D3D11 + Direct2D 1.1 + DirectWrite** rendering (plus WARP offscreen rendering for headless PNG tests).
- **Mainstream v1 Component Suite:** Custom Title Bar (with Windows 11 Snap Layout support), Containers/Cards, Navigation Sidebar, Tabs / SegmentedControl, Typography/Badges/Status Banners, Buttons (Primary, Secondary, Subtle/Ghost, Danger), TextBox (single & multi-line with selection, clipboard, IME), CheckBox, ToggleSwitch, RadioGroup, ComboBox/Dropdown, Slider, NumberSpin, ProgressBar, ScrollView, VirtualList, Modal/Dialog, Toast, and Tooltip.
- **WinUI 3 Visual & DPI Quality:** Light/Dark themes with smooth color/motion transitions, `PerMonitorV2` DPI scaling, sharp DirectWrite typography, and Windows 11 DWM rounded corners + optional Mica/Acrylic backdrop (with clean Windows 10 fallback).
- **Zero-Polling & Standalone Single `.exe`:** Idle windows consume ~0% CPU (`WaitMessage` until input/animation/timer); compiles via CMake + MSVC `/MT` into a static library (`aronui.lib`) producing standalone executables (target `< 1 MB` for the gallery demo) using only Windows inbox system DLLs.
- **Headless Testability (`aron_tester`):** Drive layout, simulated clicks/typing/DPI changes, and offscreen PNG snapshot rendering via WARP D3D11 without opening a visible desktop window.

### Non-Goals
- Embedding a web browser engine (WebView2 / HTML / CSS / JS bridge) in v1.
- Implementing Linux (X11/Wayland), macOS (Cocoa/Metal), or Android/iOS platform backends in v1 (only the portable C11 boundary and backend/platform vtables are established in v1).
- Multi-window per-process management, multi-window IDE docking/tearing, 3D scene graphs, or rich-text/RTF word-processor editing in v1 (modals, dialogs, and popups live cleanly inside the primary `AronWindow`; multi-window support is deferred to v2 via `AronApp` -> `AronWindow` structure).
- Live client-area Gaussian blur (`BLUR_REGION`) and user-supplied D3D11 shader callbacks (`CUSTOM_PASS`) in v1 (`AronCmd` reserves clean extension points for v2, while v1 achieves glass/depth via DWM Mica/Acrylic + smooth translucent scrims + cached card shadows).
- Full Microsoft UI Automation (UIA) COM tree provider implementation in v1 (keyboard Tab/arrow traversal and high-contrast focus rings are in v1; full UIA provider is deferred to v2).

### Anti-Goals
- **No "Nuklear-look":** No unpadded sharp boxes, blurry bitmap fonts, or jarring zero-transition state snaps.
- **No DirectX/Win32 leakage into public API or Core:** Application code and `src/core/*` must never include `<windows.h>`, `<d3d11.h>`, `<d2d1.h>`, or `<dcomp.h>`.
- **No hidden DLL or runtime extraction requirements:** Consumer `.exe` must run standalone on clean Windows 10 (1809+) and Windows 11 without redistributables or temp-folder DLL unpacking.

---

## 3. Approaches Considered & Chosen Architecture

Three viable architectures were evaluated for `AronUI`:

1. **Approach 1 — Pure D3D11 Instanced HLSL Shader + Custom Glyph Atlas (`100% .c`):**
   - *Pros:* Closest mirror to `nanoui`/GPUI, pure `.c` files only, ideal for custom pixel shaders and rapid port to Vulkan/OpenGL/Metal.
   - *Cons:* Requires building a custom font parser/rasterizer, glyph atlas packer, text shaper, and per-character hit-tester from scratch — slowing delivery of mainstream form controls (`TextBox`, `ComboBox`) and risking Windows DPI/text-rendering edge cases.
2. **Approach 2 — Hybrid DXGI/D3D11 + Direct2D 1.1 + DirectWrite (`C11` Core + Thin Internal Text Bridge):**
   - *Pros:* Reuses Windows' native WinUI 3-grade text engine (DirectWrite ClearType, wrapping, caret/selection hit-testing) and Direct2D GPU primitives, reaching mainstream widget maturity rapidly while keeping binary size `< 1 MB`.
   - *Cons:* More coupled to Windows if not isolated behind an abstract draw command list, and Windows SDK `dwrite.h` uses C++ COM interface syntax (requiring one small internal `.cpp` bridge file exposing `extern "C"` functions).
3. **Approach 3 — Minimal `ID2D1HwndRenderTarget` Direct2D:**
   - *Pros:* Simplest Win32/D2D setup.
   - *Cons:* Lacks DXGI composition swap-chain control needed for Windows 11 Mica/Acrylic backdrops and future D3D11 extensibility.

### Chosen Combined Architecture
We combine **Approach 2's Windows rendering precision** with **Approach 1's portable GPU/layout separation**:
- **Core (`src/core/`):** 100% OS-agnostic C11 generating a backend-neutral `AronCmdList` (rounded rects, gradients, borders, soft shadows, clipped regions, text runs, images) from a flexbox layout pass.
- **Platform (`src/platform/`):** Abstracted behind `AronPlatformOps`. v1 ships `src/platform/win32/` (Win32 windowing, custom title bar, DPI, DWM/DirectComposition, clipboard, file dialogs, `WaitMessage` zero-polling loop).
- **Backend (`src/backend/`):** Defined by a C vtable (`AronBackendOps`). v1 ships **`aron_backend_d3d11_d2d`** (DXGI flip-model swap chain + D3D11 device + DirectComposition when translucent backdrop is enabled + Direct2D 1.1 device context + `aron_dwrite_bridge.cpp` internal `extern "C"` wrapper for DirectWrite). Future v2 backends (`d3d11_sdf`, `vulkan`, `metal`, `gl`) implement the exact same `AronBackendOps` + `AronCmdList` contract.

---

## 4. Constraints & Environment Decisions

- **Language & Build:** Public API and Core/Platform/Widget/D3D11/D2D/DComp code strictly **C11** (`/W4 /utf-8`, `/MT` static runtime). One internal adapter file (`src/backend/win32/aron_dwrite_bridge.cpp`) uses **C++17** internally (because Windows SDK `10.0.26100.0` `dwrite.h` does not ship `CINTERFACE` macros) and exports only `extern "C"` functions for `AronUI` internal use. Downstream C projects only compile C11 and link `aronui.lib`.
- **Target OS:** Windows 10 (1809 / Build 17763+) and Windows 11 (`10.0.26100.0` SDK). Windows 11-only DWM APIs (`DWMWA_WINDOW_CORNER_PREFERENCE`, `DWMWA_SYSTEMBACKDROP_TYPE`, `HTMAXBUTTON` Snap Layout) are probed/applied safely at runtime with graceful fallback on Windows 10.
- **Strings & Encoding:** All `AronUI` public APIs accept and mutate **UTF-8** (`const char *`). Conversion to/from UTF-16 happens solely at Win32/DirectWrite boundaries.
- **System Dependencies Only:** Only inbox Windows libraries: `user32`, `gdi32`, `d3d11`, `dxgi`, `d2d1`, `dwrite`, `dwmapi`, `dcomp`, `uxtheme`, `windowscodecs`, `ole32`, `shlwapi`. (Zero external runtime DLLs.)
- **Repository Layout (`peripheral/AronUI/`):**
  - `include/aronui/` — Public C11 headers (`aronui.h`, `aron_layout.h`, `aron_theme.h`, `aron_widgets.h`, `aron_test.h`).
  - `src/core/` — Arena, hash/ID, layout engine, theme tokens, animations, draw command buffer, retained state store, input/focus router.
  - `src/widgets/` — Mainstream widget implementations built strictly atop Core + Backend interfaces.
  - `src/platform/win32/` — Win32 windowing, custom title bar (`WM_NCCALCSIZE`, `WM_NCHITTEST`), DWM chrome/backdrop, DPI handling, clipboard, file dialogs, event loop.
  - `src/backend/win32/` — DXGI/D3D11 + DirectComposition + Direct2D 1.1 renderer, WIC image/PNG export, WARP offscreen target, and `aron_dwrite_bridge.cpp`.
  - `examples/` — `gallery.c` showcasing every mainstream widget, custom title bar, responsive layout, light/dark/Mica switching.
  - `tests/` — CTest unit test runner (layout, arena, animations, state retention, text edit ops) + headless PNG snapshot & pixel-sampling verification.
  - `docs/` — Design specs and implementation plans.

---

## 5. Architecture & Module Design

### 5.1 Frame Lifecycle & Zero-Polling Event Loop (`nanoui`-inspired)
1. **Event-Driven Rendering:** An `AronWindow` tracks dirty state (`needs_layout`, `needs_paint`, `needs_relayout`) and an `active_animations` counter.
2. **Idle Sleep:** When no animations or active timers (such as caret blink) are running, the platform loop blocks in `WaitMessage()` (0% CPU). Cross-thread wakeups use `aron_post_invalidate(win)` (`PostMessageW` with `WM_APP_INVALIDATE`).
3. **Frame Pass Ordering (Immediate-Mode Synchronous Interaction):**
   - `Input Snapshot`: Platform records current mouse pos/buttons, wheel delta, key/char events, and active focus before invoking the UI callback.
   - `UI Build & Synchronous Interaction Pass`: Reset frame scratch arena -> invoke user `AronRenderFn(AronCtx *ui, void *user_data)`. Interactive widgets (`aron_button`, `aron_textbox`, `aron_checkbox`, `aron_combobox`, `aron_slider`, etc.) test pointer/keyboard/focus state immediately against **the previous frame's resolved `prev_bounds` stored by `AronId` in `AronStateStore`**, return `bool` (`true` on click/change) and synchronously mutate caller-owned values (`bool *`, `int *`, `float *`, `char *buf`). If a widget mutates layout-affecting state (e.g., opens a dropdown, toggles a panel, changes text), Core marks `needs_relayout = true`.
   - `Layout Pass`: Measure text via `backend->measure_text`, resolve two-pass flexbox bounds & scroll clamping, update `prev_bounds` in `AronStateStore`, and resolve cursor shape (`ARROW`, `HAND`, `IBEAM`, `RESIZE`). (If `needs_relayout` was flagged and structural layout changed, Core runs one immediate follow-up `UI Build + Layout` convergence pass within the same frame before painting so there is zero visible 1-frame pop.)
   - `Draw Command Generation`: Emit sorted `AronCmdList` (base layer + clipped scroll layers + floating overlay/popup/modal/toast layers).
   - `Backend Present`: Translate `AronCmdList` to D2D/D3D11 calls and present via DXGI swap chain.
   - `Animation Tick`: If any spring/tween/caret-blink timer is active, schedule next frame via VSync/timer; otherwise return to `WaitMessage()`.

### 5.2 Immediate-Mode Declaration + Retained State Core
- **Ergonomic C11 API (`aron_run` & Declarative Scopes):**
  - Minimal single-call startup:
    ```c
    aron_run(&(AronAppConfig){
        .title = "My App",
        .width = 960,
        .height = 640,
        .backdrop = ARON_BACKDROP_MICA,
        .theme = ARON_THEME_SYSTEM,
        .render = my_ui,
        .user_data = &app_state,
    });
    ```
  - Inside `my_ui`, callers use clean optional scope macros (`ARON_ROW(ui, ...)`, `ARON_COL(ui, ...)`, `ARON_CARD(ui, ...)`) or explicit `aron_begin_box` / `aron_end_box` pairs, plus one-line widgets (`aron_button`, `aron_textbox`, `aron_toggle`, `aron_combo`, etc.).
- **Widget Identity & Retained State Pool:**
  - Every widget gets a deterministic 64-bit `AronId` derived from its label/key and the current `aron_push_id` / `aron_pop_id` scope stack.
  - `AronStateStore` retains transient UI state across frames (`hover_t`, `press_t`, `focus_t`, `checked_t`, `open_t`, `scroll_x/y`, `caret_byte`, `sel_anchor_byte`, `text_scroll_x`, `prev_bounds`, `last_seen_frame`) and prunes unused entries after 2 unseen frames.
  - Caller pointers (`TextBox` `char *buf`, `ComboBox` label strings) are read/mutated synchronously during `AronRenderFn`, so callers never need long-lived heap copies just to keep widget frames alive.

### 5.3 Flexbox Layout & Overlay Engine
- **Two-Pass Flexbox Solver (Logical px / DIP):**
  1. *Intrinsic Measure Pass (bottom-up):* Computes `FIT` sizes using child contributions and `backend->measure_text(font, text, max_width)`.
  2. *Allocation Pass (top-down):* Distributes remaining space among `GROW` items weighted by flex factor, clamps `min`/`max`, resolves `PERCENT`, applies `padding`, `gap`, `align_items`, and `justify_content`.
- **Clipping & Overlays:**
  - `ScrollView` and `VirtualList` push clip rects and shift child coordinates by `(-scroll_x, -scroll_y)`.
  - Popups (`ComboBox` menu, `Tooltip`, `Modal`, `Toast`) emit into a deferred overlay command/hit layer rendered *after* the base tree and hit-tested *first* (top-most overlay blocks background pointer hits).

### 5.4 Custom Title Bar, Windows 11 Chrome & Backdrop Strategy
- **Frame Extension:** `aron_win32.c` handles `WM_NCCALCSIZE` (removing the default non-client title bar while preserving resize borders, shadow, and maximized monitor insets) and `DwmExtendFrameIntoClientArea` (`-1` when backdrop is active).
- **Hit-Testing (`WM_NCHITTEST`):**
  1. Resize edges (`HTLEFT`, `HTRIGHT`, `HTTOP`, `HTBOTTOM`, corners) within DPI-scaled border thickness.
  2. Registered `AronTitleBar` caption buttons (`Minimize`, `Maximize/Restore`, `Close`) return `HTMINBUTTON`, `HTMAXBUTTON` (enabling native Windows 11 Snap Layouts flyout on hover), and `HTCLOSE`.
  3. Interactive widgets inside the title bar (search input, theme toggle, tabs) return `HTCLIENT`; empty title bar space returns `HTCAPTION` (dragging, double-click maximize, Aero Snap).
- **DWM Theme, Swap Chain & Text Antialiasing (Builder Call):**
  - **`ARON_BACKDROP_SOLID` (Default/Fallback):** Uses an opaque DXGI HWND flip-model swap chain (`DXGI_ALPHA_MODE_IGNORE`) so Direct2D renders **full RGB ClearType** text with zero composition overhead.
  - **`ARON_BACKDROP_MICA` / `MICA_ALT` / `ACRYLIC`:** Uses `CreateSwapChainForComposition` (`DXGI_ALPHA_MODE_PREMULTIPLIED`) bound via `IDCompositionDevice` / `IDCompositionTarget` (`dcomp.h` in C mode + `WS_EX_NOREDIRECTIONBITMAP`) together with `DWMWA_SYSTEMBACKDROP_TYPE` on Windows 11 22H2+ (falling back automatically to `ARON_BACKDROP_SOLID` on Windows 10 or older builds). Under translucent composition targets, Direct2D automatically uses clean **grayscale text antialiasing** (avoiding an expensive dual-target offscreen ClearType composition pass in v1).

### 5.5 Fluent Theme & Token System
- **`AronTheme` struct** carries semantic tokens for **Light** and **Dark** presets inspired by WinUI 3:
  - Surfaces (`canvas`, `layer_card`, `layer_subtle`, `titlebar`, `popup`, `overlay_scrim`)
  - Strokes (`border_card`, `border_control`, `border_focus`, `divider`)
  - Text (`text_primary`, `text_secondary`, `text_disabled`, `text_on_accent`)
  - Accent & Semantic (`accent`, `accent_hover`, `accent_press`, `ok_*`, `warn_*`, `err_*`)
  - Radii (`radius_sm = 4`, `radius_md = 6`, `radius_lg = 10`, `radius_pill = 9999`), Typography ramp (`Segoe UI Variable` with automatic fallback to `Segoe UI`, plus `Cascadia Mono` -> `Consolas` monospace fallback), and cached card elevation shadows.
- `ARON_THEME_SYSTEM` tracks Windows `AppsUseLightTheme` and accent color (handling `WM_SETTINGCHANGE` / `WM_DWMCOLORIZATIONCOLORCHANGED` live!).

### 5.6 Mainstream Widget Set (Locked v1 Scope)
1. **Chrome & Navigation:** `TitleBar`, `NavSidebar` / `NavItem` (with animated active indicator pill), `Tabs` / `SegmentedControl`.
2. **Layout & Display:** `Box` / `Row` / `Col` / `Card`, `Spacer`, `Divider`, `Label` / `Text`, `Badge`, `StatusBanner`, `ProgressBar`, `Image`.
3. **Inputs & Actions:** `Button` (Primary, Secondary, Subtle/Ghost, DangerOutline, IconButton), `TextBox` (single-line, password mask, readonly, multi-line scrollable, UTF-8 buffer binding, selection/clipboard/keyboard shortcuts, IME), `CheckBox`, `ToggleSwitch`, `RadioButton`, `ComboBox`, `Slider`, `NumberSpin`.
4. **Containers & Overlays:** `ScrollView`, `VirtualList` (fixed-row-height virtualized rendering), `Modal` / `Dialog`, `Toast`, `Tooltip`.
*(Deferred to v2: `Breadcrumb`, `DataGrid/Table`, `MenuBar`, `BLUR_REGION` live client-area blur, `CUSTOM_PASS` D3D11 shader callbacks, multi-window support.)*

### 5.7 Backend Interface (`AronBackendOps`) & Headless Testing
- **`AronCmd` primitives:** `ARON_CMD_RECT` (per-corner radii, solid/linear gradient fill, border, drop shadow), `ARON_CMD_TEXT` (string, font slot, color, align, wrap), `ARON_CMD_CLIP_PUSH` / `ARON_CMD_CLIP_POP`, `ARON_CMD_IMAGE` (handle + fit + corner radius). (`ARON_CMD_BLUR_REGION` and `ARON_CMD_CUSTOM_PASS` are reserved enum tags for v2 extension.)
- **Direct2D Shadow Caching (Builder Call):** Pre-render or reuse cached soft elevation shadow sprites/layered translucent strokes on D2D rather than running live Gaussian blur passes every frame.
- **DirectWrite Bridge (`aron_dwrite_bridge.cpp`):** Exposes internal C functions (`aron_dw_create`, `aron_dw_destroy`, `aron_dw_measure_text`, `aron_dw_draw_text`, `aron_dw_hit_test_point`, `aron_dw_hit_test_pos`) wrapping `IDWriteFactory`, `IDWriteTextFormat`, and hashed `IDWriteTextLayout` cache entries so frame drawing avoids per-frame allocations.
- **Headless Mode (`aron_tester`):** Creates a D3D11 `D3D_DRIVER_TYPE_WARP` device + offscreen `ID3D11Texture2D` -> `ID2D1Bitmap1` render target -> exposes raw RGBA pixel sampling (`aron_test_sample_pixel`) and WIC PNG export (`aron_test_snapshot_png`). Unit/visual tests assert geometry invariants, state/input behavior, and programmatic pixel/color checks rather than brittle binary PNG byte comparisons across Windows versions.

---

## 6. Summary of Builder Calls Recorded in Spec

1. **Immediate-mode synchronous interaction (`if (aron_button(...))`)** using previous-frame `prev_bounds` + automatic same-frame relayout convergence when state mutates (chosen over mandatory callbacks to keep C usage minimal and "no ribet").
2. **Single-window v1 scope** (modals/dialogs/popups in-window; `AronApp`/`AronWindow` boundary kept clean for v2 multi-window).
3. **`dcomp.dll` (inbox Windows) + ClearType-on-Solid / Grayscale-on-Mica:** `CreateSwapChainForHwnd` (`IGNORE` alpha, full ClearType) for `SOLID`; `CreateSwapChainForComposition` + `dcomp.h` (`PREMULTIPLIED` alpha, grayscale text AA) for `MICA`/`ACRYLIC`.
4. **No live `BLUR_REGION` or `CUSTOM_PASS` execution in v1:** Kept as clean v2 command-list extension tags while v1 uses DWM Mica/Acrylic + scrims + cached card shadows.
5. **C++17 confined solely to `aron_dwrite_bridge.cpp`:** All headers and rest of `AronUI` are pure C11 (`/MT`).
6. **Locked v1 widget scope:** `Tabs`/`SegmentedControl` included in v1; `Breadcrumb`, `DataGrid/Table`, and `MenuBar` deferred to v2.
7. **Structural + color-sampling assertions in `aron_tester`:** Avoids brittle full-image golden byte hashes across OS/WARP updates while still generating PNG snapshots for human/visual inspection.
