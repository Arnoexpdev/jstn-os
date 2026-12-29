if(BUILD_TESTING)
  add_executable(atlas_files_port_check "${PROJECT_SOURCE_DIR}/tools/native/files_port_test.cpp")
  target_include_directories(atlas_files_port_check PRIVATE "${PROJECT_SOURCE_DIR}/tools/native")
  target_link_libraries(atlas_files_port_check PRIVATE atlas_migration atlas_posix_files atlas_blob_fixture)
  target_compile_options(atlas_files_port_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  add_test(NAME files_port COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/verify_record_files.py"
    "$<TARGET_FILE:atlas_files_port_check>"
    "${PROJECT_SOURCE_DIR}/tools/native/fixtures/record_files.json")
  set_tests_properties(files_port PROPERTIES LABELS "native;fixture;files-port")
  add_dependencies(atlas_native_tests atlas_files_port_check)

  # Temporary 003-14 seam: compile the real main.cpp initializer with fake SDK
  # and private filesystem bindings, rather than maintain copied orchestration.
  set(boot_fixture "${CMAKE_BINARY_DIR}/storage-boot/boot_binding.inc")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/firmware/src/main.cpp"
    "${PROJECT_SOURCE_DIR}/tools/native/extract_storage_boot.py")
  execute_process(COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/extract_storage_boot.py"
    "${PROJECT_SOURCE_DIR}/firmware/src/main.cpp" "${boot_fixture}"
    RESULT_VARIABLE boot_result)
  if(NOT boot_result EQUAL 0)
    message(FATAL_ERROR "Review the storage boot fixture seam")
  endif()
  add_executable(atlas_mount_check
    "${PROJECT_SOURCE_DIR}/tools/native/mount_boot_test.cpp"
    "${PROJECT_SOURCE_DIR}/firmware/src/platform/record_mount.cpp")
  target_include_directories(atlas_mount_check PRIVATE
    "${PROJECT_SOURCE_DIR}/tools/native/mount_fakes"
    "${PROJECT_SOURCE_DIR}/tools/native"
    "${CMAKE_BINARY_DIR}/storage-boot")
  target_compile_definitions(atlas_mount_check PRIVATE ATLAS_LITTLEFS_PRODUCTION)
  target_compile_options(atlas_mount_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  target_link_libraries(atlas_mount_check PRIVATE atlas_migration atlas_posix_files atlas_blob_fixture)
  foreach(mode mount boot)
    add_test(NAME storage_${mode} COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tools/native/verify_storage_boot.py"
      "$<TARGET_FILE:atlas_mount_check>"
      "${PROJECT_SOURCE_DIR}/tools/native/fixtures/storage_boot.json" ${mode})
    set_tests_properties(storage_${mode} PROPERTIES LABELS "native;fixture;storage-mount")
  endforeach()
  add_dependencies(atlas_native_tests atlas_mount_check)
endif()
