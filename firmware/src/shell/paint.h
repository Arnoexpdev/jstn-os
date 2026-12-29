#pragma once
#include "shell.h"
#include "status_view.h"
#include "settings_view.h"
#include "../online/view.h"
#include "shade_view.h"
#include "call_view.h"
#include "power_view.h"
#include "viewport.h"
#include "../apps/notes_view.h"
#include "../apps/dice_view.h"
#include "../apps/gadget_view.h"
#include "../maps/view.h"
#include "../apps/conversation_view.h"

#include <ctime>

#include <cstdio>

namespace shell {
namespace paint_detail {
constexpr uint16_t black = 0, white = 65535;

template<class Canvas>
void drawRow(Canvas& panel, size_t row, const char* label, bool selected,
             int16_t step = shell::rowHeight, int16_t height = shell::rowBodyHeight) {
  const int16_t top = shell::firstRowY + row * step;
  if (selected) {
    panel.fillRect(shell::rowInset, top, shell::rowWidth, height, black);
  } else {
    panel.drawRect(shell::rowInset, top, shell::rowWidth, height, black);
  }
  panel.setTextColor(selected ? white : black);
  panel.setCursor(23, top + (height - 8) / 2);
  panel.print(label);
  panel.setTextColor(black);
}

template<class Canvas>
void homeArrow(Canvas& panel, int x, bool down, bool enabled) {
  if (!enabled) return;
  panel.fillRect(x, homeArrowY, homeArrowSize, homeArrowSize, black);
  const int mid = x + homeArrowSize / 2;
  const int tip = homeArrowY + (down ? 21 : 12);
  for (int i = 0; i <= 8; ++i) {
    const int y = tip + (down ? -i : i);
    panel.fillRect(mid - i - 1, y, 3, 3, white);
    panel.fillRect(mid + i - 1, y, 3, 3, white);
  }
}

template<class Canvas>
void drawHome(Canvas& panel, const shell::State& state) {
  panel.setTextSize(2);
  panel.setCursor(rowInset, 38);
  panel.print(shell::pageName(state));
  panel.setTextSize(1);
  char range[16];
  std::snprintf(range, sizeof(range), "%u-%u/%u", unsigned(state.homeFirst + 1),
                unsigned(state.homeFirst + homeRows), unsigned(homeCount(state)));
  panel.setCursor(116, 42);
  panel.print(range);
  homeArrow(panel, homeUpX, false, state.homeFirst > 0);
  homeArrow(panel, homeDownX, true, state.homeFirst + homeRows < homeCount(state));
  panel.setCursor(rowInset, 61);
  if (state.modem == shell::StartupOutcome::failed) {
    panel.print("Modem unavailable");
  } else {
    panel.print("Swipe or W/S + Enter");
  }
  for (size_t row = 0; row < homeRows && state.homeFirst + row < homeCount(state); ++row) {
    const size_t app = homeItem(state, state.homeFirst + row);
    drawRow(panel, row, appName(app), app == state.selection, homeRowHeight, homeRowBody);
  }
}

template<class Canvas>
void drawExtras(Canvas& panel, const State& state) {
  for (size_t i = 0; i < extraCount(state); ++i) {
    const int y = firstRowY + i * extraPitch;
    const bool selected = state.extraSelection == i;
    const uint16_t color = selected ? white : black;
    if (selected) panel.fillRect(rowInset, y, rowWidth, extraBody, black);
    else panel.drawRect(rowInset, y, rowWidth, extraBody, black);
    if (i == diceExtra) {
      panel.drawRect(25, y + 16, 25, 25, color);
      for (int offset = 0; offset <= 12; offset += 6)
        panel.fillCircle(31 + offset, y + 22 + offset, 2, color);
    } else {
      panel.drawRect(22, y + 18, 31, 20, color);
      for (int col = 0; col < 5; ++col)
        for (int row = 0; row < 2; ++row)
          panel.fillRect(26 + col * 5, y + 22 + row * 4, 3, 2, color);
      panel.fillRect(31, y + 31, 13, 3, color);
    }
    panel.setTextColor(color);
    panel.setTextSize(2);
    panel.setCursor(63, y + 12);
    panel.print(extraName(i));
    panel.setTextSize(1);
    panel.setCursor(63, y + 35);
    panel.print(i == diceExtra ? "Roll a six-sided die" : "USB keyboard & trackpad");
    status_view::mask<6>(panel, 210, y + 23,
        "##...." ".##..." "..##.." "...##." "....##"
        "....##" "...##." "..##.." ".##..." "##....", color);
    panel.setTextColor(black);
  }
}

template<class Canvas>
void drawTouchTest(Canvas& panel, const shell::State& state) {
  panel.setCursor(12, 83);
  if (!state.touchAvailable) {
    panel.print("Touchscreen unavailable");
    return;
  }
  if (!state.touchSeen) {
    panel.print("Tap anywhere below Back");
  } else {
    panel.print(state.touchDown ? "Down" : "Released");
    panel.print("  X ");
    panel.print(state.touchX);
    panel.print("  Y ");
    panel.print(state.touchY);
  }

  constexpr int16_t left = 60;
  constexpr int16_t top = 110;
  constexpr int16_t width = 120;
  constexpr int16_t height = 160;
  panel.drawRect(left, top, width, height, black);
  if (state.touchSeen) {
    panel.fillCircle(left + state.touchX / 2, top + state.touchY / 2, 3, black);
  }
}

template<class Canvas>
void drawKeyboardTest(Canvas& panel, const shell::State& state) {
  panel.setCursor(12, 84);
  if (!state.keyboardAvailable) {
    panel.print("Keyboard unavailable");
    return;
  }
  if (state.keyCode == 0) {
    panel.print("Press a key to see its event");
  } else {
    panel.print(state.keyDown ? "Down  " : "Up    ");
    if (state.keyValue == '\n') {
      panel.print("Enter");
    } else if (state.keyValue == ' ') {
      panel.print("Space");
    } else if (state.keyValue >= ' ' && state.keyValue <= '~') {
      panel.print(state.keyValue);
    } else {
      panel.print("Modifier or other key");
    }
    panel.setCursor(12, 105);
    panel.print("Key code ");
    panel.print(state.keyCode);
  }
  panel.setCursor(12, 286);
  panel.print("Backspace exits the test");
}

template<class Canvas>
void drawPowerButton(Canvas& panel, int16_t y, const char* label) {
  panel.drawRect(shell::rowInset, y, shell::rowWidth, shell::rowBodyHeight, black);
  panel.setCursor(22, y + 13);
  panel.print(label);
}

template<class Canvas>
void drawPower(Canvas& panel, const shell::State& state) {
  panel.setCursor(12, 87);
  panel.print("Battery ");
  if (state.battery.percent < 0) {
    panel.print("Unavailable");
  } else {
    panel.print(state.battery.percent);
    panel.print("%");
    if (power::isLow(state.battery)) {
      panel.print("  LOW");
    }
  }
  panel.setCursor(12, 107);
  panel.print("Supply  ");
  panel.print(power::supplyLabel(state.battery.supply));
  panel.setCursor(12, 127);
  panel.print("Charge  ");
  panel.print(power::chargeLabel(state.battery.charge));
  drawPowerButton(panel, shell::powerFirstY, "Sleep");
  drawPowerButton(panel, shell::powerSecondY, "Shut down");
  if (state.powerMessage != nullptr) {
    panel.setCursor(12, 271);
    panel.print(state.powerMessage);
  }
}

template<class Canvas>
void drawContacts(Canvas& panel, const shell::State& state) {
  if (state.demoContacts) {
    panel.setCursor(83, 62);
    panel.print("Sample contacts");
  }
  if (state.contactsResult == contacts::LoadResult::error) {
    panel.setCursor(12, 85);
    panel.print("Could not read contacts");
    return;
  }
  if (state.contactsResult == contacts::LoadResult::empty) {
    panel.setCursor(12, 85);
    panel.print("No contacts yet");
  }

  const size_t start = shell::contactPageStart(state);
  size_t index = start;
  for (; index < state.contactBook.count && index - start < shell::contactsPerPage; ++index) {
    drawRow(panel, index - start, state.contactBook.entries[index].name,
            index == state.contactSelection);
  }
  if (start > 0) {
    panel.setCursor(12, shell::contactsNavTop + 8);
    panel.print("< Previous");
  }
  panel.drawRect(83, shell::contactsNavTop, 74, 25, black);
  panel.setCursor(99, shell::contactsNavTop + 8);
  panel.print("+ New");
  if (index < state.contactBook.count) {
    panel.setCursor(170, shell::contactsNavTop + 8);
    panel.print("Next >");
  }
}

template<class Canvas>
void drawContactField(Canvas& panel, int16_t y, const char* label,
                      const char* value, bool selected, bool focused) {
  panel.setCursor(12, y - 12);
  if (selected) {
    panel.print("> ");
  }
  panel.print(label);
  drawPowerButton(panel, y, value);
  if (focused) {
    panel.print('_');
  }
}

template<class Canvas>
void drawContactForm(Canvas& panel, const shell::State& state) {
  using shell::ContactField;
  const auto& form = state.contactForm;
  drawContactField(panel, shell::contactNameY, "Name", form.name,
                   form.field == ContactField::name, form.focused && form.field == ContactField::name);
  drawContactField(panel, shell::contactNumberY, "Phone number", form.number,
                   form.field == ContactField::number,
                   form.focused && form.field == ContactField::number);
  drawPowerButton(panel, shell::contactSaveY, form.field == ContactField::save ? "> Save" : "Save");
  panel.setCursor(12, 263);
  panel.print(state.contactMessage != nullptr ? state.contactMessage : "Hold Alt for printed digits");
}

template<class Canvas>
void drawContact(Canvas& panel, const shell::State& state) {
  const auto& contact = state.contactBook.entries[state.contactSelection];
  const bool deleting = state.page == shell::Page::contactDelete;
  if (state.demoContacts) {
    panel.setCursor(83, 62);
    panel.print("Sample contact");
  }
  panel.setCursor(12, 91);
  panel.print(contact.name);
  if (!deleting && !state.demoMessages) {
    drawPowerButton(panel, shell::contactMessageY, "Message (M)");
  }
  drawPowerButton(panel, shell::powerFirstY, deleting ? "Confirm delete" : "Edit");
  drawPowerButton(panel, shell::powerSecondY, deleting ? "Cancel" : "Delete");
  if (!deleting && state.voiceAvailable && !state.demoContacts) {
    drawPowerButton(panel, shell::contactCallY, "Call (C)");
  }
  if (state.contactMessage != nullptr) {
    panel.setCursor(12, deleting ? 263 : 302);
    panel.print(state.contactMessage);
  }
}

template<class Canvas>
void drawCellular(Canvas& panel, const cellular::Snapshot& cell) {
  panel.setCursor(12, 88);
  panel.print("Modem   ");
  panel.print(cellular::label(cell.modem));
  panel.setCursor(12, 110);
  panel.print("SIM     ");
  panel.print(cellular::label(cell.sim));
  panel.setCursor(12, 132);
  panel.print("LTE     ");
  panel.print(cellular::label(cell.network));
  panel.setCursor(12, 154);
  panel.print("Signal  ");
  if (cell.rssi < 0) {
    panel.print("Unavailable");
  } else {
    panel.print(cellular::bars(cell));
    panel.print("/5  (CSQ ");
    panel.print(cell.rssi);
    panel.print(")");
  }
  panel.setCursor(12, 210);
  panel.print("Back turns cellular off.");
}

template<class Canvas>
void drawApp(Canvas& panel, const shell::State& state, const Capabilities& mode) {
  panel.setTextSize(1);
  if (state.internet.active() && state.page != Page::power && state.page != Page::shutdownConfirm) {
    online::draw(panel, state.internet);
    return;
  }
  if (gadgetOpen(state)) {
    gadget::draw(panel, state.gadget, state.touchAvailable, state.keyboardAvailable);
    return;
  }
  if (conversations::active(state)) {
    conversations::draw(panel, state);
    return;
  }
  panel.setCursor(12, 48);
  panel.print("< Back");
  panel.setCursor(83, 48);
  panel.print(shell::pageName(state));

  switch (state.page) {
    case Page::gadget:  // Uses its own header above.
      break;
    case Page::dice:
      dice::draw(panel, state.dice);
      break;
    case shell::Page::input:
      panel.setCursor(12, 83);
      panel.print("Tap field or press Enter");
      panel.drawRect(shell::rowInset, shell::inputTop, shell::rowWidth,
                     shell::inputBottom - shell::inputTop, black);
      panel.setCursor(21, 124);
      panel.print(state.text);
      if (state.focused) {
        panel.print('_');
      }
      panel.setCursor(12, 173);
      panel.print("Enter leaves the field");
      break;
    case shell::Page::touchTest:
      drawTouchTest(panel, state);
      break;
    case shell::Page::keyboardTest:
      drawKeyboardTest(panel, state);
      break;
    case shell::Page::power:
      drawPower(panel, state);
      break;
    case shell::Page::shutdownConfirm:
      panel.setCursor(12, 86);
      panel.print("Shut down on battery power.");
      panel.setCursor(12, 107);
      panel.print("Reconnect USB to start again.");
      drawPowerButton(panel, shell::powerFirstY, "Confirm shut down");
      drawPowerButton(panel, shell::powerSecondY, "Cancel");
      break;
    case shell::Page::messageDetail:
    case shell::Page::messageDelete:
    case shell::Page::conversation:
      break;
    case shell::Page::cellular:
      if (state.preferences.cellularEnabled) drawCellular(panel, state.cellular);
      else {
        panel.setCursor(12, 86);
        panel.print("Cellular is off");
      }
      break;
    case shell::Page::contactDetail:
    case shell::Page::contactDelete:
      drawContact(panel, state);
      break;
    case shell::Page::contactForm:
      drawContactForm(panel, state);
      break;
    case shell::Page::timeForm:
    case shell::Page::cellularSettings:
    case shell::Page::radios:
    case shell::Page::battery:
    case shell::Page::dateTime:
    case shell::Page::diagnostics:
      settings_view::draw(panel, state);
      break;
    case shell::Page::composeMessage:
      break;
    case shell::Page::phone:
      panel.setCursor(12, 96);
      panel.print(state.phoneContactName[0] != '\0' ? "Contact" : "Number");
      panel.drawRect(shell::rowInset, 112, shell::rowWidth, 42, black);
      panel.setCursor(17, 135);
      panel.print(state.phoneContactName[0] != '\0' ? state.phoneContactName
                                                   : state.phone.draft().number);
      panel.setCursor(12, 209);
      panel.print(state.preferences.cellularEnabled ? "Enter to dial" : "Cellular is off");
      if (state.phoneFeedback) {
        panel.setCursor(12, 230);
        panel.print(state.phoneFeedback);
      }
      if (state.phone.overlay() != cellular::PhoneOverlay::none) {
        panel.setCursor(12, 260);
        panel.print(state.phone.overlay() == cellular::PhoneOverlay::ringing ? "Incoming call" :
                    state.phone.overlay() == cellular::PhoneOverlay::active ? "Call active" :
                    state.phone.overlay() == cellular::PhoneOverlay::missed ? "Missed call" :
                    "Call failed");
      }
      break;
    case shell::Page::app:
      if (state.selection == shell::extrasApp) {
        drawExtras(panel, state);
      } else if (state.selection == shell::mapsApp) {
        maps::view::draw(panel, state.map);
      } else if (state.selection == shell::notesApp) {
        notes::draw(panel, state.notebook);
      } else if (state.selection == shell::contactsApp) {
        drawContacts(panel, state);
      } else if (state.selection == shell::settingsApp) {
        settings_view::draw(panel, state);
      }
      break;
    case shell::Page::statistics: {
        const auto lines = shell::formatStatistics(state.statistics);
        panel.setCursor(12, 76);
        panel.print("Internal heap (ESP32-S3)");
        panel.setCursor(12, 91);
        panel.print(lines.heap);
        panel.setCursor(12, 106);
        panel.print("Shared NVS storage");
        panel.setCursor(12, 121);
        panel.print(lines.nvs);
        panel.setCursor(12, 142);
        panel.print("Battery: ");
        if (state.status.battery < 0) {
          panel.print("Unavailable");
        } else {
          panel.print(state.status.battery);
          panel.print("%");
          if (state.status.lowBattery) panel.print(" LOW");
        }
        panel.setCursor(12, 157);
        panel.print(power::supplyLabel(state.battery.supply));
        panel.print(" power / ");
        panel.print(power::chargeLabel(state.battery.charge));
        if (state.battery.millivolts >= 0) {
          const int tenths = (state.battery.millivolts + 50) / 100;
          panel.print(" / ");
          panel.print(tenths / 10);
          panel.print('.');
          panel.print(tenths % 10);
          panel.print(" V");
        }
        panel.setCursor(12, 178);
        panel.print("Wi-Fi: ");
        panel.print(radio::label(state.preferences.wifi));
        panel.print("  Bluetooth: ");
        panel.print(radio::label(state.preferences.bluetooth));
        panel.setCursor(12, 193);
        panel.print("LTE: ");
        panel.print(cellular::label(state.cellular.network));
        panel.print("  Signal: ");
        if (state.status.signal < 0) {
          panel.print("--");
        } else {
          panel.print(state.status.signal);
          panel.print("/5");
        }
        panel.setCursor(12, 208);
        panel.print("Modem: ");
        panel.print(cellular::label(state.cellular.modem));
        panel.print("  SIM: ");
        panel.print(cellular::label(state.cellular.sim));
        panel.setCursor(12, 229);
        char description[64];
        std::snprintf(description, sizeof(description), "Display: %u x %u %s",
                      unsigned(mode.width), unsigned(mode.height), mode.type);
        panel.print(description);
        panel.setCursor(12, 244);
        panel.print("Touch: ");
        panel.print(mode.pointer ? "Ready" : "Unavailable");
        panel.setCursor(12, 259);
        panel.print("Keyboard: ");
        panel.print(mode.keyboard ? "Ready" : "Unavailable");
        panel.setCursor(12, 274);
        panel.print("Motion readings: Unavailable");
        panel.setCursor(12, 289);
        panel.print("microSD and haptics: Unavailable");
        panel.setCursor(12, 304);
        panel.print("PSRAM: ");
        panel.print(lines.psram);
        break;
    }
    case shell::Page::home:
    case shell::Page::sleeping:
      break;
  }
}
}

template<class Canvas>
void paint(Canvas& panel, const State& state, PowerAction terminal, const Capabilities& mode) {
  using namespace paint_detail;
  panel.fillScreen(white);
  panel.setTextColor(black);
  if (terminal == PowerAction::shutdown) {
    power_view::draw(panel, state.powerFace, power_art::off);
  } else {
    status_view::draw(panel, state.status);
    if (state.phone.controlsCall()) {
      call_view::draw(panel, state);
    } else if (terminal == PowerAction::sleep || state.page == Page::sleeping) {
      power_view::draw(panel, state.powerFace, power_art::sleep);
    } else if (state.shade.open) {
      shade_view::draw(panel, state);
    } else if (state.page == Page::home) {
      drawHome(panel, state);
    } else {
      drawApp(panel, state, mode);
    }
  }
}
}
