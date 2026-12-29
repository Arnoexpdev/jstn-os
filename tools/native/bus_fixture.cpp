#include "bus_fakes/fixture.h"
#include <Wire.h>
#include <SPI.h>
TwoWire Wire;
SPIClass SPI;
BusSerial Serial;
namespace busfixture {
std::vector<std::string> trace;
std::deque<int> i2cBytes, requests, endCodes;
std::map<int,int> levels;
unsigned thread=1,timeUs=0,transfers=0,replyAt=0;
bool locked=false,beginOk=true,sdkOk=true,rawOk=true;
uint8_t driveResult=1;
void (*busyCallback)(const void*)=nullptr;
}
