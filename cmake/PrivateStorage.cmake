if(BUILD_TESTING)
  add_executable(atlas_private_storage_check "${PROJECT_SOURCE_DIR}/tools/native/private_storage_test.cpp")
  target_link_libraries(atlas_private_storage_check PRIVATE atlas_linux_blob atlas_legacy_data atlas_record_store)
  target_compile_options(atlas_private_storage_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  if(ATLAS_ENABLE_SANITIZERS)
    foreach(target atlas_linux_files atlas_linux_blob atlas_private_storage_check)
      target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all)
      target_link_options(${target} INTERFACE -fsanitize=address,undefined)
    endforeach()
    target_link_options(atlas_private_storage_check PRIVATE -fsanitize=address,undefined)
  endif()
  add_test(NAME private_storage COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/verify_blob_fixtures.py"
    "$<TARGET_FILE:atlas_private_storage_check>" "${PROJECT_SOURCE_DIR}/tools/native/fixtures/legacy_blobs.json")
  add_dependencies(atlas_native_tests atlas_private_storage_check)
  foreach(fixture record_services files_port)
    add_executable(atlas_private_${fixture} "${PROJECT_SOURCE_DIR}/tools/native/${fixture}_test.cpp")
    target_compile_definitions(atlas_private_${fixture} PRIVATE ATLAS_PRIVATE_FILES)
    target_compile_options(atlas_private_${fixture} PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    target_link_libraries(atlas_private_${fixture} PRIVATE atlas_linux_files)
    add_dependencies(atlas_native_tests atlas_private_${fixture})
  endforeach()
  target_link_libraries(atlas_private_record_services PRIVATE atlas_record_store)
  target_link_libraries(atlas_private_files_port PRIVATE atlas_migration atlas_blob_fixture)
  add_test(NAME private_record_services COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/verify_record_fixture.py"
    "$<TARGET_FILE:atlas_private_record_services>" "${PROJECT_SOURCE_DIR}/tools/native/fixtures/record_services.json" files)
  add_test(NAME private_migration COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/verify_record_files.py"
    "$<TARGET_FILE:atlas_private_files_port>" "${PROJECT_SOURCE_DIR}/tools/native/fixtures/record_files.json")
  set_tests_properties(private_storage private_record_services private_migration PROPERTIES LABELS "native;private-storage"
    ENVIRONMENT "ASAN_OPTIONS=halt_on_error=1;UBSAN_OPTIONS=halt_on_error=1")
endif()
