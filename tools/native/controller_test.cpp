#include "cellular/controller.h"
#include "headless/fixture_storage.h"
#include <cassert>
#include <string>

namespace {
using cellular::VoiceEvent;
uint32_t now;
std::string rx, tx;
cellular::ModemClock utc{};
unsigned resets;
VoiceEvent observed;
std::string peer;
bool powered;
const cellular::ModemPort stream{
    [] { powered = true; }, [] { powered = false; }, [](bool) {},
    [] { return int(rx.size()); },
    [] { int c = rx.front(); rx.erase(0,1); return c; },
    [](const char* text, uint8_t end) { tx += text; tx += char(end); },
    [] { return now; }, [](uint32_t) { assert(false); }
};

void step(uint32_t offset, const char* input = "", const char* output = "") {
  now = UINT32_MAX - 1500 + offset;
  rx += input;
  a7682e::poll(now);
  if (tx != output || !rx.empty())
    std::fprintf(stderr,"Unexpected modem output at step %u (%zu written, %zu queued)\n",offset,tx.size(),rx.size());
  assert(tx == output && rx.empty());
  tx.clear();
}
}

int main() {
  fixture::failReads(false);
  a7682e::bind(stream);
  a7682e::attachNetworkTime([](const cellular::ModemClock& value) { utc = value; });
  a7682e::attachVoice([](cellular::VoiceObservation o) { observed = o.event; peer = o.number; },
                       [] { ++resets; });
  a7682e::request(true);
  step(0);
  assert(powered);
  step(10);
  step(60);
  step(1060,"","AT\r");
  step(1061,"OK\rOK\rOK\rA7682E\rOK\rOK\r",
       "ATE0\rAT+CMEE=1\rAT+CGMM\rAT+CTZR=1\rAT+CPIN?\r");
  step(1062,"+CPIN: READY\rOK\r+CEREG: 0,1\rOK\r+CSQ: 19,99\rOK\r",
       "AT+CEREG?\rAT+CSQ\r");
  cellular::Packet socket;
  a7682e::attachPacket(socket);
  using Op = cellular::Packet::Op;
  using Phase = cellular::Packet::Phase;
  assert(socket.queue(Op::status, "AT+NETOPEN?"));
  step(1062,"","AT+NETOPEN?\r");
  step(1062,"+NETOPEN: 0\rOK\r");
  assert(socket.phase()==Phase::done && !socket.result);
  socket.release();
  assert(socket.queue(Op::network, "AT+NETOPEN"));
  step(1063,"","AT+NETOPEN\r");
  step(1064,"OK\r");
  assert(socket.phase()==Phase::running && a7682e::standbyBusy());
  step(1065,"+NETOPEN: 0\r");
  assert(socket.phase()==Phase::done && !socket.result);
  socket.release();
  socket.transmit=[](const uint8_t* data,size_t n) { tx.append(reinterpret_cast<const char*>(data),n); return n; };
  std::memcpy(socket.bytes,"abc",3);
  assert(socket.queue(Op::send,"AT+CIPSEND=0,3",3));
  step(1066,"","AT+CIPSEND=0,3\r");
  step(1067,">","abc");
  step(1068,"OK\r+CIPSEND: 0,3,3\r");
  assert(socket.result==3 && socket.phase()==Phase::done);
  socket.release();
  assert(socket.queue(Op::receive,"AT+CIPRXGET=3,0,3",3));
  step(1069,"","AT+CIPRXGET=3,0,3\r");
  step(1070,"+CIPRXGET: 3,0,3,0\rRING\r00FF");
  step(1071,"ab\rOK\r");
  assert(observed==VoiceEvent::ring && socket.result==3 && !socket.bytes[0] &&
         socket.bytes[1]==255 && socket.bytes[2]==171);
  socket.release();
  assert(socket.queue(Op::send,"AT+CIPSEND=0,3",3));
  step(1072,"","AT+CIPSEND=0,3\r");
  step(1073,"ERROR\r");
  assert(socket.result<0 && socket.phase()==Phase::done);
  socket.release();
  assert(socket.queue(Op::network,"AT+NETOPEN") && socket.withdraw());
  a7682e::watchVoice(true);
  step(1822);
  step(1823,"","AT+CLCC\r");
  assert(!a7682e::voiceCommand(cellular::PhoneAction::answer,nullptr,now));
  step(1824,"+CTZV: +22,26/12/16,20:40:59\rRI");
  assert(utc.year == 2026 && utc.month == 12 && utc.day == 16);
  assert(utc.secondsOfDay == 20*3600+40*60+59 && utc.offsetMinutes == 330);
  step(1825,"NG\r");
  assert(observed == VoiceEvent::ring);
  step(1825,"+CLIP: \"12025");
  step(1825,"550142\",145,,,,0\r");
  assert(observed == VoiceEvent::callerId && peer == "+12025550142");
  step(1825,"+CLCC: 1,1,4,0,0,\"+12025550142\",145\r");
  assert(observed == VoiceEvent::incoming && peer == "+12025550142");
  step(1826,"OK\r");
  assert(observed != VoiceEvent::ended);
  step(2576,"","AT+CLCC\r");
  step(2577,"OK\r");
  assert(observed != VoiceEvent::ended);
  step(3327,"","AT+CLCC\r");
  step(3328,"OK\r");
  assert(observed == VoiceEvent::ended);
  a7682e::watchVoice(false);
  assert(a7682e::voiceCommand(cellular::PhoneAction::answer, nullptr, now));
  step(3329,"OK\r","ATA\r");
  assert(a7682e::voiceCommand(cellular::PhoneAction::hangup, nullptr, now));
  step(3330,"OK\r","AT+CHUP\r");
  assert(a7682e::voiceCommand(cellular::PhoneAction::reject, nullptr, now));
  step(3331,"ERROR\r","AT+CHUP\r");
  assert(a7682e::takeVoiceCommandError() && !a7682e::takeVoiceCommandError());
  a7682e::checkCallsAfterWake();
  step(3332,"","AT+CLCC\r");
  step(6331);
  assert(powered && !resets);
  step(6332);
  assert(!powered && resets == 1 && a7682e::stopped());
}
