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
project(CPPSnakeGame VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Always append the local stage directory to the search path (vcpkg and user
# prefixes may already define CMAKE_PREFIX_PATH; earlier entries win, so an
# externally supplied prefix still takes priority).
list(APPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/.engine-stage")

find_package(GameEngine 0.1 REQUIRED)

option(SNAKE_BUILD_TESTS "Build the headless unit tests" ON)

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
  src/GameSession.cpp
  src/EngineGame.cpp
  src/SnakeSim.cpp
)

target_include_directories(snake PRIVATE include)
target_link_libraries(snake PRIVATE GameEngine::Engine)
snake_enable_warnings(snake)

# Copy sound effects next to the executable. AssetManager::ResolveRoot finds
# them via ENGINE_ASSET_ROOT, ./assets, or the executable's own assets/ folder.
add_custom_command(TARGET snake POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    "$<TARGET_FILE_DIR:snake>/assets"
  COMMENT "Copying assets next to snake"
)

if(SNAKE_BUILD_TESTS)
  # The rules model, CLI parser, and simulation are engine-free by design, so
  # the tests link nothing engine-related and run headlessly in CI.
  add_executable(snake-tests tests/snake_tests.cpp src/SnakeSim.cpp src/GameSession.cpp src/Cli.cpp)
  target_include_directories(snake-tests PRIVATE include)
  # Test-only hooks (e.g. GameSession::ShowWinForTesting) exist only here; the
  # production game target never sees them.
  target_compile_definitions(snake-tests PRIVATE SNAKE_TEST_HOOKS=1)
  snake_enable_warnings(snake-tests)
  enable_testing()
  add_test(NAME snake-tests COMMAND snake-tests)

  # Compile the same parser without hooks too, as the shipped target does.
  add_executable(snake-cli-tests tests/production_cli_tests.cpp src/Cli.cpp)
  target_include_directories(snake-cli-tests PRIVATE include)
  snake_enable_warnings(snake-cli-tests)
  add_test(NAME snake-cli-tests COMMAND snake-cli-tests)
  # Exercise the actual production entry point without starting the engine.
  add_test(NAME snake-cli-entry
    COMMAND ${CMAKE_COMMAND} "-DSNAKE_EXECUTABLE=$<TARGET_FILE:snake>"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/production_cli_entry.cmake")
endif()
