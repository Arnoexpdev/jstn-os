# Test-only dependency; never used by the PlatformIO build.
set(ATLAS_LITTLEFS_SOURCE_DIR "" CACHE PATH "Offline LittleFS v2.9.3 source directory")

if(ATLAS_LITTLEFS_SOURCE_DIR)
  get_filename_component(atlas_littlefs_source "${ATLAS_LITTLEFS_SOURCE_DIR}"
    REALPATH BASE_DIR "${PROJECT_SOURCE_DIR}")
else()
  include(FetchContent)
  if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
  endif()
  FetchContent_Declare(atlas_littlefs
    URL https://codeload.github.com/littlefs-project/littlefs/tar.gz/refs/tags/v2.9.3
    URL_HASH SHA256=9cf2e7db673ea27d967a54cdafe8f55a7ffe27c63a2070ff7424fadd559cad67
    TLS_VERIFY TRUE
    # Populate sources only, without running an upstream CMake project.
    SOURCE_SUBDIR atlas-tests)
  FetchContent_MakeAvailable(atlas_littlefs)
  set(atlas_littlefs_source "${atlas_littlefs_SOURCE_DIR}")
endif()

# Validate offline paths and FetchContent overrides as well as downloads.
set(atlas_littlefs_files lfs.c lfs.h lfs_util.c lfs_util.h LICENSE.md)
set(atlas_littlefs_hashes
  4a221443c1936be4d41d8f400cd2fd055695196acadef35fcb227eb7e90f6db5
  37cefbc6983f19ada481bda913199d917cbb8c82d53a43dca369d62f669c64e6
  f2fbde533670560434bd9f5a547174cc7c5a4670a02c47b4bd85180dced8b2ec
  03e912a6e9894c9d10c61f5da22b89ebe0bb778af67972d7b67a5f160731bf72
  0cb4ff1daf5fdc1359c6a6ee3116092f08fc100c9d58b1b77ab17bfd801f856d)
foreach(index RANGE 0 4)
  list(GET atlas_littlefs_files ${index} name)
  list(GET atlas_littlefs_hashes ${index} expected)
  if(NOT EXISTS "${atlas_littlefs_source}/${name}")
    message(FATAL_ERROR "LittleFS v2.9.3 is missing ${name}: ${atlas_littlefs_source}")
  endif()
  file(SHA256 "${atlas_littlefs_source}/${name}" actual)
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "LittleFS v2.9.3 SHA-256 mismatch: ${name}")
  endif()
endforeach()
message(STATUS "Verified LittleFS v2.9.3: ${atlas_littlefs_source}")
