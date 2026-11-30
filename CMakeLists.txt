cmake_minimum_required(VERSION 4.5)

project(chiz
    VERSION 0.1.0
    DESCRIPTION "Modern C++23 Modular Terminal UI Framework for Linux"
    LANGUAGES C CXX
)

option(CHIZ_BUILD_TESTS "Build chiz unit and snapshot tests" ${PROJECT_IS_TOP_LEVEL})
option(CHIZ_BUILD_EXAMPLES "Build chiz example applications" ${PROJECT_IS_TOP_LEVEL})
option(CHIZ_BUILD_BENCHMARKS "Build chiz performance benchmarks" ${PROJECT_IS_TOP_LEVEL})
option(CHIZ_INSTALL "Generate install targets for chiz" ${PROJECT_IS_TOP_LEVEL})
option(CHIZ_ENABLE_SANITIZERS "Enable ASan and UBSan in Debug builds" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)
include(FetchContent)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Fetch utf8proc source (v2.10.0) for UAX #29 grapheme segmentation and UAX #11 East Asian widths.
# Compiled directly into libchiz.a (PRIVATE) so installed chizTargets remain 100% self-contained.
set(_saved_scan_utf8 "${CMAKE_CXX_SCAN_FOR_MODULES}")
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(UTF8PROC_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(UTF8PROC_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    utf8proc
    GIT_REPOSITORY https://github.com/JuliaStrings/utf8proc.git
    GIT_TAG v2.10.0
    GIT_SHALLOW TRUE
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(utf8proc)
set(CMAKE_CXX_SCAN_FOR_MODULES "${_saved_scan_utf8}")

set(_chiz_utf8proc_src "${utf8proc_SOURCE_DIR}/utf8proc.c")
set_source_files_properties("${_chiz_utf8proc_src}" PROPERTIES
    COMPILE_DEFINITIONS "UTF8PROC_STATIC;UTF8PROC_EXPORTS"
    COMPILE_OPTIONS "-std=c99;-w"
)

# Core library target (pure C++23 modules)
add_library(chiz STATIC)
add_library(chiz::chiz ALIAS chiz)

target_compile_features(chiz PUBLIC cxx_std_23)
set_target_properties(chiz PROPERTIES
    CXX_SCAN_FOR_MODULES ON
    POSITION_INDEPENDENT_CODE ON
)

target_include_directories(chiz
    PRIVATE
        "$<BUILD_INTERFACE:${utf8proc_SOURCE_DIR}>"
)
target_compile_definitions(chiz PRIVATE UTF8PROC_STATIC)

target_sources(chiz
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/src"
        FILES
            src/chiz.cppm
            src/core/error.cppm
            src/core/geometry.cppm
            src/core/color.cppm
            src/core/style.cppm
            src/text/grapheme.cppm
            src/text/text.cppm
            src/terminal/backend.cppm
            src/terminal/memory_backend.cppm
            src/terminal/linux_backend.cppm
            src/terminal/osc.cppm
            src/core/theme.cppm
            src/buffer/cell.cppm
            src/buffer/buffer.cppm
            src/buffer/renderer.cppm
            src/input/event.cppm
            src/input/vt_parser.cppm
            src/layout/constraint.cppm
            src/layout/flex.cppm
            src/widgets/widget.cppm
            src/widgets/block.cppm
            src/widgets/paragraph.cppm
            src/widgets/primitives.cppm
            src/widgets/controls.cppm
            src/widgets/text_input.cppm
            src/widgets/data.cppm
            src/widgets/feedback.cppm
            src/widgets/tree.cppm
            src/widgets/text_area.cppm
            src/widgets/command_palette.cppm
            src/app/focus.cppm
            src/app/command.cppm
            src/app/runtime.cppm
    PRIVATE
        "${_chiz_utf8proc_src}"
        src/text/grapheme.cpp
        src/text/text.cpp
        src/terminal/linux_backend.cpp
        src/terminal/osc.cpp
        src/core/theme.cpp
        src/buffer/buffer.cpp
        src/buffer/renderer.cpp
        src/input/vt_parser.cpp
        src/layout/flex.cpp
        src/widgets/widget.cpp
        src/widgets/block.cpp
        src/widgets/paragraph.cpp
        src/widgets/primitives.cpp
        src/widgets/controls.cpp
        src/widgets/text_input.cpp
        src/widgets/data.cpp
        src/widgets/feedback.cpp
        src/widgets/tree.cpp
        src/widgets/text_area.cpp
        src/widgets/command_palette.cpp
        src/app/focus.cpp
)

chiz_set_warnings(chiz)

if(CHIZ_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    install(TARGETS chiz
        EXPORT chizTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        FILE_SET CXX_MODULES
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/chiz/modules"
    )

    install(EXPORT chizTargets
        FILE chizTargets.cmake
        NAMESPACE chiz::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/chiz"
        CXX_MODULES_DIRECTORY cxx-modules
    )

    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/chizConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/chizConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/chiz"
    )

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/chizConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
    )

    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/chizConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/chizConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/chiz"
    )
