cmake_minimum_required(VERSION 3.21)

project(Pillar VERSION 1.3.2 DESCRIPTION "Church presentation software with a built-in searchable Bible" LANGUAGES CXX)

if(APPLE)
    enable_language(C)
    enable_language(OBJC)
    enable_language(OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 17)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
endif()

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
option(PILLAR_DECKLINK "Blackmagic DeckLink output (the card's driver, Desktop Video, is needed at run time)" ON)
option(PILLAR_REQUIRE_DECKLINK "Stop with an error if DeckLink support can't be built (release builds)" OFF)
option(PILLAR_SPOUT "Spout output on Windows (shares the picture with other programs through the graphics card)" ON)
option(PILLAR_SYPHON "Syphon output on macOS (shares the picture with programs on this computer)" ON)
option(PILLAR_AI "AI upscaling of pictures and videos with OpenVINO (NPU, graphics or processor), when OpenVINO is found" ON)
option(PILLAR_ONNXRUNTIME "AI upscaling with ONNX Runtime too: DirectML (NVIDIA, AMD, Intel graphics) and AMD Ryzen AI NPUs (onnxruntime is loaded at run time)" ON)
option(PILLAR_REQUIRE_AI "Stop with an error if AI upscaling (OpenVINO, and FFmpeg's libraries for video) can't be built" OFF)
set(PILLAR_FFMPEG_DIR "" CACHE PATH "FFmpeg development files (include/ and lib/) for video upscaling, on Windows")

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

if(NOT APPLE)
    set(PILLAR_SYPHON OFF)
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
    src/core/Zip.h src/core/Zip.cpp
    src/core/ProPresenter.h src/core/ProPresenter.cpp
    src/core/FontLibrary.h src/core/FontLibrary.cpp
    src/core/Pack.h src/core/Pack.cpp
    src/core/OnlineBible.h src/core/OnlineBible.cpp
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
    src/output/VideoSinks.h src/output/NdiSink.cpp src/output/DeckLinkSink.cpp src/output/SpoutSink.cpp
    src/output/VideoOutputs.h src/output/VideoOutputs.cpp
    src/audio/AudioRouting.h src/audio/AudioRouting.cpp
    src/ai/Upscaler.h src/ai/Upscaler.cpp src/ai/UpscaleEngine.h src/ai/OrtUpscale.cpp src/ai/VideoUpscale.h src/ai/VideoUpscale.cpp src/ai/UpscaleJobs.h src/ai/UpscaleJobs.cpp
    src/remote/RemoteServer.h src/remote/RemoteServer.cpp
    src/remote/QlcClient.h src/remote/QlcClient.cpp
    src/remote/CompanionClient.h src/remote/CompanionClient.cpp
    src/remote/OnlineBibleClient.h src/remote/OnlineBibleClient.cpp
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
    src/ui/MediaPropsEditor.h src/ui/MediaPropsEditor.cpp
    src/ui/AdvancedEdit.cpp
    src/ui/ShareDialog.cpp
    src/ui/OnlineBiblesDialog.cpp
    src/ui/MoreBiblesDialog.cpp
    src/ui/Updater.cpp
    src/ui/ScreensDialog.cpp
    src/ui/VideoOutputsDialog.cpp
    src/ui/AudioDialog.cpp
    src/ui/LightingDialog.cpp src/ui/CompanionDialog.cpp
    src/ui/UpscaleDialog.cpp
    src/ui/Shortcuts.h src/ui/Shortcuts.cpp
    src/ui/SelfTest.cpp
)
if(WIN32)
    list(APPEND PILLAR_SOURCES resources/pillar.rc)
endif()

