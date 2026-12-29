#pragma once

#include "settings_view.h"

namespace shell {
namespace shade_view {
using settings_view::text;
using status_view::ink;
using status_view::paper;

template<class Canvas>
uint16_t button(Canvas& p, bool focus, int x, int y, int width, int height) {
  if (focus) p.fillRect(x, y, width, height, ink);
  else p.drawRect(x, y, width, height, ink);
  const auto color = focus ? paper : ink;
  p.setTextColor(color);
  return color;
}

template<class Canvas>
void toggle(Canvas& p, int y, uint16_t color, bool on) {
  text(p, on ? 170 : 164, y + 16, on ? "On" : "Off");
  const uint16_t bg = color == ink ? paper : ink;
  p.fillCircle(198, y + 20, 8, color);
  p.fillCircle(209, y + 20, 8, color);
  p.fillRect(198, y + 12, 11, 17, color);
  p.fillCircle(198, y + 20, 6, bg);
  p.fillCircle(209, y + 20, 6, bg);
  p.fillRect(198, y + 14, 11, 13, bg);
  p.fillCircle(on ? 209 : 198, y + 20, 4, color);
}

template<class Canvas>
void radioRow(Canvas& p, const State& s, ShadeItem item, int y) {
  const auto color = button(p, s.shade.focus == item, rowInset, y, rowWidth, shadeHeight);
  const auto& prefs = s.preferences;
  if (item == ShadeItem::cellular) {
    settings_view::icon(p, y + 4, 0, color);
    text(p, 52, y + 9, "Cellular");
    const auto& cell = s.cellular;
    p.setCursor(52, y + 23);
    if (s.cellularStopping) p.print("Stopping");
    else if (!prefs.cellularEnabled) p.print("Calls and SMS off");
    else if (cell.modem == cellular::Modem::off) p.print("Idle");
    else if (cell.modem != cellular::Modem::ready) p.print(cellular::label(cell.modem));
    else if (cell.sim == cellular::Sim::absent) p.print("No SIM");
    else if (cell.sim != cellular::Sim::ready) p.print(cellular::label(cell.sim));
    else if (s.status.signal < 0) p.print(cellular::label(cell.network));
    else {
      p.print("LTE ");
      p.print(int(s.status.signal));
      p.print("/5");
    }
    if (!s.cellularStopping) toggle(p, y, color, prefs.cellularEnabled);
    return;
  }
  const bool wifi = item == ShadeItem::wifi;
  if (wifi) settings_view::icon(p, y + 4, 1, color);
  else status_view::mask<11>(p, 25, y + 11, status_view::bluetoothIcon, color);
  text(p, 52, y + 16, wifi ? "Wi-Fi" : "Bluetooth");
  const auto observed = wifi ? prefs.wifi : prefs.bluetooth;
  if (observed == radio::State::unavailable) text(p, 150, y + 16, "Unavailable");
  else toggle(p, y, color, observed == radio::State::on);
}

template<class Canvas>
void draw(Canvas& p, const State& s) {
  p.setTextSize(1);
  p.setTextColor(ink);
  const auto date = s.status.date;
  if (date.year) {
    char label[clocksvc::shortCapacity];
    clocksvc::shortDate(date, label);
    text(p, 12, 41, clocksvc::weekday(date));
    p.setTextSize(2);
    text(p, 12, 57, label);
    p.print(" ");
    p.print(int(date.year));
  } else {
    p.setTextSize(2);
    text(p, 12, 52, "Date unknown");
  }
  p.setTextSize(1);
  const auto power = button(p, s.shade.focus == ShadeItem::power, shadePowerX,
                            shadePowerY, shadePowerWidth, shadePowerHeight);
  status_view::mask<14>(p, 174, 49,
      "......##......" "......##......" "...##.##.##..." "..##..##..##.."
      ".##...##...##." "##....##....##" "##....##....##" "##....##....##"
      "##..........##" "##..........##" ".##........##." ".###......###."
      "..###....###.." "...########..." ".....####.....", power);
  text(p, 193, 53, "Power");
  p.setTextColor(ink);
  text(p, 12, 84, "Quick settings");
  p.drawFastHLine(106, 88, 122, ink);
  radioRow(p, s, ShadeItem::wifi, shadeFirstY);
  radioRow(p, s, ShadeItem::bluetooth, shadeFirstY + shadePitch);
  radioRow(p, s, ShadeItem::cellular, shadeFirstY + 2 * shadePitch);

  p.setTextColor(ink);
  if (s.internet.enabled) {
    const auto c = button(p, s.shade.focus == ShadeItem::data, rowInset, 239, rowWidth, 28);
    text(p, 52, 249, "Mobile data");
    toggle(p, 233, c, s.internet.dataOn);
    p.setTextColor(ink);
    p.setCursor(12, 272);
    if (s.preferences.error != settings::Error::none) p.print(settings::errorMessage(s.preferences.error));
    else if (s.historyResult == messages::LoadResult::error) p.print("Messages unavailable");
    else { p.print(unsigned(s.unreadCount)); p.print(" unread SMS"); }
  } else {
  if (s.preferences.error == settings::Error::none) {
    text(p, 12, 243, "Notifications");
    p.drawFastHLine(100, 247, 128, ink);
  } else text(p, 12, 243, settings::errorMessage(s.preferences.error));
  if (s.historyResult == messages::LoadResult::error) text(p, 12, 264, "Messages unavailable");
  else if (!s.unreadCount) text(p, 12, 264, "No unread messages");
  else {
    status_view::envelope(p, 23, 262);
    p.setCursor(52, 264);
    p.print(unsigned(s.unreadCount));
    p.print(s.unreadCount == 1 ? " unread message" : " unread messages");
  }
  }
  const auto close = button(p, s.shade.focus == ShadeItem::close, rowInset, shadeCloseY,
                            rowWidth, settingsBody);
  status_view::mask<10>(p, 96, 297,
      "....##...." "...####..." "..##..##.." ".##....##." "##......##", close);
  text(p, 112, 296, "Close");
  p.setTextColor(ink);
}
}
}
