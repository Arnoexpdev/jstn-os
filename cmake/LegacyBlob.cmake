# Synthetic backend is selected only by native fixture composition.
# The real ESP adapter remains in PlatformIO and atlas_test_storage's private SDK test.
add_library(atlas_blob_fixture STATIC "${PROJECT_SOURCE_DIR}/tools/native/headless/fixture_storage.cpp")
target_link_libraries(atlas_blob_fixture PRIVATE atlas_blob)
target_compile_options(atlas_blob_fixture PRIVATE -Wall -Wextra -Werror -UNDEBUG)

if(BUILD_TESTING)
  add_executable(atlas_blob_port_check "${PROJECT_SOURCE_DIR}/tools/native/blob_port_test.cpp")
  target_include_directories(atlas_blob_port_check PRIVATE "${PROJECT_SOURCE_DIR}/tools/native")
  target_link_libraries(atlas_blob_port_check PRIVATE atlas_shell atlas_blob_fixture)
  target_compile_options(atlas_blob_port_check PRIVATE -Wall -Wextra -Werror -UNDEBUG)
  add_test(NAME blob_port COMMAND "${Python3_EXECUTABLE}" -B
    "${PROJECT_SOURCE_DIR}/tools/native/verify_blob_fixtures.py"
    "$<TARGET_FILE:atlas_blob_port_check>"
    "${PROJECT_SOURCE_DIR}/tools/native/fixtures/legacy_blobs.json")
  set_tests_properties(blob_port PROPERTIES LABELS "native;fixture;blob-port")
  add_dependencies(atlas_native_tests atlas_blob_port_check)
endif()
