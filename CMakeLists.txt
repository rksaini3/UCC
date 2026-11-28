cmake_minimum_required(VERSION 3.16)
project(UniversalCudaCompiler VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(UCC_BUILD_TESTS "Build unit tests" ON)
option(UCC_ENABLE_WARNINGS "Enable strict warnings" ON)

find_package(OpenMP QUIET)

add_library(ucc_core
  src/lexer.cpp
  src/parser.cpp
  src/ast.cpp
  src/semantic.cpp
  src/codegen_cuda.cpp
  src/codegen_hip.cpp
  src/codegen_cpu.cpp
  src/codegen_common.cpp
  src/backend.cpp
  src/tokens.cpp
)
target_include_directories(ucc_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(ucc_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

if(UCC_ENABLE_WARNINGS)
  if(MSVC)
    target_compile_options(ucc_core PRIVATE /W4)
  else()
    target_compile_options(ucc_core PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endif()

add_executable(ucc src/main.cpp)
target_link_libraries(ucc PRIVATE ucc_core)

if(OpenMP_CXX_FOUND)
  target_link_libraries(ucc PRIVATE OpenMP::OpenMP_CXX)
  message(STATUS "OpenMP found: CPU backend will use parallel loops")
endif()

if(UCC_BUILD_TESTS)
  enable_testing()
  add_executable(ucc_tests tests/test_main.cpp tests/test_lexer.cpp tests/test_parser.cpp tests/test_codegen.cpp)
  target_include_directories(ucc_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(ucc_tests PRIVATE ucc_core)
  add_test(NAME ucc_tests COMMAND ucc_tests)
endif()

install(TARGETS ucc RUNTIME DESTINATION bin)