# The actual ESP wrapper is compiled with fake vendor/Arduino headers only here.
if(BUILD_TESTING)
  add_executable(atlas_keyboard_adapter_check
    "${PROJECT_SOURCE_DIR}/tools/native/keyboard_adapter_test.cpp"
    "${PROJECT_SOURCE_DIR}/firmware/src/platform/keyboard.cpp")
  target_link_libraries(atlas_keyboard_adapter_check PRIVATE atlas_tca8418)
  target_include_directories(atlas_keyboard_adapter_check PRIVATE "${PROJECT_SOURCE_DIR}/tools/native/keyboard_fakes")
  target_compile_options(atlas_keyboard_adapter_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  if(ATLAS_ENABLE_SANITIZERS)
    target_compile_options(atlas_keyboard_adapter_check PRIVATE -fsanitize=undefined,bounds -fno-sanitize-recover=all)
    target_link_options(atlas_keyboard_adapter_check PRIVATE -fsanitize=undefined,bounds -fno-sanitize-recover=all)
  endif()
  add_executable(atlas_keyboard_protocol_check "${PROJECT_SOURCE_DIR}/tools/native/keyboard_protocol_test.cpp")
  target_link_libraries(atlas_keyboard_protocol_check PRIVATE atlas_tca8418)
  target_compile_options(atlas_keyboard_protocol_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  if(ATLAS_ENABLE_SANITIZERS)
    target_compile_options(atlas_keyboard_protocol_check PRIVATE -fsanitize=undefined,bounds -fno-sanitize-recover=all)
    target_link_options(atlas_keyboard_protocol_check PRIVATE -fsanitize=undefined,bounds -fno-sanitize-recover=all)
  endif()
  add_test(NAME keyboard_protocol COMMAND atlas_keyboard_protocol_check)
  add_test(NAME keyboard_recovery COMMAND atlas_keyboard_adapter_check recovery)
  add_test(NAME keyboard_adapter COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/verify_keyboard.py"
    "$<TARGET_FILE:atlas_keyboard_adapter_check>" "${PROJECT_SOURCE_DIR}/tools/native/fixtures/keyboard.json")
  set_tests_properties(keyboard_adapter keyboard_protocol keyboard_recovery PROPERTIES LABELS "native;keyboard;fixture" ENVIRONMENT "UBSAN_OPTIONS=halt_on_error=1")
  add_dependencies(atlas_native_tests atlas_keyboard_adapter_check atlas_keyboard_protocol_check)
endif()
