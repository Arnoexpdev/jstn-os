if(BUILD_TESTING)
  set(bus_generated "${CMAKE_BINARY_DIR}/bus-fixtures")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/tools/native/extract_bus_fixtures.py"
    "${PROJECT_SOURCE_DIR}/firmware/src/main.cpp"
    "${PROJECT_SOURCE_DIR}/firmware/src/os/runtime.h"
    "${PROJECT_SOURCE_DIR}/firmware/src/input_probe.cpp"
    "${PROJECT_SOURCE_DIR}/firmware/src/cellular_probe.cpp"
    "${PROJECT_SOURCE_DIR}/firmware/src/storage_probe.cpp")
  execute_process(COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/extract_bus_fixtures.py" "${PROJECT_SOURCE_DIR}" "${bus_generated}"
    RESULT_VARIABLE bus_result)
  if(NOT bus_result EQUAL 0)
    message(FATAL_ERROR "Review the actual bus fixture seams")
  endif()
  foreach(scenario startup power storage fixture)
    if(scenario STREQUAL "startup")
      set(sources tools/native/bus_startup_test.cpp firmware/src/platform/display.cpp)
    elseif(scenario STREQUAL "power")
      set(sources tools/native/bus_power_test.cpp firmware/src/platform/power_board.cpp)
    else()
      set(sources tools/native/bus_storage_test.cpp firmware/src/platform/display.cpp)
    endif()
    list(TRANSFORM sources PREPEND "${PROJECT_SOURCE_DIR}/")
    add_executable(atlas_bus_${scenario}_check ${sources} "${PROJECT_SOURCE_DIR}/tools/native/bus_fixture.cpp")
    target_link_libraries(atlas_bus_${scenario}_check PRIVATE atlas_domain atlas_storage_probe)
    target_include_directories(atlas_bus_${scenario}_check PRIVATE
      "${PROJECT_SOURCE_DIR}/tools/native/bus_fakes" "${bus_generated}")
    if(scenario STREQUAL "fixture")
      target_compile_definitions(atlas_bus_${scenario}_check PRIVATE ATLAS_SD_WRITE_FIXTURE)
    endif()
    target_compile_options(atlas_bus_${scenario}_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    if(ATLAS_ENABLE_SANITIZERS)
      target_compile_options(atlas_bus_${scenario}_check PRIVATE -fsanitize=address,undefined,bounds -fno-sanitize-recover=all)
      target_link_options(atlas_bus_${scenario}_check PRIVATE -fsanitize=address,undefined,bounds -fno-sanitize-recover=all)
    endif()
    add_test(NAME bus_${scenario} COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tools/native/verify_bus.py" "$<TARGET_FILE:atlas_bus_${scenario}_check>"
      "${PROJECT_SOURCE_DIR}/tools/native/fixtures/buses.json" ${scenario})
    set_tests_properties(bus_${scenario} PROPERTIES LABELS "native;bus;fixture"
      ENVIRONMENT "ASAN_OPTIONS=halt_on_error=1;UBSAN_OPTIONS=halt_on_error=1")
    add_dependencies(atlas_native_tests atlas_bus_${scenario}_check)
  endforeach()
  add_test(NAME power_stuck_irq COMMAND atlas_bus_power_check sleep)
  add_executable(atlas_bus_lease_check "${PROJECT_SOURCE_DIR}/tools/native/bus_lease_test.cpp")
  target_link_libraries(atlas_bus_lease_check PRIVATE atlas_spi_lease)
  target_compile_options(atlas_bus_lease_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  if(ATLAS_ENABLE_SANITIZERS)
    target_compile_options(atlas_bus_lease_check PRIVATE -fsanitize=address,undefined,bounds -fno-sanitize-recover=all)
    target_link_options(atlas_bus_lease_check PRIVATE -fsanitize=address,undefined,bounds -fno-sanitize-recover=all)
  endif()
  add_test(NAME bus_lease COMMAND atlas_bus_lease_check)
  set_tests_properties(bus_lease PROPERTIES LABELS "native;bus;fixture")
  add_dependencies(atlas_native_tests atlas_bus_lease_check)
endif()
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/board-binding/buses.cpp" CONTENT [=[
#include "boards/t-deck-pro/buses.h"
static_assert(board::I2cConfig::timeoutMs == 25 && board::I2cConfig::fuelGaugeAddress == 0x55 && board::I2cConfig::chargerAddress == 0x6b, "I2C config changed");
static_assert(board::SpiConfig::panelClockHz == 2000000 && board::SpiConfig::cardClockHz == 2000000, "SPI clocks changed");
]=])
target_sources(atlas_board_header_check PRIVATE "${CMAKE_BINARY_DIR}/board-binding/buses.cpp")

if(BUILD_TESTING)
  add_executable(atlas_device_check tools/native/devices_test.cpp firmware/src/platform/radio_board.cpp)
  target_include_directories(atlas_device_check PRIVATE tools/native/radio_fakes)
  target_link_libraries(atlas_device_check PRIVATE atlas_domain)
  target_compile_options(atlas_device_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  add_test(NAME gauge_radio COMMAND atlas_device_check)
  add_dependencies(atlas_native_tests atlas_device_check)
endif()

if(BUILD_TESTING)
  add_executable(atlas_power_check tools/native/power_coordinator_test.cpp)
  target_link_libraries(atlas_power_check PRIVATE atlas_shell)
  target_compile_definitions(atlas_power_check PRIVATE ATLAS_STANDBY_TRIAL)
  target_compile_options(atlas_power_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  add_test(NAME power_coordinator COMMAND atlas_power_check)
  add_dependencies(atlas_native_tests atlas_power_check)
endif()
