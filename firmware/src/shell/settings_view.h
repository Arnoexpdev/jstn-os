#pragma once

#include "shell.h"
#include "status_view.h"
#include <cstdio>
#include <cstring>

namespace shell {
namespace settings_view {
using status_view::ink;
using status_view::paper;

template<class Canvas>
void text(Canvas& panel, int x, int y, const char* value) {
  panel.setCursor(x, y);
  panel.print(value);
}

template<class Canvas>
void info(Canvas& panel, int y, const char* key, const char* value) {
  text(panel, rowInset, y, key);
  text(panel, rowInset + rowWidth - 6 * int(std::strlen(value)), y, value);
}

// Fixed 16-pixel masks in menu order, including the optional AI row.
constexpr size_t noIcon = settingsCount + 1;
template<class Canvas>
void icon(Canvas& p, int y, size_t index, uint16_t color) {
  static constexpr uint16_t shapes[noIcon][16] = {
    {0,0x7,0x7,0x7,0x7,0x77,0x77,0x77,0x77,0x777,0x777,0x777,0x777,0x7777,0x7777,0x7777},
    {0,0x07e0,0x1ff8,0x781e,0xe007,0xc3c3,0x0ff0,0x1c38,0x381c,0x1008,0x03c0,0x0660,0,0x0180,0x0180,0},
    {0,0,0,0x7ff8,0xfffc,0xc00c,0xdb0f,0xdb0f,0xdb0f,0xdb0f,0xc00c,0xfffc,0x7ff8,0,0,0},
    {0x1980,0x1980,0xfff0,0xfff0,0xc030,0xfff0,0xc000,0xc07c,0xc0c6,0xc192,0xc191,0xc199,0xc181,0xfcc6,0xfc7c,0},
    {0,0xc000,0xc0c0,0xc0c0,0xc0c0,0xc0cc,0xc0cc,0xcccc,0xcccc,0xcccc,0xcccc,0xcccc,0xc000,0xffff,0xffff,0},
    {0x003c,0x0078,0x00f0,0x00f1,0x00fb,0x00ff,0x01ff,0x03fe,0x07fc,0x0f80,0x1f00,0x3e00,0x7c00,0xe800,0xf000,0x6000},
    {0,0x7ffe,0xffff,0xc003,0xc003,0xdbdb,0xdbdb,0xc003,0xc003,0xffff,0x7ffe,0x1e00,0x1c00,0x1800,0x1000,0}
  };
  for (int line = 0; line < 16; ++line) {
    const uint16_t bits = shapes[index][line];
    for (int x = 0; x < 16;) {
      if (!(bits & (0x8000 >> x))) { ++x; continue; }
      const int start = x++;
      while (x < 16 && (bits & (0x8000 >> x))) ++x;
      p.fillRect(22 + start, y + 8 + line, x - start, 1, color);
    }
  }
}

template<class Canvas>
void row(Canvas& panel, int y, bool selected, const char* label, const char* value = nullptr,
         size_t symbol = noIcon, bool focused = false) {
  const uint16_t color = selected ? paper : ink;
  if (selected) panel.fillRect(rowInset, y, rowWidth, settingsBody, ink);
  else panel.drawRect(rowInset, y, rowWidth, settingsBody, ink);
  panel.setTextColor(color);
  if (symbol < noIcon) icon(panel, y, symbol, color);
  text(panel, symbol < noIcon ? 48 : 23, y + 12, label);
  if (focused) panel.print("_");
  if (value) text(panel, 216 - 6 * int(std::strlen(value)), y + 12, value);
  else status_view::mask<6>(panel, 210, y + 11,
      "##...." ".##..." "..##.." "...##." "....##"
      "....##" "...##." "..##.." ".##..." "##....", color);
  panel.setTextColor(ink);
}

inline const char* toggle(bool enabled) { return enabled ? "On" : "Off"; }

template<class Canvas>
void radioRow(Canvas& panel, const State& s, bool wifi) {
  const int y = wifi ? wifiToggleY : bluetoothToggleY;
  const bool selected = s.controlSelection == (wifi ? 0u : 1u);
  const uint16_t color = selected ? paper : ink;
  const auto state = wifi ? s.preferences.wifi : s.preferences.bluetooth;
  if (selected) panel.fillRect(rowInset, y, rowWidth, radioRowHeight, ink);
  else panel.drawRect(rowInset, y, rowWidth, radioRowHeight, ink);
  panel.setTextColor(color);
  if (wifi) {
    icon(panel, y+14, 1, color);
    status_view::mask<6>(panel, 210, y+25,
        "##...." ".##..." "..##.." "...##." "....##"
        "....##" "...##." "..##.." ".##..." "##....", color);
  } else status_view::mask<11>(panel, 25, y+21, status_view::bluetoothIcon, color);
  panel.setTextSize(2);
  text(panel, 48, y+12, wifi ? "Wi-Fi" : "Bluetooth");
  panel.setTextSize(1);
  const char* label = radio::label(state);
  char shortened[26];
  if (wifi && s.internet.wifiOn) {
    label = s.internet.wifiConnected ? s.internet.connected : "On, not connected";
    if (std::strlen(label) > 25) {
      std::snprintf(shortened, sizeof shortened, "%.22s...", label);
      label = shortened;
    }
  }
  text(panel, 48, y+38, label);
  panel.setTextColor(ink);
}

template<class Canvas>
void draw(Canvas& panel, const State& s) {
  const auto& prefs = s.preferences;
  const auto& saved = prefs.saved;
  const bool first = s.controlSelection == 0;
  const auto& status = s.status;
  switch (s.page) {
    case Page::app:
      for (size_t i = 0; i < settingsCount; ++i)
        row(panel, firstRowY + i * settingsStep(s), s.settingsSelection == i, settingsName(i), nullptr, i);
      if (s.internet.enabled) row(panel, firstRowY + settingsCount * settingsStep(s),
                                  s.settingsSelection == settingsCount, "AI", nullptr, settingsCount);
      break;
    case Page::diagnostics:
      for (size_t i = 0; i < diagnosticCount; ++i)
        row(panel, firstRowY + i * settingsPitch, s.diagnosticSelection == i, diagnosticName(i));
      return;
    case Page::cellularSettings: {
      const auto& cell = s.cellular;
      const bool ready = cell.modem == cellular::Modem::ready;
      panel.setTextSize(2);
      text(panel, 12, 80, s.cellularStopping ? "Stopping" :
           !prefs.cellularEnabled ? "Off" : ready ? cellular::label(cell.network) : cellular::label(cell.modem));
      panel.setTextSize(1);
      info(panel, 107, "SIM", ready ? cellular::label(cell.sim) : "Unavailable");
      info(panel, 125, "Network", cellular::registered(cell.network) ? "LTE" : "--");
      char signal[] = "0 / 5";
      if (status.signal >= 0) signal[0] += status.signal;
      info(panel, 143, "Signal", status.signal >= 0 ? signal : "--");
      info(panel, 161, "Calls", s.voiceAvailable ? "Supported" : "Unavailable");
      row(panel, cellularToggleY, first, "Cellular",
          s.cellularStopping ? "Stopping" : toggle(prefs.cellularEnabled));
      row(panel, smsToggleY, s.controlSelection == 1, "SMS", toggle(saved.cellularMessages));
      if (s.internet.enabled) {
        row(panel, 263, s.controlSelection == 2, "Mobile data", toggle(s.internet.dataOn));
        break;
      }
      text(panel, 12, 267, prefs.cellularEnabled ? "SMS controls texts only." : "Cellular is off. SMS choice saved.");
      text(panel, 12, 281, prefs.cellularEnabled ? "Calls and time can use cellular." : "Calls, texts and sync are paused.");
      break;
    }
    case Page::radios:
      if (s.internet.enabled) {
        radioRow(panel, s, true);
        radioRow(panel, s, false);
        info(panel, 235, "Wi-Fi at startup", toggle(saved.wifi));
        info(panel, 256, "Bluetooth at startup", toggle(saved.bluetooth));
        break;
      }
      row(panel, wifiToggleY, first, "Wi-Fi", radio::label(prefs.wifi));
      info(panel, 118, "Saved setting", toggle(saved.wifi));
      row(panel, bluetoothToggleY, s.controlSelection == 1, "Bluetooth", radio::label(prefs.bluetooth));
      info(panel, 188, "Saved setting", toggle(saved.bluetooth));
      text(panel, 12, 232, "These switches control power.");
      text(panel, 12, 247, "Connecting and pairing are");
      text(panel, 12, 262, "unavailable.");
      break;
    case Page::battery:
      panel.setTextSize(2);
      panel.setCursor(12, 80);
      if (status.battery < 0) panel.print("Unavailable");
      else { panel.print(int(status.battery)); panel.print("%"); }
      panel.setTextSize(1);
      info(panel, 119, "Power source", power::supplyLabel(s.battery.supply));
      info(panel, 141, "Charging", power::chargeLabel(s.battery.charge));
      row(panel, saverToggleY, true, "Battery saver", toggle(saved.batterySaver));
      text(panel, 12, 229, "Battery saver checks the level");
      text(panel, 12, 244, "every 10 seconds instead of");
      text(panel, 12, 259, "every 2.5 seconds while awake.");
      break;
    case Page::dateTime: {
      char date[clocksvc::shortCapacity];
      clocksvc::shortDate(status.date, date);
      panel.setTextSize(2);
      text(panel, 12, 78, date);
      if (status.date.year) { panel.print(" "); panel.print(int(status.date.year)); }
      else panel.print(" ----");
      text(panel, 12, 103, status.time);
      panel.setTextSize(1);
      info(panel, 142, "Source", status.networkTime ? "Network" :
           status.time[0] == '-' ? "Unknown" : "Manual");
      if (s.automaticTime && !prefs.cellularEnabled) {
        info(panel, 163, "Sync", "Cellular is off");
      } else if (status.networkTime) {
        const int n = status.offsetMinutes < 0 ? -status.offsetMinutes : status.offsetMinutes;
        char offset[16];
        std::snprintf(offset, sizeof(offset), "UTC %c%02d:%02d",
                      status.offsetMinutes < 0 ? '-' : '+', n / 60, n % 60);
        info(panel, 163, "Offset", offset);
      } else if (s.automaticTime) {
        info(panel, 163, "Sync", status.timeWaiting ? "Waiting for network" : "No update");
      }
      row(panel, automaticToggleY, first, "Automatic", toggle(s.automaticTime));
      row(panel, editTimeY, !first, "Edit date & time");
      text(panel, 12, 277, "Saving a manual change turns");
      text(panel, 12, 290, "Automatic off.");
      return;
    }
    case Page::timeForm: {
      const bool date = s.timeField == TimeField::date;
      const bool time = s.timeField == TimeField::entry;
      text(panel, 12, 82, "Date (DD/MM/YYYY)");
      row(panel, dateEntryY, date, s.dateText, "", noIcon, date && s.timeFocused);
      text(panel, 12, 147, "Time (24 hours)");
      row(panel, timeEntryY, time, s.timeText, "", noIcon, time && s.timeFocused);
      row(panel, timeApplyY, s.timeField == TimeField::apply, "Apply", "");
      text(panel, 12, 268, s.timeMessage ? s.timeMessage : "Alt + digits to type");
      text(panel, 12, 282, s.timeFocused ? "Enter to finish this field" : "Back to cancel");
      return;
    }
    default: return;
  }
  if (prefs.error != settings::Error::none)
    text(panel, 12, 305, settings::errorMessage(prefs.error));
}
}
}
