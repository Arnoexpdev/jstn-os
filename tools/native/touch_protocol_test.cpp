#include "drivers/cst66xx/protocol.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <vector>

namespace {
using Report=std::array<uint8_t,29>;
void checksum(Report& r) {
  unsigned sum=0x55, count=(r[3]&15)+(r[3]>>4);
  for (unsigned i=0;i<std::min(count,5u)*5;++i) sum+=r[4+i];
  r[0]=sum&255;r[1]=sum>>8;
}
Report report(unsigned flags=1,unsigned x=12,unsigned y=34,unsigned activity=1) {
  Report r{};r[2]=0xff;r[3]=flags;
  for (unsigned i=0;i<5;++i) {
    r[4+i*5]=x&255;r[5+i*5]=y&255;r[7+i*5]=((x>>8)&15)|((y>>4)&0xf0);r[8+i*5]=activity<<4;
  }
  checksum(r);return r;
}
void invalid(const uint8_t* bytes,size_t size) {
  touch::Point p{-7,-9};bool active=true;
  assert(!cst66xx::decode(bytes,size,240,320,p,active));assert(p.x==-7 && p.y==-9 && active);
}
std::array<uint8_t,50> response{};
size_t cursor=0;
std::vector<uint32_t> addresses;
std::vector<bool> stops;
struct Config { static constexpr uint8_t address=0x1a;static constexpr int width=13,height=35; };
struct Port {
  static void beginTransmission(uint8_t a) { assert(a==0x1a); }
  static void write(const uint8_t* data,size_t size) {
    assert(size==4);uint32_t address=0;for (size_t i=0;i<size;++i) address=(address<<8)|data[i];addresses.push_back(address);
  }
  static uint8_t endTransmission(bool stop) { stops.push_back(stop);return 0; }
  static size_t requestFrom(uint8_t a,size_t count,bool stop) { assert(a==0x1a && stop && cursor+count<=response.size());return count; }
  static int read() { assert(cursor<response.size());return response[cursor++]; }
  static void delay(unsigned ms) { assert(ms==1); }
};
}
int main() {
  const uint8_t known[]={0x93,0,0xff,1,12,34,0,0,0x10};
  touch::Point point{-7,-9};bool active=false;
  assert(cst66xx::decode(known,sizeof(known),240,320,point,active));assert(active && point.x==12 && point.y==34);
  invalid(nullptr,0);invalid(nullptr,29);
  for (size_t size=0;size<sizeof(known);++size) invalid(known,size);
  for (size_t byte=0;byte<sizeof(known);++byte) {
    std::array<uint8_t,sizeof(known)> changed;std::copy(known,known+sizeof(known),changed.begin());changed[byte]^=1;invalid(changed.data(),changed.size());
  }
  const uint8_t empty[]={0x55,0,0xff,0};point={-7,-9};active=true;
  assert(cst66xx::decode(empty,sizeof(empty),240,320,point,active));assert(!active && point.x==-7 && point.y==-9);
  for (unsigned flags=0;flags<256;++flags) {
    auto r=report(flags);const unsigned count=(flags&15)+(flags>>4);
    point={-7,-9};active=true;const bool valid=cst66xx::decode(r.data(),r.size(),240,320,point,active);
    assert(valid==(count<=5));
    if (!valid) assert(point.x==-7 && point.y==-9 && active);
    else { assert(active==bool(flags&15));if (active) assert(point.x==12 && point.y==34);else assert(point.x==-7 && point.y==-9); }
  }
  for (unsigned axis=0;axis<2;++axis) for (unsigned coordinate=0;coordinate<4096;++coordinate) {
    auto r=report(1,axis?12:coordinate,axis?coordinate:34);
    point={-7,-9};active=true;assert(cst66xx::decode(r.data(),r.size(),240,320,point,active));
    const bool expected=coordinate<(axis?320u:240u);assert(active==expected);
    if (expected) assert(point.x==static_cast<int>(axis?12:coordinate) && point.y==static_cast<int>(axis?coordinate:34));
    else assert(point.x==-7 && point.y==-9);
  }
  for (unsigned activity=0;activity<16;++activity) {
    auto r=report(1,12,34,activity);assert(cst66xx::decode(r.data(),r.size(),240,320,point,active));assert(active==bool(activity));
  }
  auto multi=report(0x13,300,400); // Key, invalid finger, inactive finger, valid finger.
  multi[18]=0;multi[19]=9;multi[20]=8;multi[22]=0;checksum(multi);point={-7,-9};
  assert(cst66xx::decode(multi.data(),multi.size(),240,320,point,active));assert(active && point.x==9 && point.y==8);
  using Protocol=cst66xx::Protocol<Port,Config>;
  response[2]=response[3]=0xca;uint8_t info[50];assert(Protocol::initialize(info));assert(cursor==50);
  assert(addresses==std::vector<uint32_t>({0xd0000400,0xd0000400,0xd0000000,0xd0000c00,0xd0000100,0xd0030000}));
  assert(stops==std::vector<bool>({true,true,true,true,true,false}));
  auto r=report();std::copy(r.begin(),r.end(),response.begin());cursor=0;addresses.clear();stops.clear();
  assert(Protocol::read(point,active) && active && point.x==12 && point.y==34);
  assert(cursor==9 && addresses==std::vector<uint32_t>({0xd0070000,0xd00002ab}) && stops==std::vector<bool>({false,true}));
  r=report(1,13,34);std::copy(r.begin(),r.end(),response.begin());cursor=0;point={-7,-9};
  assert(Protocol::read(point,active) && !active && point.x==-7 && point.y==-9); // Configured bounds, not literal 240x320.
}
