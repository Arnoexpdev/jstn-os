#include "platform/touch.h"
#include <Wire.h>
#include <algorithm>
#include <iostream>

TwoWire Wire;
TouchSerial Serial;
namespace touchfixture {
std::deque<Response> replies;
std::deque<int> endCodes, reading;
std::vector<std::string> trace;
bool lineHigh=true, interruptOnPin=false, interruptOnRequest=false;
size_t written=4;
void (*handler)()=nullptr;
}
using namespace touchfixture;
std::vector<int> info() {
  std::vector<int> data(50);data[0]=0x34;data[1]=0x12;data[2]=data[3]=0xca;
  data[28]=240;data[30]=64;data[31]=1;return data;
}
void setup() { replies.push_back({50,info()});assert(touch::setup() && handler); }
void interrupt() { assert(handler);const auto n=trace.size();handler();assert(trace.size()==n); }
std::vector<int> report(unsigned fingers,unsigned keys=0,int x=12,int y=34,int activity=1) {
  std::vector<int> data(29);data[2]=0xff;data[3]=(keys<<4)|fingers;
  for (unsigned i=0;i<std::min(fingers+keys,5u);++i) {
    data[4+i*5]=x&255;data[5+i*5]=y&255;data[7+i*5]=((x>>8)&15)|((y>>4)&0xf0);data[8+i*5]=activity<<4;
  }
  return data;
}
void checksum(std::vector<int>& data) {
  const unsigned contacts=(data[3]&15)+(data[3]>>4);unsigned sum=0x55;
  for (unsigned i=0;i<std::min(contacts,5u)*5;++i) sum+=data[4+i];
  data[0]=sum&255;data[1]=sum>>8;
}
void enqueue(std::vector<int> data) {
  checksum(data);replies.push_back({9,{data.begin(),data.begin()+9}});
  const unsigned contacts=(data[3]&15)+(data[3]>>4);
  if (contacts>1 && contacts<=5) replies.push_back({(contacts-1)*5,{data.begin()+9,data.begin()+4+contacts*5}});
}
bool read(bool expected) {
  touch::Point point{-7,-9};bool active=true;const bool result=touch::read(point,active);
  trace.push_back("result "+std::to_string(result)+" "+std::to_string(point.x)+" "+std::to_string(point.y)+" "+std::to_string(active));
  assert(result==expected);if (!result) assert(point.x==-7 && point.y==-9 && active);return result;
}
int main(int argc,char** argv) {
  assert(argc==2);const std::string scenario=argv[1];
  if (scenario.find("setup-fail-")==0) {
    const unsigned failure=std::stoul(scenario.substr(11));
    for (unsigned i=0;i<=failure;++i) endCodes.push_back(i==failure?2:0);
    replies.push_back({50,info()});assert(!touch::setup() && !handler);read(false);
  } else if (scenario=="info-errors") {
    replies.push_back({49,info()});assert(!touch::setup() && !handler);
    auto data=info();data[2]=0;replies.push_back({50,data});assert(!touch::setup() && !handler);
    data=info();data[3]=0;replies.push_back({50,data});assert(!touch::setup() && !handler);read(false);
  } else {
    if (scenario=="ignored-write") { endCodes.push_back(2);written=1; }
    setup();
    if (scenario=="ignored-write") { interrupt();enqueue(report(1));read(true); }
    else if (scenario=="coordinates") {
      for (int x : {0,239,240,4095}) for (int y : {0,319,320,4095}) {
        for (int activity : {0,1,2,15}) { interrupt();enqueue(report(1,0,x,y,activity));read(true); }
      }
      interrupt();enqueue(report(0));read(true);
      for (unsigned keys=0;keys<=5;++keys) {
        interrupt();auto data=report(5-keys,keys);enqueue(data);read(true);
      }
      interrupt();auto data=report(3,1,300,400); // Key and first finger invalid; next valid contact wins.
      data[14]=9;data[15]=8;data[17]=0;enqueue(data);read(true);
    } else if (scenario=="malformed") {
      for (unsigned flags=0;flags<256;++flags) if ((flags&15)+(flags>>4)>5) {
        interrupt();auto data=report(0);data[3]=flags;enqueue(data);read(false);
      }
      interrupt();auto data=report(1);checksum(data);data[0]^=1;replies.push_back({9,{data.begin(),data.begin()+9}});read(false);
      interrupt();data=report(1);data[2]=0;enqueue(data);read(false);
    } else if (scenario=="io-errors") {
      interrupt();endCodes.push_back(2);read(false); // Initial register failure: no ACK.
      interrupt();replies.push_back({8,std::vector<int>(8)});read(false);
      interrupt();auto data=report(3);checksum(data);replies.push_back({9,{data.begin(),data.begin()+9}});replies.push_back({9,std::vector<int>(9)});read(false); // Short continuation: ACK.
      interrupt();enqueue(report(1));endCodes={0,2};read(false); // ACK failure.
      interrupt();data=report(1);data[3]=6;enqueue(data);endCodes={0,2};read(false); // Invalid count still attempts ACK.
    } else if (scenario=="irq-lifecycle") {
      read(false);interrupt();enqueue(report(1));read(true);read(false);
      lineHigh=false;enqueue(report(0));read(true);lineHigh=true;
      interruptOnRequest=true;interrupt();enqueue(report(1));read(true);enqueue(report(0));read(true);read(false);
      // Preserve the known pending-clear race: edge during line sample, line HIGH.
      interruptOnPin=true;read(false);enqueue(report(1));read(true);read(false);
      // Edge during a LOW sample is cleared before IO, as before (D09 unchanged).
      lineHigh=false;interruptOnPin=true;enqueue(report(0));read(true);lineHigh=true;read(false);
      // Failed repeated setup retains prior available/attached state.
      endCodes={0,2};assert(!touch::setup());interrupt();enqueue(report(1));read(true);
    } else assert(false);
  }
  for (const auto& line:trace) std::cout<<line<<'\n';
}
