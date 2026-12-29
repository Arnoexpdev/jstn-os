if(BUILD_TESTING)
  add_executable(atlas_codec_check "${PROJECT_SOURCE_DIR}/tools/native/codec_test.cpp")
  target_link_libraries(atlas_codec_check PRIVATE atlas_record_codecs)
  target_compile_options(atlas_codec_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  add_test(NAME record_codecs COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/verify_record_fixture.py"
    "$<TARGET_FILE:atlas_codec_check>"
    "${PROJECT_SOURCE_DIR}/tools/native/fixtures/record_codecs.json" payloads)
  set_tests_properties(record_codecs PROPERTIES LABELS "native;fixture;record-services")
  add_dependencies(atlas_native_tests atlas_codec_check)
  add_executable(atlas_record_services_check "${PROJECT_SOURCE_DIR}/tools/native/record_services_test.cpp")
  target_link_libraries(atlas_record_services_check PRIVATE atlas_record_store atlas_posix_files)
  target_compile_options(atlas_record_services_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  add_test(NAME record_services COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/verify_record_fixture.py"
    "$<TARGET_FILE:atlas_record_services_check>"
    "${PROJECT_SOURCE_DIR}/tools/native/fixtures/record_services.json" files)
  set_tests_properties(record_services PROPERTIES LABELS "native;fixture;record-services")
  add_dependencies(atlas_native_tests atlas_record_services_check)
endif()
