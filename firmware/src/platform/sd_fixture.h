#pragma once

namespace sd_fixture {
bool attach(unsigned char drive);
void detach();
void command(char value);
}
