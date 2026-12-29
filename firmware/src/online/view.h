#pragma once
#include "model.h"
#include "wifi_view.h"
#include <cstdio>

namespace online {
inline const char* title(Screen s) {
  switch (s) {
    case Screen::chat: return "Chat";
    case Screen::recent: return "Recent chats";
    case Screen::confirm: return "Delete chat?";
    case Screen::data: return "Mobile data";
    case Screen::apn: return "Access point";
    case Screen::ai: return "AI settings";
    case Screen::providers: return "AI provider";
    case Screen::limits: return "API usage";
    case Screen::importKey: return "USB import";
    case Screen::clearKey: return "Clear API key?";
    default: return "";
  }
}
template<class Canvas>
void draw(Canvas& p, const Model& m) {
  if (m.wifiPage()) { wifi::View<Canvas>(p, m).draw(); return; }
  constexpr uint16_t ink = 0, paper = 65535;
  auto text = [&](int x, int y, const char* s) { p.setCursor(x, y); p.print(s); };
  auto button = [&](int x, int y, int width, bool focus, const char* s) {
    if (focus) p.fillRect(x, y, width, 32, ink);
    else p.drawRect(x, y, width, 32, ink);
    p.setTextColor(focus ? paper : ink);
    text(x + (width - 6 * int(std::strlen(s))) / 2, y + 12, s);
    p.setTextColor(ink);
  };
  auto row = [&](int y, unsigned index, const char* s) { button(12, y, 216, m.focus == index, s); };
  char buf[64];
  const bool google = m.provider == Provider::gemini;
  const char* provider = providerName(m.provider);
  auto totals = [&](const Totals& t, int y) {
    using U = unsigned long long;
    std::snprintf(buf, sizeof buf, "Requests     %llu", U(t.requests));
    text(12, y, buf);
    std::snprintf(buf, sizeof buf, "In tokens    %llu", U(t.input));
    text(12, y + 14, buf);
    std::snprintf(buf, sizeof buf, "Out tokens   %llu", U(t.output));
    text(12, y + 28, buf);
    if (google) {
      text(12, y + 42, "Quota & billing in Google AI Studio");
      return;
    }
    // Nano-USD per token, standard tier. One million tokens cost
    // $0.10 input, $0.01 cached, $0.125 cache writes, $0.50 output.
    const U cost = t.input*100 + t.output*500 - t.cached*90 + t.writes*25;
    std::snprintf(buf, sizeof buf, "Est. USD     %llu.%06llu", cost / 1000000000, cost / 1000 % 1000000);
    text(12, y + 42, buf);
  };
  text(12, 48, "< Back");
  if (m.screen != Screen::chat) text(82, 48, title(m.screen));
  p.drawFastHLine(12, 70, 216, ink);
  switch (m.screen) {
    case Screen::chat: {
      if (m.busy) text(94, 48, provider);
      else {
        p.drawRect(82, 36, 68, 32, ink);
        text(91, 48, provider);
        for (int i=0; i<4; ++i) p.drawFastHLine(133+i, 50+i, 7-2*i, ink);
      }
      button(158, 36, 70, false, "History");
      if (!m.pages) {
        p.setTextSize(2);
        text(12, 119, "Ask anything");
        p.setTextSize(1);
        text(12, 149, "Type a question. Enter to send.");
        text(12, 165, "Backspace opens recent chats.");
        text(12, 190, "Tap provider above to switch.");
      } else for (unsigned i = 0; i < rows; ++i) {
        int y = 77 + 12*i;
        if (m.heading[i]) {
          p.fillRect(12, y-1, 25, 10, ink);
          p.setTextColor(paper);
          text(15, y, m.lines[i]);
          p.setTextColor(ink);
          p.drawFastHLine(42, y+4, 186, ink);
        } else text(14, y, m.lines[i]);
      }
      p.drawFastHLine(12, 224, 216, ink);
      text(12, 231, m.notice ? m.notice : m.busy ? "Waiting for answer..." :
                    !m.configured ? "Settings > AI to add a key" : linkName(m.route()));
      if (m.busy && m.linkStatus) text(198, 231, m.linkStatus);
      const size_t n = std::strlen(m.draft);
      const char* tail = m.draft + (n > 67 ? n - 67 : 0);
      std::snprintf(buf, sizeof buf, "%.34s", tail);
      text(12, 247, buf);
      if (std::strlen(tail) > 34) text(12, 259, tail + 34);
      if (m.reading) text(12, 247, "W/S to read. Enter to type.");
      else if (!m.busy && !n && m.pages > 1) text(12, 247, "Type or press Enter to read.");
      else if (!m.busy) p.print("_");
      button(12, 278, 40, false, "<");
      button(60, 278, 40, false, ">");
      if (m.pages) {
        std::snprintf(buf, sizeof buf, "%u/%u", m.page+1, m.pages);
        text(109, 290, buf);
      }
      button(162, 278, 66, true, m.busy ? "Stop" : "Send");
      break;
    }
    case Screen::recent:
      std::snprintf(buf, sizeof buf, "+ New %s chat", provider);
      row(77, 0, buf);
      for (unsigned i = 0; i < m.count; ++i) {
        button(12, 115 + 38*i, 172, m.focus == i+1, m.recent[i].title);
        button(188, 115 + 38*i, 40, false, "Del");
      }
      text(12, 306, m.notice ? m.notice : m.count ? "5 chats / 4 latest turns per chat" : "No saved chats");
      break;
    case Screen::confirm: case Screen::clearKey:
      std::snprintf(buf, sizeof buf, "Remove the %s key?", provider);
      text(12, 107, m.screen == Screen::confirm ? m.recent[m.editing].title : buf);
      text(12, 131, "This cannot be undone.");
      row(184, 0, "Cancel");
      row(224, 1, "Delete");
      break;
    case Screen::data:
      row(80, 0, m.dataOn ? "Mobile data     On" : "Mobile data     Off");
      row(120, 1, "Access point (APN)");
      std::snprintf(buf, sizeof buf, "%.34s", *m.apn ? m.apn : "Automatic APN");
      text(12, 174, buf);
      text(12, 196, !m.cellular ? "Cellular is off" : !m.dataOn ? "Off" : !m.registered ?
           "Waiting for network" : m.mobileUp ? "Data connected" : "LTE ready on demand");
      text(12, 232, "Wi-Fi takes priority.");
      if (m.notice) text(12, 264, m.notice);
      break;
    case Screen::apn:
      text(12, 100, "Leave empty for automatic APN.");
      text(12, 140, std::strlen(m.entry) > 34 ? m.entry + std::strlen(m.entry)-34 : m.entry);
      p.print("_");
      if (m.notice) text(12, 240, m.notice);
      button(12, 278, 216, true, "Save");
      break;
    case Screen::providers:
      for (unsigned i = 0; i < choices(m); ++i) {
        const int y = optionY + i*optionStep;
        if (m.focus == i) p.fillRect(12,y,216,optionHeight,ink);
        else p.drawRect(12,y,216,optionHeight,ink);
        p.setTextColor(m.focus == i ? paper : ink);
        p.setTextSize(2);
        text(22,y+9,i ? "Google Gemini" : "OpenAI");
        p.setTextSize(1);
        text(22,y+33,i ? "Gemini 3.1 Flash-Lite" : "GPT-6 Luna");
        if (i == unsigned(m.provider)) text(178,y+33,"In use");
        p.setTextColor(ink);
      }
      text(12, 207, "Keys and history stay separate.");
      text(12, 223, "Switching never sends a message.");
      if (m.fromChat && *m.draft) text(12, 239, "Your draft will move with you.");
      text(12, 263, "Google may use free-tier chats");
      text(12, 277, "to improve its products.");
      if (m.notice) text(12, 295, m.notice);
      break;
    case Screen::ai:
      if (!m.focus) p.fillRect(12,providerY,216,32,ink);
      else p.drawRect(12,providerY,216,32,ink);
      p.setTextColor(m.focus ? ink : paper);
      text(22,providerY+12,"Provider");
      text(google ? 126 : 168,providerY+12,google ? "Google Gemini  >" : "OpenAI  >");
      p.setTextColor(ink);
      std::snprintf(buf, sizeof buf, "%s   %s", google ? "Gemini 3.1 Flash-Lite" : "GPT-6 Luna",
                    m.configured ? "Key saved" : "No key");
      text(12, 116, buf);
      std::snprintf(buf, sizeof buf, "Month %04u-%02u (UTC)", unsigned(m.usage.period / 100), unsigned(m.usage.period % 100));
      text(12, 131, m.usageError ? "Usage storage error" : m.usage.period ? buf : "Waiting for network time");
      totals(m.usage.month, 144);
      row(aiActionY, 1, google ? "All-time usage" : "Rate limits and all-time usage");
      row(aiActionY + aiStep, 2, m.configured ? "Replace key by USB" : "Import key by USB");
      if (m.configured) row(aiActionY + 2*aiStep, 3, "Clear key");
      if (m.notice) text(12, 307, m.notice);
      break;
    case Screen::limits: {
      std::snprintf(buf, sizeof buf, "%s / All-time on this phone", provider);
      text(12, 83, buf);
      totals(m.usage.all, 101);
      if (google) {
        text(12, 180, "Free tier has usage limits.");
        text(12, 198, "Billed projects may incur charges.");
        text(12, 228, "Output includes thinking tokens.");
        break;
      }
      text(12, 170, "Limits at last request");
      auto rate = [&](int y, const char* label, const char* left, const char* max, const char* reset) {
        text(12, y, label);
        std::snprintf(buf, sizeof buf, "%.15s / %.15s", *left ? left : "--", *max ? max : "--");
        text(12, y+13, buf);
        std::snprintf(buf, sizeof buf, "Reset in %.23s", *reset ? reset : "--");
        text(12, y+26, buf);
      };
      rate(191, "Requests left", m.limits.requests, m.limits.requestMax, m.limits.resetRequests);
      rate(241, "Tokens left", m.limits.tokens, m.limits.tokenMax, m.limits.resetTokens);
      text(12, 300, "Credit balance in OpenAI Billing");
      break;
    }
    case Screen::importKey:
      std::snprintf(buf, sizeof buf, "Import %s key", provider);
      text(12, 82, buf);
      text(12, 104, "Connect a trusted USB computer.");
      text(12, 127, "Run tools/import_chat_key.py");
      if (google) text(12, 140, "with --provider gemini");
      text(12, 162, "Key stored without encryption.");
      text(12, 195, "Waiting for 60 seconds...");
      text(12, 231, "Back cancels.");
      break;
    default: break;
  }
}
}
