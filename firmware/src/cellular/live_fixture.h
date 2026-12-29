#pragma once

namespace cellular_fixture {
void setup();
void poll();
bool command(const char* name);
bool standbyReady();
void permitSleep(bool enabled);
}