endif()

if(CHIZ_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # GCC 15.2 hits an ICE (cp/module.cc:9996) when compiling std.cc with -fsanitize=undefined.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS "16.0")
        set(_chiz_sanitizers "address")
    else()
        set(_chiz_sanitizers "address,undefined")
    endif()
    target_compile_options(chiz PUBLIC -fsanitize=${_chiz_sanitizers} -fno-omit-frame-pointer)
    target_link_options(chiz PUBLIC -fsanitize=${_chiz_sanitizers})
endif()

if(CHIZ_BUILD_EXAMPLES)
    add_executable(chiz_smoke examples/01_smoke.cpp)
    target_link_libraries(chiz_smoke PRIVATE chiz::chiz)
    set_target_properties(chiz_smoke PROPERTIES CXX_SCAN_FOR_MODULES ON)
    chiz_set_warnings(chiz_smoke)

    add_executable(chiz_input_inspector examples/02_input_inspector.cpp)
    target_link_libraries(chiz_input_inspector PRIVATE chiz::chiz)
    set_target_properties(chiz_input_inspector PROPERTIES CXX_SCAN_FOR_MODULES ON)
    chiz_set_warnings(chiz_input_inspector)

    add_executable(chiz_dashboard examples/03_dashboard_layout.cpp)
    target_link_libraries(chiz_dashboard PRIVATE chiz::chiz)
    set_target_properties(chiz_dashboard PROPERTIES CXX_SCAN_FOR_MODULES ON)
    chiz_set_warnings(chiz_dashboard)

    add_executable(chiz_counter examples/04_counter_mvu.cpp)
    target_link_libraries(chiz_counter PRIVATE chiz::chiz)
    set_target_properties(chiz_counter PROPERTIES CXX_SCAN_FOR_MODULES ON)
    chiz_set_warnings(chiz_counter)

    add_executable(chiz_gallery examples/05_widget_gallery.cpp)
    target_link_libraries(chiz_gallery PRIVATE chiz::chiz)
    set_target_properties(chiz_gallery PROPERTIES CXX_SCAN_FOR_MODULES ON)
    chiz_set_warnings(chiz_gallery)

    add_executable(chiz_inline examples/06_inline_progress.cpp)
    target_link_libraries(chiz_inline PRIVATE chiz::chiz)
    set_target_properties(chiz_inline PROPERTIES CXX_SCAN_FOR_MODULES ON)
    chiz_set_warnings(chiz_inline)
endif()

if(CHIZ_BUILD_BENCHMARKS)
    add_executable(chiz_bench benchmarks/diff_render_bench.cpp)
    target_link_libraries(chiz_bench PRIVATE chiz::chiz)
    set_target_properties(chiz_bench PROPERTIES CXX_SCAN_FOR_MODULES ON)
    chiz_set_warnings(chiz_bench)
endif()

if(CHIZ_BUILD_TESTS)
    include(CTest)
    include(FetchContent)

    # Disable module scanning while configuring Catch2
    set(_saved_scan "${CMAKE_CXX_SCAN_FOR_MODULES}")
    set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.8.1
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(Catch2)

    set(CMAKE_CXX_SCAN_FOR_MODULES "${_saved_scan}")

    add_executable(chiz_tests
        tests/unit/core_tests.cpp
        tests/unit/text_tests.cpp
        tests/unit/vt_parser_tests.cpp
        tests/unit/layout_tests.cpp
        tests/unit/mvu_tests.cpp
        tests/unit/phase6_tests.cpp
        tests/unit/advanced_widgets_tests.cpp
        tests/unit/phase9_tests.cpp
        tests/snapshot/buffer_renderer_tests.cpp
        tests/snapshot/widget_tests.cpp
    )
    target_link_libraries(chiz_tests PRIVATE chiz::chiz Catch2::Catch2WithMain)
    set_target_properties(chiz_tests PROPERTIES CXX_SCAN_FOR_MODULES ON)
    chiz_set_warnings(chiz_tests)

    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
    include(Catch)
    catch_discover_tests(chiz_tests)
endif()
