cmake_minimum_required(VERSION 3.21)
project(LgnReader VERSION 0.2.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(WINDOWN_STATIC_BUILD "Build a fully static single-exe binary" OFF)
option(WINDOWN_USE_WEBVIEW2  "Use Microsoft WebView2 instead of QWebEngine" OFF)

# ---------------------------------------------------------------------------
# Qt
# ---------------------------------------------------------------------------
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Svg)

if(WINDOWN_USE_WEBVIEW2)
    add_compile_definitions(WINDOWN_USE_WEBVIEW2)
else()
    find_package(Qt6 REQUIRED COMPONENTS WebEngineWidgets)
endif()

# ---------------------------------------------------------------------------
# Hoedown (Markdown parser - fetched at configure time)
# ---------------------------------------------------------------------------
include(FetchContent)

FetchContent_Declare(
    hoedown
    GIT_REPOSITORY https://github.com/hoedown/hoedown.git
    GIT_TAG        3.0.7
)
FetchContent_MakeAvailable(hoedown)

file(GLOB HOEDOWN_SOURCES "${hoedown_SOURCE_DIR}/src/*.c")
add_library(hoedown STATIC ${HOEDOWN_SOURCES})
target_include_directories(hoedown PUBLIC "${hoedown_SOURCE_DIR}/src")

# ---------------------------------------------------------------------------
# WebView2 SDK (Windows only)
# ---------------------------------------------------------------------------
if(WINDOWN_USE_WEBVIEW2 AND WIN32)
    FetchContent_Declare(
        webview2
        URL https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.2792.45
        URL_HASH SHA256=02ffd77440c09b5ff60f5f06defdc3fb07fb5630077c7cf6115bf6be793f91e3
    )
    FetchContent_MakeAvailable(webview2)
endif()

