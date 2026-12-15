cmake_minimum_required(VERSION 3.21)

project(Pillar VERSION 1.0.0 DESCRIPTION "Church presentation software with a built-in searchable Bible" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# The sources hold UTF-8 text (Korean/Japanese strings, symbols): tell MSVC so
if(MSVC)
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus /W3)
    add_compile_definitions(_USE_MATH_DEFINES NOMINMAX UNICODE _UNICODE)
endif()

option(PILLAR_BUILD_TESTS "Build the tests" ON)
option(PILLAR_BUILD_APP "Build the Pillar program" ON)

option(PILLAR_GPU "Hardware-accelerated drawing of the live views (Qt Quick: Direct3D 11 on Windows)" ON)
option(PILLAR_REQUIRE_GPU "Stop with an error if the GPU drawing can't be built (release builds)" OFF)

if(PILLAR_BUILD_APP)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network Multimedia Svg)
    # The GPU path needs QQuickWidget on every graphics API (Qt 6.7+), Qt Quick and the shader compiler.
    # Without them Pillar still builds and draws everything on the CPU.
    if(PILLAR_GPU)
        if(Qt6_VERSION VERSION_LESS 6.7)
            message(STATUS "Pillar: GPU drawing off (needs Qt 6.7 or newer, found ${Qt6_VERSION})")
            set(PILLAR_GPU OFF)
        else()
            find_package(Qt6 QUIET COMPONENTS Qml Quick QuickWidgets ShaderTools)
            if(Qt6Quick_FOUND AND Qt6QuickWidgets_FOUND AND Qt6ShaderTools_FOUND)
                message(STATUS "Pillar: GPU drawing on (Qt Quick ${Qt6_VERSION})")
            else()
                message(STATUS "Pillar: GPU drawing off (install the Qt Quick and Qt Shader Tools modules)")
                set(PILLAR_GPU OFF)
            endif()
        endif()
    endif()
    if(PILLAR_REQUIRE_GPU AND NOT PILLAR_GPU)
        message(FATAL_ERROR "PILLAR_REQUIRE_GPU is on but the GPU drawing can't be built (see above)")
    endif()
else()
    find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui)
endif()

# ---------- core: data, Bible, slides (no windows) ----------
add_library(pillar_core STATIC
    src/core/Common.h src/core/Common.cpp
    src/core/BibleRef.h src/core/BibleRef.cpp
    src/core/Bible.h src/core/Bible.cpp
    src/core/Store.h src/core/Store.cpp
    src/core/Themes.h src/core/Themes.cpp
    src/core/StageTimer.h src/core/StageTimer.cpp
    src/core/I18n.h src/core/I18n.cpp
    src/core/Slides.h src/core/Slides.cpp
    resources/pillar.qrc
)
target_include_directories(pillar_core PUBLIC src third_party)
target_link_libraries(pillar_core PUBLIC Qt6::Core Qt6::Gui)
# While developing, the program finds the Bibles in the source tree
target_compile_definitions(pillar_core PRIVATE PILLAR_SOURCE_BIBLES="${CMAKE_SOURCE_DIR}/bibles")

# ---------- slide drawing (shared by the program and the sample renderer) ----------
add_library(pillar_render STATIC
    src/render/SlideRenderer.h src/render/SlideRenderer.cpp
    src/render/ImageFx.h src/render/ImageFx.cpp
)
target_link_libraries(pillar_render PUBLIC pillar_core Qt6::Gui)

# ---------- the program ----------
if(PILLAR_BUILD_APP)
set(PILLAR_SOURCES
    src/main.cpp
    src/render/MediaLayer.h src/render/MediaLayer.cpp
    src/render/SlideView.h src/render/SlideView.cpp
    src/render/gpu/Gpu.h src/render/gpu/Gpu.cpp
    src/render/ThumbCache.h src/render/ThumbCache.cpp
    src/output/ScreenManager.h src/output/ScreenManager.cpp
    src/output/OutputWindow.h src/output/OutputWindow.cpp
    src/output/StageView.h src/output/StageView.cpp
    src/remote/RemoteServer.h src/remote/RemoteServer.cpp
    src/ui/Style.h src/ui/Style.cpp
    src/ui/SlideGrid.h src/ui/SlideGrid.cpp
    src/ui/ControlWindow.h src/ui/ControlWindow.cpp
    src/ui/ControlWindow_Bible.cpp
    src/ui/ControlWindow_Library.cpp
    src/ui/ControlWindow_Live.cpp
    src/ui/ControlWindow_Stage.cpp
    src/ui/ControlWindow_Remote.cpp
    src/ui/Dialogs.h src/ui/Dialogs.cpp
    src/ui/ThemeEditor.h src/ui/ThemeEditor.cpp
    src/ui/ThemeBrowser.h src/ui/ThemeBrowser.cpp
    src/ui/StageLayoutEditor.cpp
    src/ui/MediaInspector.cpp
    src/ui/ScreensDialog.cpp
    src/ui/Shortcuts.h src/ui/Shortcuts.cpp
    src/ui/SelfTest.cpp
)
if(WIN32)
    list(APPEND PILLAR_SOURCES resources/pillar.rc)
