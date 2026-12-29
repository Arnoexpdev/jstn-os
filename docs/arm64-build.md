# ARM64 development build

The [cross image](../tools/native/arm64/Dockerfile) pairs Debian 12 amd64
GCC 12 for AArch64 with Debian 12 arm64 headers and libraries. This is the
development ABI. Verify it against the selected Raspberry Pi OS Lite base
before staging a Pi image. No device access is needed.

The [toolchain](../cmake/arm64-linux.cmake) selects the Linux AArch64
compilers and restricts CMake packages, libraries and headers to the target
sysroot. Build tools run on the build machine. The compiler also supplies
its own AArch64 runtime and C++ headers. The SDL2 CMake package comes from
the sysroot. Both architectures build the same targets.

## Reproduce

Use the [amd64 preview build](desktop-preview.md) from the same source with
the repository mounted at /src. Set AMD64_BUILD to its absolute CMake build
directory and LITTLEFS to the approved offline LittleFS 2.9.3 source.
Docker build needs package network access and support for both platforms.
The build below uses no network after image creation.

```sh
docker build --platform linux/amd64 -t atlasos-cross:003-31 tools/native/arm64
mkdir -p build/arm64-work
cp "$AMD64_BUILD/compile_commands.json" build/arm64-work/amd64.json
docker run --rm --platform linux/amd64 --network none --user "$(id -u):$(id -g)" \
  -v "$PWD:/src:ro" -v "$PWD/build/arm64-work:/work" -v "$LITTLEFS:/deps:ro" \
  -w /work atlasos-cross:003-31 bash -ec '
    sha256sum -c /src/tools/native/arm64/checksums.txt
    (cd /opt/arm64 && sha256sum --quiet -c /opt/sysroot-files)
    cp /opt/build-packages /opt/target-packages /opt/sysroot-files .
    cmake -S /src -B arm -G Ninja -DCMAKE_TOOLCHAIN_FILE=/src/cmake/arm64-linux.cmake \
      -DATLAS_DESKTOP=ON -DATLAS_LITTLEFS_SOURCE_DIR=/deps -DATLAS_ENABLE_SANITIZERS=OFF
    cmake --build arm -j6
    python3 /src/tools/native/arm64/verify.py arm amd64.json
    file arm/tools/native/desktop/atlas_desktop
    aarch64-linux-gnu-readelf -Whld arm/tools/native/desktop/atlas_desktop >elf.txt
    ninja -C arm -t commands atlas_desktop >link.txt'
```

The [checksums](../tools/native/arm64/checksums.txt) pin both package lists
and the target file manifest. Debian updates can change them. Use the
archived build image for an exact repeat or review package and ABI changes
before updating the hashes. Keep the amd64 and ARM64 build directories separate.

The [verifier](../tools/native/arm64/verify.py) compares target and source
pairs, checks the compiler, sysroot, ELF type and loader, then follows
shared-library dependencies including target library search paths. The
codec test is built for both ABIs. Run the host tests on the matching ABI.
A successful link alone cannot confirm runtime behavior, display support,
physical Pi input or boot.