if(PILLAR_SYPHON)
    file(GLOB SYPHON_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_SOURCE_DIR}/third_party/syphon/Sources/*.m
        ${CMAKE_SOURCE_DIR}/third_party/syphon/Sources/*.c)
    add_library(pillar_syphon STATIC ${SYPHON_SOURCES})
    target_include_directories(pillar_syphon PRIVATE
        ${CMAKE_SOURCE_DIR}/third_party/syphon
        ${CMAKE_SOURCE_DIR}/third_party/syphon/Syphon
        ${CMAKE_SOURCE_DIR}/third_party/syphon/Sources)
    target_compile_options(pillar_syphon PRIVATE
        $<$<COMPILE_LANGUAGE:OBJC>:-fobjc-arc>
        $<$<COMPILE_LANGUAGE:OBJC>:-include>
        $<$<COMPILE_LANGUAGE:OBJC>:${CMAKE_SOURCE_DIR}/third_party/syphon/Sources/Syphon_Prefix.pch>
        -DGL_SILENCE_DEPRECATION)
    foreach(framework Foundation Metal OpenGL IOSurface)
        find_library(${framework}_FRAMEWORK ${framework} REQUIRED)
        target_link_libraries(pillar_syphon PUBLIC ${${framework}_FRAMEWORK})
    endforeach()
    list(APPEND PILLAR_SOURCES src/output/SyphonSink.mm)
endif()
if(PILLAR_GPU)
    list(APPEND PILLAR_SOURCES src/render/gpu/GpuScene.h src/render/gpu/GpuScene.cpp src/render/gpu/gpu.qrc)
endif()

# Blackmagic DeckLink: Windows and Linux use third_party/decklink; macOS uses the SDK headers below.
# Windows uses COM; Linux and macOS use the SDK dispatch implementation.
set(PILLAR_DECKLINK_DIR ${CMAKE_SOURCE_DIR}/third_party/decklink)
if(PILLAR_DECKLINK)
    if(WIN32)
        find_program(PILLAR_MIDL midl)
        if(PILLAR_MIDL)
            set(DL_OUT ${CMAKE_BINARY_DIR}/decklink)
            file(MAKE_DIRECTORY ${DL_OUT})
            if(CMAKE_SIZEOF_VOID_P EQUAL 8)
                set(DL_ENV x64)
            else()
                set(DL_ENV win32)
            endif()
            add_custom_command(
                OUTPUT ${DL_OUT}/DeckLinkAPI_h.h ${DL_OUT}/DeckLinkAPI_i.c
                COMMAND ${PILLAR_MIDL} /nologo /env ${DL_ENV} /h DeckLinkAPI_h.h /iid DeckLinkAPI_i.c /tlb DeckLinkAPI.tlb
                        /out ${DL_OUT} /I ${PILLAR_DECKLINK_DIR}/win ${PILLAR_DECKLINK_DIR}/win/DeckLinkAPI.idl
                DEPENDS ${PILLAR_DECKLINK_DIR}/win/DeckLinkAPI.idl
                COMMENT "Compiling the DeckLink interface (MIDL)")
            list(APPEND PILLAR_SOURCES ${DL_OUT}/DeckLinkAPI_h.h)
            set_source_files_properties(${DL_OUT}/DeckLinkAPI_h.h ${DL_OUT}/DeckLinkAPI_i.c PROPERTIES GENERATED TRUE HEADER_FILE_ONLY TRUE)
            message(STATUS "Pillar: Blackmagic DeckLink output on")
        else()
            message(STATUS "Pillar: Blackmagic DeckLink output off (MIDL not found: build from a Visual Studio developer prompt)")
            set(PILLAR_DECKLINK OFF)
        endif()
    elseif(UNIX AND NOT APPLE)
        list(APPEND PILLAR_SOURCES ${PILLAR_DECKLINK_DIR}/linux/DeckLinkAPIDispatch.cpp)
        message(STATUS "Pillar: Blackmagic DeckLink output on")
    elseif(APPLE)
        list(APPEND PILLAR_SOURCES ${CMAKE_SOURCE_DIR}/blackmagic/Mac/include/DeckLinkAPIDispatch.cpp)
        message(STATUS "Pillar: Blackmagic DeckLink output on")
    else()
        message(STATUS "Pillar: Blackmagic DeckLink output off (not supported on this system yet)")
        set(PILLAR_DECKLINK OFF)
    endif()
endif()
if(PILLAR_REQUIRE_DECKLINK AND NOT PILLAR_DECKLINK)
    message(FATAL_ERROR "PILLAR_REQUIRE_DECKLINK is on but DeckLink support can't be built (see above)")
endif()

# Spout (BSD licence, third_party/spout): SpoutDX sends a Direct3D 11 texture other programs open by name
if(PILLAR_SPOUT AND NOT WIN32)
    set(PILLAR_SPOUT OFF)
endif()
if(PILLAR_SPOUT)
    file(GLOB SPOUT_SOURCES ${CMAKE_SOURCE_DIR}/third_party/spout/*.cpp)
    add_library(spoutdx STATIC ${SPOUT_SOURCES})
    target_include_directories(spoutdx PUBLIC ${CMAKE_SOURCE_DIR}/third_party/spout)
    target_compile_definitions(spoutdx PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(spoutdx PRIVATE $<$<CXX_COMPILER_ID:MSVC>:_MBCS>)
    target_compile_options(spoutdx PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W0>)
    target_link_libraries(spoutdx PUBLIC d3d9 d3d11 dxgi version winmm comctl32 advapi32 shell32 shlwapi ole32 oleaut32 uuid)
    message(STATUS "Pillar: Spout output on")
endif()

# AI upscaling: OpenVINO runs the model (pip install openvino gives the C++ files too:
# -DOpenVINO_DIR=<site-packages>/openvino/cmake); FFmpeg's libraries read and write the videos
# (the same libraries Qt Multimedia ships)
set(PILLAR_OPENVINO OFF)
set(PILLAR_VIDEO_UPSCALE OFF)
if(NOT PILLAR_AI)
    set(PILLAR_ONNXRUNTIME OFF)
endif()
if(PILLAR_AI)
    find_package(OpenVINO QUIET COMPONENTS Runtime)
    if(OpenVINO_FOUND)
        set(PILLAR_OPENVINO ON)
        message(STATUS "Pillar: AI upscaling on (OpenVINO ${OpenVINO_VERSION})")
    else()
        message(STATUS "Pillar: AI upscaling with OpenVINO off (not found: pip install openvino, then -DOpenVINO_DIR=<site-packages>/openvino/cmake)")
    endif()
    if(PILLAR_ONNXRUNTIME)
        message(STATUS "Pillar: AI upscaling with ONNX Runtime on (DirectML, AMD Ryzen AI; onnxruntime is loaded at run time)")
    endif()
    if(PILLAR_OPENVINO OR PILLAR_ONNXRUNTIME)
        if(PILLAR_FFMPEG_DIR)
            set(PILLAR_FF_LIBS)
            foreach(lib avformat avcodec avutil swscale)
                find_library(PILLAR_FF_${lib} NAMES ${lib} PATHS ${PILLAR_FFMPEG_DIR}/lib NO_DEFAULT_PATH)
                list(APPEND PILLAR_FF_LIBS ${PILLAR_FF_${lib}})
            endforeach()
            if(EXISTS ${PILLAR_FFMPEG_DIR}/include/libavformat/avformat.h AND PILLAR_FF_avformat AND PILLAR_FF_swscale)
                add_library(pillar_ffmpeg INTERFACE)
                target_include_directories(pillar_ffmpeg INTERFACE ${PILLAR_FFMPEG_DIR}/include)
                target_link_libraries(pillar_ffmpeg INTERFACE ${PILLAR_FF_LIBS})
                set(PILLAR_VIDEO_UPSCALE ON)
            endif()
        else()
            find_package(PkgConfig QUIET)
            if(PkgConfig_FOUND)
                pkg_check_modules(PILLAR_FF IMPORTED_TARGET libavformat libavcodec libavutil libswscale)
                if(PILLAR_FF_FOUND)
                    add_library(pillar_ffmpeg INTERFACE)
                    target_link_libraries(pillar_ffmpeg INTERFACE PkgConfig::PILLAR_FF)
                    set(PILLAR_VIDEO_UPSCALE ON)
                endif()
            endif()
        endif()
        if(PILLAR_VIDEO_UPSCALE)
            message(STATUS "Pillar: video upscaling on (FFmpeg libraries)")
        else()
            message(STATUS "Pillar: video upscaling off (FFmpeg development files not found: set PILLAR_FFMPEG_DIR, or install them for pkg-config)")
        endif()
    endif()
endif()
if(PILLAR_REQUIRE_AI AND NOT (PILLAR_OPENVINO AND PILLAR_VIDEO_UPSCALE))
    message(FATAL_ERROR "PILLAR_REQUIRE_AI is on but AI upscaling can't be built (see above)")
endif()

qt_add_executable(Pillar WIN32 ${PILLAR_SOURCES})
if(PILLAR_SYPHON)
    target_compile_definitions(Pillar PRIVATE PILLAR_SYPHON)
    target_include_directories(Pillar PRIVATE ${CMAKE_SOURCE_DIR}/third_party/syphon)
    target_link_libraries(Pillar PRIVATE pillar_syphon)
    set_source_files_properties(src/output/SyphonSink.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc;-DGL_SILENCE_DEPRECATION")
endif()
if(PILLAR_OPENVINO)
    target_compile_definitions(Pillar PRIVATE PILLAR_OPENVINO)
    target_link_libraries(Pillar PRIVATE openvino::runtime)
    # the model (Real-ESRGAN compact, BSD-3-Clause; made by tools/make_upscale_model.py) is built in
    qt_add_resources(Pillar "upscale_model" PREFIX "/pillar/models" BASE resources/models
                     FILES resources/models/upscale-x4.xml resources/models/upscale-x4.bin)
endif()
if(PILLAR_ONNXRUNTIME)
    # The same model for ONNX Runtime: float for DirectML, INT8 (XINT8) for AMD's NPU
    target_compile_definitions(Pillar PRIVATE PILLAR_ONNXRUNTIME)
    target_include_directories(Pillar PRIVATE third_party/onnxruntime)
    if(WIN32)
        target_link_libraries(Pillar PRIVATE dxgi d3d12)
    else()
        target_link_libraries(Pillar PRIVATE ${CMAKE_DL_LIBS})
    endif()
    qt_add_resources(Pillar "upscale_model_onnx" PREFIX "/pillar/models" BASE resources/models
                     FILES resources/models/upscale-x4.onnx resources/models/upscale-x4-npu.onnx)
endif()
if(PILLAR_VIDEO_UPSCALE)
    target_compile_definitions(Pillar PRIVATE PILLAR_VIDEO_UPSCALE)
    target_link_libraries(Pillar PRIVATE pillar_ffmpeg)
endif()
if(PILLAR_SPOUT)
    target_compile_definitions(Pillar PRIVATE PILLAR_SPOUT)
    target_link_libraries(Pillar PRIVATE spoutdx)
endif()
# NDI: the SDK's headers (MIT licence) are in third_party/ndi; the runtime is loaded when an output starts
target_include_directories(Pillar PRIVATE ${CMAKE_SOURCE_DIR}/third_party/ndi)
if(PILLAR_DECKLINK)
    target_compile_definitions(Pillar PRIVATE PILLAR_DECKLINK)
    if(WIN32)
        target_include_directories(Pillar PRIVATE ${DL_OUT})
        target_link_libraries(Pillar PRIVATE oleaut32)
    else()
        if(APPLE)
            target_include_directories(Pillar PRIVATE ${CMAKE_SOURCE_DIR}/blackmagic/Mac/include)
            find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
            target_link_libraries(Pillar PRIVATE ${COREFOUNDATION_FRAMEWORK})
        else()
            target_include_directories(Pillar PRIVATE ${PILLAR_DECKLINK_DIR}/linux)
        endif()
        find_package(Threads REQUIRED)
        target_link_libraries(Pillar PRIVATE ${CMAKE_DL_LIBS} Threads::Threads)
        set_source_files_properties(${PILLAR_DECKLINK_DIR}/linux/DeckLinkAPIDispatch.cpp PROPERTIES SKIP_AUTOMOC ON COMPILE_OPTIONS "-w")
    endif()
endif()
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
              packaging/licenses/LGPL-2.1.txt packaging/licenses/nlohmann-json-MIT.txt packaging/licenses/ProPresenter7-Proto-MIT.txt
        DESTINATION licenses)
install(FILES third_party/decklink/LICENSE.txt DESTINATION licenses RENAME DeckLink-SDK-BSL-1.0.txt)
if(APPLE AND PILLAR_DECKLINK)
    install(FILES blackmagic/Mac/include/LICENSE.txt DESTINATION licenses RENAME DeckLink-Mac-SDK-LICENSE.txt)
endif()
install(FILES third_party/spout/LICENSE.txt DESTINATION licenses RENAME Spout-SDK-BSD-2-Clause.txt)
if(PILLAR_SYPHON)
    install(FILES third_party/syphon/LICENSE.txt DESTINATION licenses RENAME Syphon-Framework-BSD-3-Clause.txt)
endif()
install(FILES third_party/onnxruntime/LICENSE.txt DESTINATION licenses RENAME ONNX-Runtime-MIT.txt)
install(FILES resources/models/LICENSE-Real-ESRGAN.txt DESTINATION licenses RENAME Real-ESRGAN-BSD-3-Clause.txt)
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
    target_compile_definitions(test_core PRIVATE PILLAR_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data")
    add_test(NAME core COMMAND test_core)
    set_tests_properties(core PROPERTIES ENVIRONMENT "PILLAR_DATA_DIR=${CMAKE_BINARY_DIR}/test-data")

    # Draws sample slides (every starter theme and text effect) to PNG files for checking by eye
    add_executable(render_samples tests/render_samples.cpp)
    target_link_libraries(render_samples PRIVATE pillar_render)

    # Stand-ins for the NDI runtime and Blackmagic's driver, so the self-test can drive both outputs
    # on a machine with neither (PILLAR_NDI_LIB=.../fakes/libndi.so, LD_LIBRARY_PATH=.../fakes)
    if(PILLAR_BUILD_APP AND UNIX AND NOT APPLE)
        add_library(fake_ndi SHARED tests/fake_ndi.cpp)
        target_include_directories(fake_ndi PRIVATE third_party/ndi)
        set_target_properties(fake_ndi PROPERTIES OUTPUT_NAME ndi LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/fakes)
        if(PILLAR_DECKLINK)
            add_library(fake_decklink SHARED tests/fake_decklink.cpp)
            target_include_directories(fake_decklink PRIVATE third_party/decklink/linux)
            target_link_libraries(fake_decklink PRIVATE Threads::Threads)
            set_target_properties(fake_decklink PROPERTIES OUTPUT_NAME DeckLinkAPI LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/fakes)
        endif()
    endif()
endif()