# ---------------------------------------------------------------------------
# FakeVim (vendored from https://github.com/hluk/FakeVim, GPL-3.0)
# ---------------------------------------------------------------------------
add_library(fakevim STATIC
    third_party/fakevim/fakevimactions.cpp
    third_party/fakevim/fakevimactions.h
    third_party/fakevim/fakevimhandler.cpp
    third_party/fakevim/fakevimhandler.h
    third_party/fakevim/fakevimtr.h
)
target_compile_features(fakevim PUBLIC cxx_std_20)
include(GenerateExportHeader)
generate_export_header(fakevim
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/fakevim_gen/private/fakevim_export.h"
)
target_include_directories(fakevim PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fakevim"
    "${CMAKE_CURRENT_BINARY_DIR}/fakevim_gen"
)
target_compile_definitions(fakevim
    PUBLIC
        FAKEVIM_STANDALONE
        FAKEVIM_STATIC_DEFINE
    PRIVATE
        QT_NO_CAST_TO_ASCII
        QT_RESTRICTED_CAST_FROM_ASCII
        UTILS_STATIC_LIBRARY
)
target_link_libraries(fakevim PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

# ---------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------
set(LGNREADER_SOURCES
    src/main.cpp
    src/AiContext.h             src/AiContext.cpp
    src/CliOptions.h            src/CliOptions.cpp
    src/Document.h              src/Document.cpp
    src/EasterEggWidget.h       src/EasterEggWidget.cpp
    src/Editor.h                src/Editor.cpp
    src/EditorLayout.h          src/EditorLayout.cpp
    src/FindReplaceDialog.h     src/FindReplaceDialog.cpp
    src/MarkdownTableFormatter.h src/MarkdownTableFormatter.cpp
    src/MainWindow.h            src/MainWindow.cpp
    src/MarkdownHighlighter.h   src/MarkdownHighlighter.cpp
    src/MarkdownRenderer.h      src/MarkdownRenderer.cpp
    src/Preferences.h           src/Preferences.cpp
    src/PreferencesDialog.h     src/PreferencesDialog.cpp
    src/PreviewWidget.h         src/PreviewWidget.cpp
    src/ShortcutsDialog.h       src/ShortcutsDialog.cpp
    src/ThemeParser.h           src/ThemeParser.cpp
)

# ---------------------------------------------------------------------------
# Resources
# ---------------------------------------------------------------------------
set(LGNREADER_RESOURCES resources/windown3000.qrc)

# ---------------------------------------------------------------------------
# Core library (shared between app and tests)
# ---------------------------------------------------------------------------
set(LGNREADER_LIB_SOURCES ${LGNREADER_SOURCES})
list(REMOVE_ITEM LGNREADER_LIB_SOURCES src/main.cpp)

add_library(LgnReaderLib STATIC ${LGNREADER_LIB_SOURCES} ${LGNREADER_RESOURCES})
target_include_directories(LgnReaderLib PUBLIC src)
target_link_libraries(LgnReaderLib PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Svg
    hoedown
    fakevim
)

if(WINDOWN_USE_WEBVIEW2 AND WIN32)
    target_include_directories(LgnReaderLib PUBLIC
        "${webview2_SOURCE_DIR}/build/native/include"
    )
    target_link_directories(LgnReaderLib PUBLIC
        "${webview2_SOURCE_DIR}/build/native/x64"
    )
    target_link_libraries(LgnReaderLib PUBLIC
        WebView2LoaderStatic.lib
        ole32
        shlwapi
        advapi32
    )
else()
    target_link_libraries(LgnReaderLib PUBLIC Qt6::WebEngineWidgets)
endif()

# ---------------------------------------------------------------------------
# Application target
# NOTE: resources/windown3000.rc MUST be attached directly to the executable
# target (not LgnReaderLib static library), otherwise MSVC omits the icon
# and VERSIONINFO resources from LgnReader.exe.
# ---------------------------------------------------------------------------
if(WIN32)
    qt_add_executable(LgnReader WIN32 src/main.cpp resources/windown3000.rc)
    target_link_libraries(LgnReader PRIVATE LgnReaderLib shell32)
else()
    qt_add_executable(LgnReader src/main.cpp)
    target_link_libraries(LgnReader PRIVATE LgnReaderLib)
endif()

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------
install(TARGETS LgnReader RUNTIME DESTINATION bin)

if(WIN32 AND WINDOWN_USE_WEBVIEW2 AND NOT WINDOWN_STATIC_BUILD)
    install(FILES
        "${webview2_SOURCE_DIR}/build/native/x64/WebView2Loader.dll"
        DESTINATION bin
    )
endif()

# ---------------------------------------------------------------------------
# Static build configuration
# ---------------------------------------------------------------------------
if(WINDOWN_STATIC_BUILD AND WIN32)
    set_target_properties(LgnReader PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded"
    )
    target_link_options(LgnReader PRIVATE /LTCG /OPT:REF /OPT:ICF)
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
option(WINDOWN_BUILD_TESTS "Build tests" ON)

if(WINDOWN_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)

    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.15.2
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    macro(lgnreader_add_test TEST_NAME TEST_SOURCE)
        add_executable(${TEST_NAME} ${TEST_SOURCE})
        target_link_libraries(${TEST_NAME} PRIVATE
            LgnReaderLib
            GTest::gtest_main
            Qt6::Test
        )
        add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
    endmacro()

    lgnreader_add_test(test_markdown_renderer  tests/test_markdown_renderer.cpp)
    lgnreader_add_test(test_theme_parser       tests/test_theme_parser.cpp)
    lgnreader_add_test(test_preferences        tests/test_preferences.cpp)
    lgnreader_add_test(test_document           tests/test_document.cpp)
    lgnreader_add_test(test_editor             tests/test_editor.cpp)
    lgnreader_add_test(test_find_replace       tests/test_find_replace.cpp)
    lgnreader_add_test(test_lgn_features       tests/test_lgn_features.cpp)
    lgnreader_add_test(test_table_formatter    tests/test_table_formatter.cpp)
    lgnreader_add_test(test_ui_features        tests/test_ui_features.cpp)
    lgnreader_add_test(test_line_numbers       tests/test_line_numbers.cpp)
endif()
