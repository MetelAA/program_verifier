add_library(vfy_semantic
        src/semantic/semantic_analyzer.cpp
        )

target_include_directories(vfy_semantic PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        )

target_link_libraries(vfy_semantic PUBLIC
        vfy_parser
        )

target_compile_features(vfy_semantic PUBLIC cxx_std_20)

add_executable(vfy_semantic_tests tests/test_semantic_analyzer.cpp)
target_link_libraries(vfy_semantic_tests PRIVATE vfy_semantic vfy_parser)