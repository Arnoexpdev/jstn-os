#include "cellular_board.h"
#include "modem_port.h"

namespace cellular_board {
#ifdef ATLAS_MAPS_DEVICE
size_t writeData(const uint8_t* bytes, size_t length) { return modem_port::writeData(bytes, length); }
#endif
void setup() {
  modem_port::setup();
  a7682e::bind(modem_port::binding);
}
}
