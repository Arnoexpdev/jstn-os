#pragma once

#include "cellular.h"
#include "modem_clock.h"
#include "bench_observation.h"
#include "phone_state.h"
#include "../messages/sms_service.h"

#include "modem_port.h"
#include "packet.h"

// Single-owner protocol driver. Bind a product-lifetime port before polling.
// smsTransport() only constructs callbacks and is safe before setup.
namespace a7682e {
void attachPacket(cellular::Packet& socket);
void bind(const cellular::ModemPort& port);
void request(bool enabled);
void poll(uint32_t now);
bool stopped();
bool standbyReady();
bool standbyBusy();
const cellular::Snapshot& snapshot();
messages::SmsTransport smsTransport();
bool voiceCommand(cellular::PhoneAction action, const char* number, uint32_t now);
void checkCallsAfterWake();
void watchVoice(bool active);
bool takeVoiceCommandError();
void attachVoice(void (*observe)(cellular::VoiceObservation), void (*reset)());
void attachNetworkTime(void (*observe)(const cellular::ModemClock&));
void attachSms(messages::SmsService& service);
void enableSms(bool enabled);
void suspendForSleep();
}
