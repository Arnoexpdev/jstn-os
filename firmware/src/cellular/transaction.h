#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cellular {
enum class Owner { idle, session, sms, voice, data };
enum class Route { ignored, session, sms, smsNotice, voice, voiceReply, timeNotice, data };

class Transaction {
 public:
  bool begin(Owner owner, bool prompt = false) {
    if (owner == Owner::idle || owner_ != Owner::idle) return false;
    owner_ = owner;
    prompt_ = prompt;
    return true;
  }

  bool acceptPrompt() {
    if (owner_ != Owner::sms || !prompt_) return false;
    prompt_ = false;
    return true;
  }

  Route line(const char* text) {
    if (skipPayload_) {
      skipPayload_ = false;
      return Route::ignored;
    }
    if (prefix(text, "+CTZV:")) return Route::timeNotice;
    if (prefix(text, "+CMTI:")) return Route::smsNotice;
    if (prefix(text, "+CMT:") || prefix(text, "+CDS:")) {
      skipPayload_ = true;
      return Route::ignored;
    }
    if (std::strcmp(text, "NORMAL POWER DOWN") == 0) return Route::session;
    if (prefix(text, "+CLIP:") || prefix(text, "+CRING:") || prefix(text, "+CLCC:") ||
        prefix(text, "VOICE CALL: END:") ||
        std::strcmp(text, "RING") == 0 || std::strcmp(text, "NO CARRIER") == 0 ||
        std::strcmp(text, "BUSY") == 0 || std::strcmp(text, "NO ANSWER") == 0 ||
        std::strcmp(text, "NO DIALTONE") == 0) {
      return Route::voice;
    }
    if (owner_ == Owner::idle) return Route::ignored;
    const auto route = owner_ == Owner::data ? Route::data : owner_ == Owner::voice ? Route::voiceReply :
                       owner_ == Owner::session ? Route::session : Route::sms;
    const bool ok = std::strcmp(text, "OK") == 0;
    if (prompt_ && ok) return Route::ignored;
    if (ok || std::strcmp(text, "ERROR") == 0 || prefix(text, "+CME ERROR:") ||
        prefix(text, "+CMS ERROR:")) {
      release();
    }
    return route;
  }

  Owner owner() const { return owner_; }
  void release() { owner_ = Owner::idle; prompt_ = false; }
  void reset() { release(); skipPayload_ = false; }

 private:
  static bool prefix(const char* value, const char* expected) {
    return std::strncmp(value, expected, std::strlen(expected)) == 0;
  }

  Owner owner_ = Owner::idle;
  bool prompt_ = false;
  bool skipPayload_ = false;
};
}
