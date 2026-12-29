# Third-party notices and distribution review

The [root license](LICENSE) covers original Atlas OS work under GPLv3 only.
Keep the following third-party notices with the material they cover.
The repository includes source and test assets. Firmware, SDK archives,
operating system images and map databases are separate distribution decisions.

## Material in this repository

| Material | Origin and terms |
| --- | --- |
| [Classic font](tools/native/raster/font.inc) | The 1,280 glyph bytes match [Adafruit GFX 1.11.10](https://github.com/adafruit/Adafruit-GFX-Library/blob/1.11.10/glcdfont.c). The array was reformatted for the native renderer. Keep the [BSD two-clause notice](tools/native/raster/Adafruit-LICENSE.txt) with the source and reproduce it in the materials for binaries using this font. |
| [T-Deck Pro board definition](firmware/boards/atlasos-t-deck-pro.json) | Based on the [LilyGO reference manifest](https://github.com/Xinyuan-LilyGO/T-Deck-Pro/blob/02b3e82a64926a1d9f907f3b5538a40d1e48795c/boards/T-Deck-Pro.json). Atlas OS selects Arduino, adjusts the board identity and flags, and leaves memory selection to individual profiles. The [upstream MIT notice](firmware/boards/LICENSE.txt) retains the copyright line as published in [LICENSE.txt](https://github.com/Xinyuan-LilyGO/T-Deck-Pro/blob/02b3e82a64926a1d9f907f3b5538a40d1e48795c/LICENSE.txt). |

The [reference frames](docs/presentation.md#logical-host-framebuffer) contain
rendered test screens. The [power artwork](assets/power/) is the editable
input for [the row encoder](tools/native/power_art.py). Preserve those inputs
when sharing a modified version.

## External build inputs

The [firmware profiles](firmware/products/t-deck-pro/profiles.ini) and
[native build](CMakeLists.txt) select dependencies. The following table
identifies direct inputs and selected SDK components for the reviewed builds.
Always check the individual source headers and the actual versions you ship.

| Component | Reviewed terms and use |
| --- | --- |
| [GxEPD2 1.5.5](https://github.com/ZinggJM/GxEPD2/blob/1.5.5/LICENSE) | GPLv3 display library. Retain its license and include the matching source when distributing a covered firmware build. |
| [Adafruit BusIO 1.17.4](https://github.com/adafruit/Adafruit_BusIO/blob/1.17.4/LICENSE), [GFX 1.11.10](https://github.com/adafruit/Adafruit-GFX-Library/blob/1.11.10/license.txt), [TCA8418 1.0.2](https://github.com/adafruit/Adafruit_TCA8418/blob/1.0.2/license.txt) | MIT, BSD two-clause and BSD three-clause respectively. Retain the associated copyright, conditions and disclaimers. |
| [Adafruit SH110X 2.1.15](https://github.com/adafruit/Adafruit_SH110X/blob/2.1.15/license.txt) | BSD three-clause. Installed through the TCA8418 dependency list. No SH110X archive contributed sections in the reviewed firmware link maps. |
| [Arduino-ESP32 2.0.14](https://github.com/espressif/arduino-esp32/tree/2.0.14) | PlatformIO Espressif 32 6.5.0 resolved framework package 3.20014.231204. Its package declares LGPL-2.1-or-later. Check file-level terms including Apache-2.0 for [SD](https://github.com/espressif/arduino-esp32/blob/2.0.14/libraries/SD/src/sd_diskio.cpp) and USB HID. Account for library modification and relinking rights. |
| [ESP-IDF 4.4.6](https://github.com/espressif/esp-idf/tree/v4.4.6) | The SDK has multiple licenses. The reviewed headers include cJSON 1.7.15 (MIT) and Mbed TLS 2.28.4 (Apache-2.0). Check all linked components, compiler runtimes and supplied boot images. See the radio review below. |
| [LittleFS 2.9.3](https://github.com/littlefs-project/littlefs/blob/v2.9.3/LICENSE.md) | BSD three-clause. [CMake](cmake/LittleFS.cmake) pins the native test sources and license. The device uses its SDK build of LittleFS. |
| [cJSON 1.7.15](https://github.com/DaveGamble/cJSON/blob/v1.7.15/LICENSE) | MIT. The optional [host Chat tests](docs/native-tests.md#chat-and-internet) fetch a separate copy. |
| [SDL2](https://wiki.libsdl.org/SDL2/FAQLicensing) | zlib license. Used by the optional desktop preview and Pi runtime. |

PlatformIO, CMake, pySerial, Osmium and Python package dependencies are
installed separately. Inventory them and their own dependencies if supplying
a development environment, container or tool bundle.

## Distributing builds

### T-Deck Pro firmware

**Hold binary releases pending review.** The application links precompiled
Espressif radio code. The [ESP-IDF submodules](https://github.com/espressif/esp-idf/blob/v4.4.6/.gitmodules)
below carry Apache-2.0 license texts. The ESP32-S3 archives matched the Git
blobs at these revisions. The radio repositories supply compiled archives.
The review did not locate the preferred source for modifying them.

| Input | Archive evidence from 20 firmware link maps |
| --- | --- |
| [Wi-Fi stack](https://github.com/espressif/esp32-wifi-lib/tree/a9f72f895dd74bb763f1ff9146203ff57846ab5d) | `libcoexist.a` contributed sections in all 20 profiles. `libnet80211.a` and `libpp.a` appeared in 16. |
| [Bluetooth controller](https://github.com/espressif/esp32c3-bt-lib/tree/0cfac1b21ebc995e8e9aa040ab1ab29deee4f580) | `libbtdm_app.a` contributed sections in 16 profiles. |
| [Radio PHY](https://github.com/espressif/esp-phy-lib/tree/32583f98f229ab9b3c48aa3a10f954fcdddfe4d1) | `libphy.a` contributed sections in 17 profiles and `libbtbb.a` in 16. |

The review counted nonempty sections with allocated addresses in the linker
output, excluding discarded sections. GxEPD2 contributed code to 19 profiles,
including Maps. Even a build with wireless features disabled can include
radio code. Repeat this check against the exact link map for each release.

Permission to redistribute an archive and the obligation to supply
corresponding source are separate questions. Under [GPLv3 sections 1 and 6](LICENSE),
determine whether each linked component is covered or qualifies for an
exclusion such as a System Library. No such exclusion or additional linking
permission has been established here. Before shipping, document a valid basis,
obtain the necessary source or permissions from the relevant rights holders,
or replace the affected components. Review the result with qualified counsel
if the status is uncertain.

For each binary distribution, also check the following.

1. Record the source revision, board profile, linker map, exact dependency
   versions and modifications. Supply the complete corresponding source,
   including scripts needed to build and install it, through a method allowed
   by GPLv3 section 6. For a download, provide equivalent access alongside
   the binary at no additional charge.
2. Include license texts, copyright and warranty notices and applicable
   upstream NOTICE files. Mark modified files and dates. The
   [SD build script](firmware/scripts/storage_probe_sd.py) changes the
   SPI ACMD41 argument in a generated SDK source file. Keep the upstream
   header, the modification notice and the script.
3. For a covered User Product, determine whether the recipient also needs
   installation information to install and run modified versions. Verify this
   on the exact device and boot configuration before supplying hardware.

### Raspberry Pi images

The [image tooling](products/pi3b-plus/README.md) uses a separate Raspberry Pi
OS base. The [runtime lock](products/pi3b-plus/runtime.lock.json) identifies
78 inputs, including the executable, SDL2, Mesa and graphics libraries.
The [bundler](products/pi3b-plus/bundle.py) checks files by digest and copies
libraries without collecting a complete set of license notices or corresponding
source. Hold image redistribution until the base image, kernel, boot firmware,
overlays and added libraries have each been checked. Include the relevant
package notices, source and installation information with the release.
The [Linux kernel’s own license](https://docs.kernel.org/process/license-rules.html)
continues to apply to the kernel.

## OpenStreetMap data

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright),
licensed under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
The [area builder](tools/maps/build.py) transforms a separately obtained
extract into a routable database. The repository includes no real map package.

For public use, retain the [attribution](https://osmfoundation.org/wiki/Licence/Attribution_Guidelines)
and license information. Record the source and date. If sharing a derivative
database, meet ODbL share-alike and access obligations, including providing
the applicable database or the changes needed to recreate it. The maps
license is separate from the license of the rendering code.
