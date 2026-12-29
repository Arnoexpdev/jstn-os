#include <cassert>
#include "../src/cellular/transaction.h"

int main() {
  using namespace cellular;
  Transaction uart;
  assert(uart.line("OK") == Route::ignored);
  assert(uart.begin(Owner::session));
  assert(!uart.begin(Owner::sms, true));
  assert(uart.line("+CMTI: \"SM\",1") == Route::smsNotice);
  assert(uart.line("+CMT: header") == Route::ignored);
  assert(uart.line("OK") == Route::ignored && uart.owner() == Owner::session);
  assert(uart.line("+CMT: header") == Route::ignored);
  assert(uart.line("RING") == Route::ignored && uart.owner() == Owner::session);
  assert(uart.line("OK") == Route::session);
  assert(uart.begin(Owner::sms, true));
  assert(uart.line("OK") == Route::ignored);
  assert(uart.line("+CTZV: +22,26/12/16,20:40:59") == Route::timeNotice);
  assert(uart.owner() == Owner::sms);
  assert(uart.line("+CMT: header") == Route::ignored);
  assert(uart.line("+CTZV: +22,26/12/16,20:40:59") == Route::ignored);
  assert(uart.acceptPrompt());
  assert(!uart.acceptPrompt());
  assert(uart.line("RING") == Route::voice);
  assert(uart.line("+CLCC: 1,1,4,0,0") == Route::voice);
  assert(uart.line("NO CARRIER") == Route::voice);
  assert(uart.line("VOICE CALL: END: 000017") == Route::voice);
  assert(uart.owner() == Owner::sms);
  assert(uart.line("+CMGS: 7") == Route::sms);
  assert(uart.line("OK") == Route::sms && uart.owner() == Owner::idle);
  assert(uart.begin(Owner::sms, true));
  assert(uart.line("+CMS ERROR: 500") == Route::sms);
  assert(uart.begin(Owner::voice));
  assert(!uart.begin(Owner::sms));
  assert(uart.line("+CMTI: \"SM\",2") == Route::smsNotice);
  assert(uart.line("+CLCC: 1,0,0,0,0") == Route::voice && uart.owner() == Owner::voice);
  assert(uart.line("OK") == Route::voiceReply && uart.owner() == Owner::idle);
  assert(uart.begin(Owner::voice));
  assert(uart.line("+CME ERROR: 3") == Route::voiceReply && uart.owner() == Owner::idle);
  uart.reset();
  assert(!uart.acceptPrompt());
  assert(uart.line("OK") == Route::ignored);
}
