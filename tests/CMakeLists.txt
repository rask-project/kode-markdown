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
