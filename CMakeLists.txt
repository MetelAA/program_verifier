cmake_minimum_required(VERSION 3.16)
project(program_verifier)

set(CMAKE_CXX_STANDARD 20)

include(CTest)

add_subdirectory(parser_module)
add_subdirectory(semantic_module)

add_executable(program_verifier main.cpp)

target_link_libraries(program_verifier
        PRIVATE vfy_parser vfy_semantic
        )