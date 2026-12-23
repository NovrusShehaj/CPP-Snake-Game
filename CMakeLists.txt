cmake_minimum_required(VERSION 3.21)

# CPP-Snake-Game: consumes GameEngine as an installed CMake package.
#
# Dependency resolution (docs/ENGINE.md explains both modes):
#   1. CMAKE_PREFIX_PATH pointing at an engine install (the .engine-stage
#      folder produced by scripts/build.ps1 / scripts/build_engine.ps1, or any
#      staging dir).
#   2. GameEngine_DIR pointing directly at an engine install.
#
# Engine dependencies (Threads, OpenGL, glfw3) are resolved by the exported
# GameEngine package through its own config, so this file only needs the
# engine package itself.
project(CPPSnakeGame VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Always append the local stage directory to the search path (vcpkg and user
# prefixes may already define CMAKE_PREFIX_PATH; earlier entries win, so an
# externally supplied prefix still takes priority).
list(APPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/.engine-stage")

find_package(GameEngine 0.1 REQUIRED)

option(SNAKE_BUILD_TESTS "Build the headless simulation unit tests" ON)

function(snake_enable_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

add_executable(snake
  src/main.cpp
  src/Cli.cpp
  src/EngineGame.cpp
  src/SnakeSim.cpp
)

target_include_directories(snake PRIVATE include)
target_link_libraries(snake PRIVATE GameEngine::Engine)
snake_enable_warnings(snake)

if(SNAKE_BUILD_TESTS)
  # The simulation model is engine-free by design, so its tests link nothing
  # but the model and run headlessly in CI.
  add_executable(snake-tests tests/snake_tests.cpp src/SnakeSim.cpp src/Cli.cpp)
  target_include_directories(snake-tests PRIVATE include)
  snake_enable_warnings(snake-tests)
  enable_testing()
  add_test(NAME simulation-model COMMAND snake-tests)
endif()
