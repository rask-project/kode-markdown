cmake_minimum_required(VERSION 3.21)

project(kode-markdown VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Qml Quick Test)
qt_standard_project_setup(REQUIRES 6.12)

# Kode's SDK (docs/PLUGINS.md in Kode, "Getting it"): KodeSdk_DIR its
# release's lib/cmake/KodeSdk, or a Kode build's sdk/.
find_package(KodeSdk 1.4 REQUIRED)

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

# Laid out in build/plugin as Kode loads it (kode --plugin-folder build/plugin);
# package-plugin makes its zip.
kode_add_plugin(kodeplugin_markdown
    MANIFEST kode-plugin.json
    QML_FILES qml/Toolbar.qml
    SOURCES
        src/MarkdownPresenter.h
        src/MarkdownPresenter.cpp
        src/Formatting.h
        src/Formatting.cpp
)
target_link_libraries(kodeplugin_markdown PRIVATE markdown_core)

foreach(target markdown_core kodeplugin_markdown)
    target_compile_options(${target} PRIVATE -fno-exceptions -Wall -Wextra)
endforeach()

enable_testing()
add_subdirectory(tests)
