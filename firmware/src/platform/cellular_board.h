#pragma once
#include "../cellular/controller.h"

namespace cellular_board {
void setup();
#ifdef ATLAS_MAPS_DEVICE
size_t writeData(const uint8_t* bytes, size_t length);
#endif
using a7682e::request;
using a7682e::poll;
using a7682e::stopped;
using a7682e::standbyReady;
using a7682e::standbyBusy;
using a7682e::snapshot;
using a7682e::smsTransport;
using a7682e::voiceCommand;
using a7682e::checkCallsAfterWake;
using a7682e::watchVoice;
using a7682e::takeVoiceCommandError;
using a7682e::attachVoice;
using a7682e::attachNetworkTime;
using a7682e::attachSms;
using a7682e::enableSms;
using a7682e::suspendForSleep;
}
