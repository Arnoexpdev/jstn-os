# Board-only contract checks do not make board headers available to pure targets.
add_executable(atlas_board_binding_check
  "${PROJECT_SOURCE_DIR}/tools/native/board_binding_test.cpp")
target_include_directories(atlas_board_binding_check PRIVATE "${PROJECT_SOURCE_DIR}/firmware/src")
target_compile_options(atlas_board_binding_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/board-binding/canonical.cpp" CONTENT
  "#include \"boards/t-deck-pro/board.h\"\nstatic_assert(board::displayWidth == 240 && board::displayHeight == 320, \"Board dimensions changed\");\n")
add_library(atlas_board_header_check OBJECT "${CMAKE_BINARY_DIR}/board-binding/canonical.cpp")
target_include_directories(atlas_board_header_check PRIVATE "${PROJECT_SOURCE_DIR}/firmware/src")
target_compile_options(atlas_board_header_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
if(BUILD_TESTING)
  add_test(NAME board_binding COMMAND atlas_board_binding_check)
  set_tests_properties(board_binding PROPERTIES LABELS "native;board-binding")
  add_dependencies(atlas_native_tests atlas_board_binding_check atlas_board_header_check)
endif()

file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/board-binding/keyboard.cpp" CONTENT [=[
#include "boards/t-deck-pro/keyboard.h"
static_assert(board::KeyboardLayout::rows == 4 && board::KeyboardLayout::columns == 10 && board::KeyboardLayout::address == 0x34, "Keyboard configuration changed");
]=])
target_sources(atlas_board_header_check PRIVATE "${CMAKE_BINARY_DIR}/board-binding/keyboard.cpp")

file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/board-binding/touch.cpp" CONTENT [=[
#include "boards/t-deck-pro/touch.h"
static_assert(board::TouchConfig::address == 0x1a && board::TouchConfig::width == 240 && board::TouchConfig::height == 320, "Touch configuration changed");
]=])
target_sources(atlas_board_header_check PRIVATE "${CMAKE_BINARY_DIR}/board-binding/touch.cpp")
