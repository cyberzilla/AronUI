# AronUI

Lightweight, standalone, modern C11 desktop UI framework for Windows (Win10/Win11) with a clean architecture and strict Core / Platform / Backend boundaries for future OS and GPU shader ports.

## Screenshots

| Overview (Light) | Overview (Dark) |
| :---: | :---: |
| ![AronUI Light Overview](docs/screenshots/gallery_light.png) | ![AronUI Dark Overview](docs/screenshots/gallery_dark.png) |

| Controls & Text Inputs | Modals & Toasts |
| :---: | :---: |
| ![AronUI Inputs](docs/screenshots/gallery_inputs.png) | ![AronUI Modals and Toasts](docs/screenshots/gallery_overlay.png) |

## Highlights

- **Single Static Binary (`/MT`)**: Zero external non-OS DLL dependencies (`user32`, `gdi32`, `d3d11`, `dxgi`, `d2d1`, `dwrite`, `dwmapi`, `dcomp`, `uxtheme`, `windowscodecs`, `comdlg32` only).
- **Ergonomic Immediate-Style C11 API**: Single `aron_run(&cfg)` entry point, `ARON_ROW` / `ARON_COL` / `ARON_CARD` scope macros, synchronous return values (`if (aron_button(...))`) backed by retained `AronWidgetState`.
- **Event-Driven Zero-Polling Loop**: Sleeps cleanly in `WaitMessage()` at idle; runs bounded 16ms animations only while active transitions play.
- **Native Windows Chrome & Typography**: Frameless `TitleBar` (`Standard`, `Compact`, `Dialog`, `Toolbox`) with Win11 Snap Layout (`HTMAXBUTTON`), working Mica / Mica Alt / Acrylic / Solid DirectComposition backdrops with automatic Windows 10 fallback, `PerMonitorV2` DPI-snapped geometry, keyboard `:focus-visible` rings, and Direct2D + DirectWrite UTF-8 shaping & IME support.
- **Widgets & Vector Icons**: Built-in geometric `AronIcon` set, `TitleBar`, `NavSidebar`, `Tabs`, `Card`, `Spacer`, `Divider`, `Label`, `Badge`, `StatusBanner`, `ProgressBar`, `Image`, `Button`, `CheckBox`, `ToggleSwitch`, `RadioButton`, `Slider`, `NumberSpin`, `TextBox` (UTF-8, password mask, multiline, selection, clipboard), auto-hiding overlay scrollbars in `ScrollView` & `VirtualList`, `ComboBox`, animated `Modal` & `Toast`, `Tooltip`.

## Minimal Example

```c
#include "aronui/aronui.h"

static void render(AronCtx *ui, void *ud) {
    int *count = (int *)ud;
    aron_titlebar_begin(ui, "Hello AronUI", "C11");
    aron_titlebar_end(ui);

    ARON_COL(ui, &(AronBoxCfg){.padding = ARON_PAD(20.0f), .gap = 12.0f}) {
        ARON_CARD(ui, "main_card", NULL) {
            aron_label(ui, "Clean standalone C11 UI.", ARON_FONT_SUBTITLE, (AronColor){0});
            if (aron_button(ui, "Increment", &(AronBtnCfg){.kind = ARON_BTN_PRIMARY})) {
                (*count)++;
            }
        }
    }
}

int main(void) {
    int count = 0;
    AronAppConfig cfg = {
        .title = "Hello AronUI",
        .width = 720,
        .height = 460,
        .backdrop = ARON_BACKDROP_MICA,
        .theme = ARON_THEME_SYSTEM,
        .custom_titlebar = true,
        .render = render,
        .user_data = &count
    };
    return aron_run(&cfg);
}
```

## Building & Testing

```powershell
cmake -S . -B build-rel -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-rel
ctest --test-dir build-rel --output-on-failure
```

Targets:
- `aronui` — static library (`aronui.lib`)
- `aronui_gallery` — standalone showcase gallery (`aronui_gallery.exe`, `< 1 MB`)
- `aronui_tests` — CTest headless/WARP test suite
