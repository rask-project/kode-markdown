cmake_minimum_required(VERSION 3.21)

project(kode-markdown VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Qml Quick Test)
qt_standard_project_setup(REQUIRES 6.12)

# Kode's SDK, from a Kode build until it is installed with Kode
# (docs/PLUGINS.md, P3): KODE_DIR the sources, KODE_BUILD_DIR the build.
set(KODE_DIR "${PROJECT_SOURCE_DIR}/../kode" CACHE PATH "Kode's sources")
set(KODE_BUILD_DIR "${KODE_DIR}/build/Qt_6_12_0_for_macOS_Debug" CACHE PATH "Kode's build")
if(NOT EXISTS "${KODE_BUILD_DIR}/sdk/libKodeSdk.dylib")
    message(FATAL_ERROR "Kode's SDK is not built in ${KODE_BUILD_DIR}: build Kode first.")
endif()
add_library(KodeSdk::Sdk SHARED IMPORTED)
set_target_properties(KodeSdk::Sdk PROPERTIES
    IMPORTED_LOCATION "${KODE_BUILD_DIR}/sdk/libKodeSdk.1.dylib"
    INTERFACE_INCLUDE_DIRECTORIES "${KODE_DIR}/sdk/src;${KODE_BUILD_DIR}/sdk/src"
    INTERFACE_LINK_LIBRARIES "Qt6::Core;Qt6::Qml"
)

add_library(md4c STATIC external/md4c/src/md4c.c)
target_include_directories(md4c SYSTEM PUBLIC external/md4c/src)
set_target_properties(md4c PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(markdown_core STATIC
    src/MarkdownLooks.h
    src/MarkdownLooks.cpp
    src/Editing.h
    src/Editing.cpp
)
target_include_directories(markdown_core PUBLIC src)
target_link_libraries(markdown_core PUBLIC md4c KodeSdk::Sdk Qt6::Core)
set_target_properties(markdown_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Laid out as Kode loads a plugin being made (kode --plugin-folder <build>):
# kode-plugin.json beside qml/.
qt_add_qml_module(kodeplugin_markdown
    URI KodePlugins.Markdown
    VERSION 1.0
    PLUGIN_TARGET kodeplugin_markdown
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/KodePlugins/Markdown"
    IMPORT_PATH "${KODE_BUILD_DIR}/sdk/qml" "${KODE_BUILD_DIR}/external/rask/qml"
    QML_FILES qml/Toolbar.qml qml/ToolbarButton.qml
    SOURCES
        src/MarkdownPresenter.h
        src/MarkdownPresenter.cpp
        src/Formatting.h
        src/Formatting.cpp
)
set_target_properties(kodeplugin_markdown PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/KodePlugins/Markdown"
)
target_link_libraries(kodeplugin_markdown PRIVATE markdown_core Qt6::Quick)

foreach(target markdown_core kodeplugin_markdown)
    target_compile_options(${target} PRIVATE -fno-exceptions -Wall -Wextra)
endforeach()

configure_file(kode-plugin.json "${CMAKE_CURRENT_BINARY_DIR}/kode-plugin.json" COPYONLY)

enable_testing()
add_subdirectory(tests)
