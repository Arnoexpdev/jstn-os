#include "platform/board.h"
#include "platform/storage_probe.h"
#include "platform/display.h"
#include <SPI.h>
#include <iostream>
namespace {
constexpr uint8_t kNoDrive=0xff;
constexpr uint32_t kCardHz=2000000;
uint8_t drive=kNoDrive;
uint32_t sectors=0;
uint8_t buffer[512]{};
storage_probe::ReadBurst burst;
#ifdef ATLAS_SD_WRITE_FIXTURE
bool fatAttempted=false;
#endif
void reportHeap() { busfixture::log("heap"); }
uint8_t sdcard_init(int cs,SPIClass* spi,uint32_t hz) { assert(spi==&SPI && !busfixture::locked);busfixture::log("sdk.init",cs,hz);return busfixture::driveResult; }
int ff_sd_initialize(uint8_t d) { SPI.beginTransaction(SPISettings(kCardHz,MSBFIRST,SPI_MODE0));busfixture::log("sdk.initialize",d);SPI.endTransaction();return busfixture::sdkOk?0:1; }
uint32_t sdcard_num_sectors(uint8_t d) { busfixture::log("sdk.sectors",d);return 100; }
int sdcard_uninit(uint8_t d) { assert(busfixture::locked);busfixture::log("sdk.uninit",d);return 0; }
bool sd_read_raw(uint8_t d,uint8_t*,uint32_t sector) { SPI.beginTransaction(SPISettings(kCardHz,MSBFIRST,SPI_MODE0));busfixture::log("sdk.read",d,sector);SPI.endTransaction();return busfixture::rawOk; }
#ifdef ATLAS_SD_WRITE_FIXTURE
void sdcard_unmount(uint8_t d) { assert(!busfixture::locked);busfixture::log("sdk.unmount",d); }
namespace sd_fixture {void detach() { assert(!busfixture::locked);busfixture::log("sdk.detach"); }}
#endif
#include "bus-storage.inc"
}
int main() {
  busfixture::thread=2;display::setup();
  bool full=true;display::beginFrame(full,0).nextPage();display::finishFrame();
  busfixture::thread=1;
  releaseCard();inspectIdleResponse(100000);busfixture::replyAt=busfixture::transfers+17;inspectIdleResponse(400000);
  initCard();burst.start(2);readSector();busfixture::rawOk=false;readSector();
  initCard();
#ifdef ATLAS_SD_WRITE_FIXTURE
  fatAttempted=true;
#endif
  releaseCard();busfixture::driveResult=0xff;initCard();busfixture::driveResult=1;busfixture::sdkOk=false;initCard();
  assert(!busfixture::locked);for (const auto& line:busfixture::trace) std::cout<<line<<'\n';
}
