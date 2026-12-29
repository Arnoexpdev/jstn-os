# Incremental test-only shell/service fixture; not the future shared OS runtime.
add_executable(atlas_shell_harness "${PROJECT_SOURCE_DIR}/tools/native/headless/main.cpp")
target_link_libraries(atlas_shell_harness PRIVATE atlas_shell atlas_input atlas_blob_fixture)
target_compile_options(atlas_shell_harness PRIVATE -Wall -Wextra -Werror -UNDEBUG)

if(BUILD_TESTING)
  foreach(app notes conversations gadget gadget_geometry gadget_console)
    add_executable(atlas_${app}_test tools/native/${app}_test.cpp)
    target_link_libraries(atlas_${app}_test PRIVATE atlas_shell atlas_blob_fixture)
    target_compile_options(atlas_${app}_test PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    if(ATLAS_ENABLE_SANITIZERS)
      target_compile_options(atlas_${app}_test PRIVATE -fsanitize=address,undefined,bounds -fno-sanitize-recover=all)
      target_link_options(atlas_${app}_test PRIVATE -fsanitize=address,undefined,bounds)
    endif()
    add_test(NAME ${app} COMMAND atlas_${app}_test)
    add_dependencies(atlas_native_tests atlas_${app}_test)
  endforeach()

  target_compile_definitions(atlas_gadget_console_test PRIVATE ATLAS_USB_GADGET)
  target_include_directories(atlas_gadget_console_test PRIVATE "${PROJECT_SOURCE_DIR}/tools/native/gadget_fakes")

  foreach(scenario routes contacts input completion frames clock)
    add_test(NAME shell_harness_${scenario} COMMAND atlas_shell_harness
      "${PROJECT_SOURCE_DIR}/tools/native/headless/scenarios/${scenario}.atlas")
    set_tests_properties(shell_harness_${scenario} PROPERTIES LABELS "native;fixture;shell-harness")
  endforeach()
  add_test(NAME shell_harness_replay COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/headless/verify_replay.py"
    "$<TARGET_FILE:atlas_shell_harness>"
    "${PROJECT_SOURCE_DIR}/tools/native/headless/scenarios")
  set_tests_properties(shell_harness_replay PROPERTIES LABELS "native;fixture;shell-harness")
  add_dependencies(atlas_native_tests atlas_shell_harness)
endif()
