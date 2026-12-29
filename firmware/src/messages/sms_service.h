#pragma once

#include "history.h"
#include "sms_pdu.h"
#include "sms_records.h"

namespace messages {
enum class SendResult { idle, pending, sent, failed, uncertain, storeError };

struct SmsTransport {
  void (*command)(const char*);
  void (*submit)(const char*);
  void (*restart)();
};

class SmsService {
 public:
  SmsService(History& history, const char* key, SmsTransport transport, bool inboxEnabled = false,
             bool scanBothStores = false)
      : history_(&history), key_(key), transport_(transport), inboxEnabled_(inboxEnabled),
        scanBothStores_(scanBothStores) {}
  SmsService(SmsRecords& records, SmsTransport transport, bool inboxEnabled = false,
             bool scanBothStores = false)
      : records_(&records), transport_(transport), inboxEnabled_(inboxEnabled),
        scanBothStores_(scanBothStores) {}
  bool setPeer(const char* address, const char* national = nullptr);
  bool requestSend(const char* recipient, const char* text);
  bool active() const { return step_ != Step::idle; }
  void restoreSettings();
  void checkInbox(uint64_t since, uint32_t now);
  bool inboxCheckScheduled() const { return checkInbox_; }
  unsigned inboxChecks() const { return inboxChecks_; }
  unsigned inboxRecords() const { return inboxRecords_; }
  int restoreResult() const { return restoreResult_; }
  bool ready() const { return configured_ && registered_; }
  bool waitingForPrompt() const { return step_ == Step::prompt; }
  SendResult sendResult() const { return sendResult_; }
  ChangeResult receiveResult() const { return receiveResult_; }
  unsigned received() const { return received_; }
  unsigned duplicates() const { return duplicates_; }
  unsigned notifications() const { return notifications_; }
  unsigned decoded() const { return decoded_; }
  unsigned unmatched() const { return unmatched_; }
  void modemStopped();
  void poll(uint32_t now, bool available, bool registered);
  void line(const char* line, uint32_t now);
  void prompt(uint32_t now);

 private:
  enum class Step { idle, getMemory, getFormat, getIndications, memory, format, indications,
                    read, scan, scanSelect, scanOther, scanRestore,
                    prompt, sending, restoreIndications, restoreFormat, restoreMemory };
  void command(Step step, const char* command, uint32_t now, uint32_t limit = 2500);
  void finishSend(SendResult result);
  void acceptDelivery(bool fromInbox = false);
  void configure(uint32_t now);
  void configureFormat(uint32_t now);
  void restoreFormat(uint32_t now);
  void finishRestore(int result);
  void queue(unsigned index);
  void recover(uint32_t now);
  void receiveIndication(const char* line);

  History* history_ = nullptr;
  const char* key_ = nullptr;
  SmsRecords* records_ = nullptr;
  SmsTransport transport_;
  const bool inboxEnabled_;
  const bool scanBothStores_ = false;
  bool scanMemoryChanged_ = false;
  Step step_ = Step::idle;
  uint32_t deadline_ = 0;
  uint32_t configureAfter_ = 0;
  bool configured_ = false;
  bool registered_ = false;
  bool accepted_ = false;
  bool hasDelivery_ = false;
  size_t deliveryLength_ = 0;
  Message delivery_;
  SubmitPdu submit_;
  uint32_t sendId_ = 0;
  SendResult sendResult_ = SendResult::idle;
  ChangeResult receiveResult_ = ChangeResult::missing;
  unsigned received_ = 0;
  unsigned duplicates_ = 0;
  unsigned notifications_ = 0;
  unsigned inboxChecks_ = 0;
  unsigned inboxRecords_ = 0;
  uint64_t inboxSince_ = 0;
  uint32_t inboxAt_ = 0;
  bool checkInbox_ = false;
  unsigned decoded_ = 0;
  unsigned unmatched_ = 0;
  unsigned reading_ = 0;
  unsigned pending_[16]{};
  size_t pendingCount_ = 0;
  char peer_[addressCapacity]{};
  char nationalPeer_[addressCapacity]{};
  char originalStorage_[3]{};
  char receiveStorage_[3]{};
  int originalFormat_ = -1;
  char originalIndications_[32]{};
  bool settingsCaptured_ = false;
  bool settingsDirty_ = false;
  int restoreResult_ = 0;
};
}
