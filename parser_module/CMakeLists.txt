add_library(vfy_parser
    src/common/token.cpp
    src/parser/parser.cpp
)

target_include_directories(vfy_parser PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(vfy_parser PUBLIC cxx_std_20)

if(BUILD_TESTING)
    add_executable(vfy_parser_tests tests/test_parser.cpp)
    target_link_libraries(vfy_parser_tests PRIVATE vfy_parser)
    add_test(NAME vfy_parser_tests COMMAND vfy_parser_tests)
endif()
