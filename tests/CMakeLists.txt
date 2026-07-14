add_executable(test_markdown test_markdown.cpp)
target_link_libraries(test_markdown PRIVATE skeleton Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(test_markdown)
