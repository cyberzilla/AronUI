cmake_minimum_required(VERSION 3.25)
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<CONFIG:Debug,RelWithDebInfo>,Embedded,>")
endif()
project(AronUI LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(aronui STATIC
    src/core/aron_arena.c
    src/core/aron_hash.c
    src/core/aron_theme.c
    src/core/aron_anim.c
    src/core/aron_cmd.c
    src/core/aron_state.c
    src/core/aron_layout.c
    src/core/aron_ctx.c
    src/widgets/aron_widgets_layout.c
    src/widgets/aron_widgets_input.c
    src/widgets/aron_widgets_textbox.c
    src/widgets/aron_widgets_overlay.c
    src/platform/win32/aron_platform_win32.c
    src/backend/win32/aron_dwrite_bridge.cpp
    src/backend/win32/aron_backend_d3d11_d2d.c
)

target_include_directories(aronui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(WIN32)
    target_link_libraries(aronui PUBLIC
        user32
        gdi32
        d3d11
        dxgi
        d2d1
        dwrite
        dwmapi
        dcomp
        uxtheme
        windowscodecs
        comdlg32
        advapi32
        ole32
        shlwapi
    )
endif()

if(MSVC)
    target_compile_options(aronui PRIVATE /W4 /utf-8)
else()
    target_compile_options(aronui PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()

add_executable(aronui_tests
    tests/aronui_tests.c
    examples/gallery.c
)

target_link_libraries(aronui_tests PRIVATE aronui)
target_include_directories(aronui_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/examples
)
target_compile_definitions(aronui_tests PRIVATE ARON_GALLERY_NO_MAIN)

if(MSVC)
    target_compile_options(aronui_tests PRIVATE /W4 /utf-8)
else()
    target_compile_options(aronui_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME aronui_tests COMMAND aronui_tests)

add_executable(aronui_gallery WIN32
    examples/gallery.c
    examples/gallery.rc
)

target_link_libraries(aronui_gallery PRIVATE aronui)
target_include_directories(aronui_gallery PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/examples)

if(MSVC)
    target_compile_options(aronui_gallery PRIVATE /W4 /utf-8)
    target_link_options(aronui_gallery PRIVATE /MANIFEST:NO /ENTRY:mainCRTStartup)
else()
    target_compile_options(aronui_gallery PRIVATE -Wall -Wextra -Wpedantic)
endif()
