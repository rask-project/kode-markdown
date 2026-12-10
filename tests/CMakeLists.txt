qt_add_executable(tst_markdown tst_markdown.cpp)
target_link_libraries(tst_markdown PRIVATE markdown_core Qt6::Test)
target_compile_options(tst_markdown PRIVATE -fno-exceptions)
add_test(NAME tst_markdown COMMAND tst_markdown)
set_tests_properties(tst_markdown PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# The system's WebKit drawing (a real page; Cocoa's event loop, not offscreen).
qt_add_executable(tst_renderer tst_renderer.cpp)
target_link_libraries(tst_renderer PRIVATE markdown_renderer Qt6::Test)
target_compile_options(tst_renderer PRIVATE -fno-exceptions)
add_test(NAME tst_renderer COMMAND tst_renderer)

# MarkdownView from the plugin's build, Kode's SDK and Rask modules beside it (Cocoa: the drawings' WebKit).
qt_add_executable(tst_view tst_view.cpp)
target_link_libraries(tst_view PRIVATE Qt6::Quick Qt6::Test)
target_compile_options(tst_view PRIVATE -fno-exceptions)
string(JOIN "|" view_qml_dirs "${CMAKE_BINARY_DIR}/plugin/qml" ${KodeSdk_QML_DIRS})
target_compile_definitions(tst_view PRIVATE "KODE_QML_DIRS=\"${view_qml_dirs}\"")
add_dependencies(tst_view kodeplugin_markdown)
add_test(NAME tst_view COMMAND tst_view)
