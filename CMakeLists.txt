cmake_minimum_required(VERSION 3.21)

project(kode-markdown VERSION 0.5.2 LANGUAGES C CXX OBJCXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Qml Quick Test)
qt_standard_project_setup(REQUIRES 6.12)

# Kode's SDK (docs/PLUGINS.md in Kode, "Getting it"): KodeSdk_DIR its
# release's lib/cmake/KodeSdk, or a Kode build's sdk/.
find_package(KodeSdk 1.16 REQUIRED)

add_library(md4c STATIC external/md4c/src/md4c.c)
target_include_directories(md4c SYSTEM PUBLIC external/md4c/src)
set_target_properties(md4c PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(markdown_core STATIC
    src/MarkdownLooks.h
    src/MarkdownLooks.cpp
    src/Editing.h
    src/Editing.cpp
    src/Html.h
    src/Html.cpp
)
target_include_directories(markdown_core PUBLIC src)
target_link_libraries(markdown_core PUBLIC md4c KodeSdk::Sdk Qt6::Core)
set_target_properties(markdown_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# What draws math and diagrams in a WKWebView (src/Renderer.mm), pinned by
# version and checked; in the plugin's resources, compressed.
set(renderer_scripts
    "mermaid.min.js|https://cdn.jsdelivr.net/npm/mermaid@11.17.2/dist/mermaid.min.js|581ed7d74bd9048d0e3a91363927d72ef22942d7722546b27f7cc29e35390eb8"
    "tex-svg-full.js|https://cdn.jsdelivr.net/npm/mathjax@3.2.2/es5/tex-svg-full.js|a4354ff94fd868aea0cc6eaaa79a57fda0588646fc46ee3700a349ee0a11cbe6"
)
set(renderer_dir "${CMAKE_CURRENT_BINARY_DIR}/renderer")
set(renderer_files)
foreach(script IN LISTS renderer_scripts)
    string(REPLACE "|" ";" script "${script}")
    list(GET script 0 name)
    list(GET script 1 url)
    list(GET script 2 hash)
    if(NOT EXISTS "${renderer_dir}/${name}")
        file(DOWNLOAD "${url}" "${renderer_dir}/${name}" EXPECTED_HASH SHA256=${hash} STATUS status)
        list(GET status 0 code)
        if(NOT code EQUAL 0)
            file(REMOVE "${renderer_dir}/${name}")
            message(FATAL_ERROR "Downloading ${url}: ${status}")
        endif()
    endif()
    list(APPEND renderer_files "${renderer_dir}/${name}")
endforeach()
configure_file(src/renderer/draw.js "${renderer_dir}/draw.js" COPYONLY)
list(APPEND renderer_files "${renderer_dir}/draw.js")

add_library(markdown_renderer STATIC
    src/Renderer.h
    src/Renderer.cpp
    src/WebPage.h
    src/WebPage.mm
)
qt_add_resources(markdown_renderer renderer_scripts
    PREFIX /kode-markdown
    BASE "${renderer_dir}"
    FILES ${renderer_files}
    OPTIONS --compress 9 --threshold 0
)
set_source_files_properties(src/WebPage.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
target_link_libraries(markdown_renderer PUBLIC markdown_core Qt6::Gui "-framework WebKit" "-framework Foundation")
set_target_properties(markdown_renderer PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Laid out in build/plugin as Kode loads it (kode --plugin-folder build/plugin);
# package-plugin makes its zip.
kode_add_plugin(kodeplugin_markdown
    MANIFEST kode-plugin.json
    QML_FILES
        qml/MarkdownView.qml
        qml/Toolbar.qml
    SOURCES
        src/MarkdownPresenter.h
        src/MarkdownPresenter.cpp
        src/MarkdownText.h
        src/MarkdownText.cpp
        src/Formatting.h
        src/Formatting.cpp
)
target_link_libraries(kodeplugin_markdown PRIVATE markdown_core markdown_renderer)

foreach(target markdown_core markdown_renderer kodeplugin_markdown)
    target_compile_options(${target} PRIVATE -fno-exceptions -Wall -Wextra)
endforeach()

enable_testing()
add_subdirectory(tests)