endif()
if(PILLAR_GPU)
    list(APPEND PILLAR_SOURCES src/render/gpu/GpuScene.h src/render/gpu/GpuScene.cpp src/render/gpu/gpu.qrc)
endif()

qt_add_executable(Pillar WIN32 ${PILLAR_SOURCES})
target_link_libraries(Pillar PRIVATE pillar_render Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::Svg)
if(WIN32)
    target_link_libraries(Pillar PRIVATE ole32 shell32 uuid)
endif()
set_target_properties(Pillar PROPERTIES OUTPUT_NAME "Pillar")
target_compile_definitions(Pillar PRIVATE PILLAR_VERSION="${PROJECT_VERSION}")
if(PILLAR_GPU)
    target_link_libraries(Pillar PRIVATE Qt6::Qml Qt6::Quick Qt6::QuickWidgets)
    target_compile_definitions(Pillar PRIVATE PILLAR_GPU)
    # Optional: the graphics adapter's name for Settings (QRhi is reached through Qt's GuiPrivate target)
    # (only the adapter name is read; the program always ships with the Qt it was built against)
    set(QT_NO_PRIVATE_MODULE_WARNING ON)
    find_package(Qt6 QUIET COMPONENTS GuiPrivate)
    if(TARGET Qt6::GuiPrivate)
        target_link_libraries(Pillar PRIVATE Qt6::GuiPrivate)
        target_compile_definitions(Pillar PRIVATE PILLAR_HAS_RHI)
    endif()
    # Shaders are compiled at build time for every graphics API (HLSL for Direct3D, SPIR-V, GLSL, MSL)
    qt_add_shaders(Pillar "pillar_shaders"
        PREFIX "/pillar/shaders"
        BASE src/render/gpu/shaders
        FILES src/render/gpu/shaders/colorfx.frag src/render/gpu/shaders/blur.frag)
endif()

# The Bibles go next to the program
add_custom_command(TARGET Pillar POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/bibles $<TARGET_FILE_DIR:Pillar>/bibles)

install(TARGETS Pillar RUNTIME DESTINATION .)
install(DIRECTORY bibles DESTINATION .)
install(FILES resources/icon.ico DESTINATION .)
# Licences: Pillar's own, and the notices and licence texts for what ships with it (Qt, FFmpeg, …)
configure_file(packaging/licenses/THIRD-PARTY-NOTICES.txt.in ${CMAKE_BINARY_DIR}/THIRD-PARTY-NOTICES.txt @ONLY)
install(FILES LICENSE DESTINATION licenses RENAME Pillar-LICENSE.txt)
install(FILES ${CMAKE_BINARY_DIR}/THIRD-PARTY-NOTICES.txt
              packaging/licenses/LGPL-3.0.txt packaging/licenses/GPL-3.0.txt
              packaging/licenses/LGPL-2.1.txt packaging/licenses/nlohmann-json-MIT.txt
        DESTINATION licenses)
endif()

# ---------- tests ----------
if(PILLAR_BUILD_TESTS)
    enable_testing()
    add_executable(test_reference tests/test_reference.cpp)
    target_link_libraries(test_reference PRIVATE pillar_core)
    target_compile_definitions(test_reference PRIVATE PILLAR_SOURCE_BIBLES="${CMAKE_SOURCE_DIR}/bibles")
    add_test(NAME reference COMMAND test_reference)

    add_executable(test_core tests/test_core.cpp)
    target_link_libraries(test_core PRIVATE pillar_core)
    add_test(NAME core COMMAND test_core)
    set_tests_properties(core PROPERTIES ENVIRONMENT "PILLAR_DATA_DIR=${CMAKE_BINARY_DIR}/test-data")

    # Draws sample slides (every starter theme and text effect) to PNG files for checking by eye
    add_executable(render_samples tests/render_samples.cpp)
    target_link_libraries(render_samples PRIVATE pillar_render)
endif()
