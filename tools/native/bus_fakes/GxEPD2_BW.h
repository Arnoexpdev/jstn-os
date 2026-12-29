#pragma once
#include "SPI.h"
constexpr int GxEPD_BLACK=0,GxEPD_WHITE=1;
struct GxEPD2_310_GDEQ031T10 {
  static constexpr int HEIGHT=320;
  GxEPD2_310_GDEQ031T10(int,int,int,int) {}
  void selectSPI(SPIClass& bus,SPISettings s) { assert(&bus==&SPI && !busfixture::locked);busfixture::log("panel.select",s.hz,s.order,s.mode); }
  void setBusyCallback(void (*fn)(const void*)) { busfixture::busyCallback=fn; }
};
// Records the application/library boundary; it does not emulate vendor internal SPI.begin.
template<class Driver,int Height> struct GxEPD2_BW {
  Driver epd2;
  explicit GxEPD2_BW(Driver d):epd2(d) {}
  void init(unsigned a,bool b,unsigned c,bool d) { assert(!busfixture::locked);busfixture::log("panel.init",a,b,c,d); }
  void setRotation(int n) { busfixture::log("panel.rotation",n); }
  void setTextColor(int n) { busfixture::log("panel.color",n); }
  int width() { return 240; }
  int height() { return Height; }
  void drawCircle(int,int,int,int) {}
  void setCursor(int,int) {}
  void print(const char*) {}
  void print(unsigned) {}
  void fillRect(int,int,int,int,int) {}
  void setTextSize(int) {}
  void setFullWindow() { assert(!busfixture::locked);busfixture::log("panel.full"); }
  void setPartialWindow(int,int,int,int) { assert(!busfixture::locked);busfixture::log("panel.partial"); }
  void firstPage() { assert(!busfixture::locked);busfixture::log("panel.first"); }
  bool nextPage() { assert(!busfixture::locked);if (busfixture::busyCallback) busfixture::busyCallback(nullptr);return false; }
  void powerOff() { assert(!busfixture::locked);busfixture::log("panel.off"); }
  void fillScreen(int) {}
};
