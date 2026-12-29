if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$" OR
   NOT CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
  message(FATAL_ERROR "The native baseline requires GCC or Clang C/C++ compilers")
endif()

set(atlas_firmware "${PROJECT_SOURCE_DIR}/firmware")
set(atlas_source "${atlas_firmware}/src")

function(atlas_add_host_test name)
  cmake_parse_arguments(TEST "OPTIMIZED" "" "SOURCES;SANITIZERS;INCLUDES" ${ARGN})
  if(TEST_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "Unexpected ${name} test arguments: ${TEST_UNPARSED_ARGUMENTS}")
  endif()
  set(target "atlas_test_${name}")
  set(test_source "${atlas_firmware}/tests/${name}_test.cpp")
  add_executable(${target} "${test_source}" ${TEST_SOURCES})
  target_include_directories(${target} PRIVATE "${atlas_source}" ${TEST_INCLUDES})
  # Original recipes assert in all suites; Release must not compile those out.
  target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  if(TEST_OPTIMIZED)
    target_compile_options(${target} PRIVATE -O2)
  endif()
  if(ATLAS_ENABLE_SANITIZERS AND TEST_SANITIZERS)
    list(JOIN TEST_SANITIZERS "," sanitizers)
    target_compile_options(${target} PRIVATE "-fsanitize=${sanitizers}")
    target_link_options(${target} PRIVATE "-fsanitize=${sanitizers}")
    if(TEST_OPTIMIZED)
      target_compile_options(${target} PRIVATE -fno-sanitize-recover=all)
      target_link_options(${target} PRIVATE -fno-sanitize-recover=all)
    endif()
    if(name STREQUAL "modem_clock" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
      target_link_options(${target} PRIVATE -no-pie)
    endif()
  endif()
  add_test(NAME ${name} COMMAND ${target})
  set_tests_properties(${name} PROPERTIES
    LABELS "baseline;native;fixture"
    ENVIRONMENT "UBSAN_OPTIONS=halt_on_error=1;ASAN_OPTIONS=halt_on_error=1"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  set_property(GLOBAL APPEND PROPERTY ATLAS_HOST_TEST_TARGETS ${target})
  set_property(GLOBAL APPEND PROPERTY ATLAS_HOST_TEST_SOURCES "${test_source}")
endfunction()

atlas_add_host_test(shell SOURCES
  "${atlas_source}/messages/sms_pdu.cpp"
  "${atlas_source}/shell/shell.cpp"
  "${atlas_source}/shell/statistics.cpp"
  "${atlas_source}/shell/status.cpp"
  "${atlas_source}/time/time.cpp"
  "${atlas_source}/power/battery.cpp"
  "${atlas_source}/cellular/cellular.cpp"
  "${atlas_source}/cellular/phone_state.cpp")

atlas_add_host_test(storage INCLUDES "${atlas_firmware}/tests/fakes" SOURCES
  "${atlas_source}/platform/nvs_store.cpp")

atlas_add_host_test(power SOURCES
  "${atlas_source}/messages/sms_pdu.cpp"
  "${atlas_source}/shell/shell.cpp"
  "${atlas_source}/power/battery.cpp"
  "${atlas_source}/radio/radio.cpp"
  "${atlas_source}/time/time.cpp"
  "${atlas_source}/cellular/phone_state.cpp")

atlas_add_host_test(settings_contacts SOURCES
  "${atlas_source}/messages/sms_pdu.cpp"
  "${atlas_source}/shell/shell.cpp"
  "${atlas_source}/shell/contact_actions.cpp"
  "${atlas_source}/power/battery.cpp"
  "${atlas_source}/settings/settings.cpp"
  "${atlas_source}/time/time.cpp"
  "${atlas_source}/cellular/phone_state.cpp"
  "${atlas_source}/contacts/contacts.cpp"
  "${atlas_source}/contacts/codec.cpp"
  "${atlas_source}/messages/history.cpp"
  "${atlas_source}/messages/codec.cpp")

atlas_add_host_test(cellular SOURCES "${atlas_source}/cellular/cellular.cpp")

atlas_add_host_test(sms SANITIZERS undefined bounds SOURCES
  "${atlas_source}/messages/history.cpp"
  "${atlas_source}/messages/codec.cpp"
  "${atlas_source}/messages/sms_pdu.cpp"
  "${atlas_source}/messages/sms_service.cpp"
  "${atlas_source}/time/time.cpp"
  "${atlas_source}/shell/shell.cpp"
  "${atlas_source}/cellular/phone_state.cpp")

atlas_add_host_test(input_dispatch SANITIZERS undefined bounds SOURCES
  "${atlas_source}/shell/input_dispatch.cpp")
atlas_add_host_test(log SANITIZERS undefined bounds SOURCES
  "${atlas_source}/diagnostics/log.cpp")
atlas_add_host_test(crash_report SANITIZERS undefined bounds SOURCES
  "${atlas_source}/diagnostics/crash_report.cpp")
atlas_add_host_test(runtime_metrics SOURCES "${atlas_source}/diagnostics/runtime_metrics.cpp")
atlas_add_host_test(render_queue SANITIZERS undefined bounds)
atlas_add_host_test(storage_probe)

atlas_add_host_test(archive_bench OPTIMIZED SANITIZERS undefined bounds SOURCES
  "${atlas_source}/archive/archive.cpp"
  "${atlas_source}/diagnostics/export.cpp"
  "${atlas_source}/cellular/bench_observation.cpp"
  "${atlas_source}/cellular/call_state.cpp"
  "${atlas_source}/cellular/call_codec.cpp"
  "${atlas_source}/cellular/phone_state.cpp"
  "${atlas_source}/cellular/wake_reconciliation.cpp")

atlas_add_host_test(modem_transaction)
atlas_add_host_test(cellular_reconnect)
atlas_add_host_test(modem_clock SANITIZERS address undefined SOURCES
  "${atlas_source}/cellular/modem_clock.cpp")
atlas_add_host_test(power_quiesce)
atlas_add_host_test(suspend)

include("${CMAKE_CURRENT_LIST_DIR}/LittleFS.cmake")
add_library(atlas_test_littlefs STATIC
  "${atlas_littlefs_source}/lfs.c" "${atlas_littlefs_source}/lfs_util.c")
set_target_properties(atlas_test_littlefs PROPERTIES
  C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS OFF)
target_include_directories(atlas_test_littlefs PUBLIC "${atlas_littlefs_source}")
target_compile_options(atlas_test_littlefs PRIVATE -O2 -Wall -Wextra -UNDEBUG)
set_source_files_properties("${atlas_littlefs_source}/lfs.c" PROPERTIES
  COMPILE_DEFINITIONS "LFS_NO_DEBUG;LFS_NO_WARN;LFS_NO_ERROR")
if(ATLAS_ENABLE_SANITIZERS)
  target_compile_options(atlas_test_littlefs PRIVATE
    -fsanitize=undefined,bounds -fno-sanitize-recover=all)
endif()

atlas_add_host_test(record_store OPTIMIZED SANITIZERS undefined bounds SOURCES
  "${atlas_source}/records/store.cpp"
  "${atlas_source}/platforms/common/posix/record_files.cpp"
  "${atlas_source}/records/migration.cpp"
  "${atlas_source}/records/tombstones.cpp"
  "${atlas_source}/contacts/contacts.cpp"
  "${atlas_source}/contacts/codec.cpp"
  "${atlas_source}/messages/history.cpp"
  "${atlas_source}/messages/codec.cpp"
  "${atlas_source}/messages/sms_service.cpp"
  "${atlas_source}/messages/sms_pdu.cpp"
  "${atlas_source}/settings/settings.cpp"
  "${atlas_source}/radio/radio.cpp")
target_link_libraries(atlas_test_record_store PRIVATE atlas_test_littlefs)

# GLOB validates coverage only; all actual build inputs above are explicit.
file(GLOB existing_tests CONFIGURE_DEPENDS "${atlas_firmware}/tests/*_test.cpp")
get_property(declared_tests GLOBAL PROPERTY ATLAS_HOST_TEST_SOURCES)
list(SORT existing_tests)
list(SORT declared_tests)
if(NOT "${existing_tests}" STREQUAL "${declared_tests}")
  message(FATAL_ERROR "Update HostTests.cmake to cover every firmware host test source")
endif()
get_property(test_targets GLOBAL PROPERTY ATLAS_HOST_TEST_TARGETS)
list(LENGTH test_targets test_count)
add_custom_target(atlas_native_tests DEPENDS ${test_targets})
message(STATUS "Jstn OS native baseline: ${test_count} host suites")
