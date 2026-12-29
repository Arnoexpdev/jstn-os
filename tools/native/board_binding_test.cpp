// Frozen accepted board contract: accidental pin changes can damage hardware.
// This board-only target is intentionally outside the portable component graph.
#include "platform/board.h"

static_assert(board::i2cSda == 13, "Accepted T-Deck Pro i2cSda changed");
static_assert(board::i2cScl == 14, "Accepted T-Deck Pro i2cScl changed");
static_assert(board::keyboardInterrupt == 15, "Accepted T-Deck Pro keyboardInterrupt changed");
static_assert(board::spiSck == 36, "Accepted T-Deck Pro spiSck changed");
static_assert(board::spiMosi == 33, "Accepted T-Deck Pro spiMosi changed");
static_assert(board::spiMiso == 47, "Accepted T-Deck Pro spiMiso changed");
static_assert(board::displayCs == 34, "Accepted T-Deck Pro displayCs changed");
static_assert(board::displayDc == 35, "Accepted T-Deck Pro displayDc changed");
static_assert(board::displayReset == 16, "Accepted T-Deck Pro displayReset changed");
static_assert(board::displayBusy == 37, "Accepted T-Deck Pro displayBusy changed");
static_assert(board::displayWidth == 240, "Accepted T-Deck Pro displayWidth changed");
static_assert(board::displayHeight == 320, "Accepted T-Deck Pro displayHeight changed");
static_assert(board::touchReset == 38, "Accepted T-Deck Pro touchReset changed");
static_assert(board::touchInterrupt == 12, "Accepted T-Deck Pro touchInterrupt changed");
static_assert(board::loRaCs == 3, "Accepted T-Deck Pro loRaCs changed");
static_assert(board::loRaReset == 4, "Accepted T-Deck Pro loRaReset changed");
static_assert(board::cellularRi == 7, "Accepted T-Deck Pro cellularRi changed");
static_assert(board::cellularDtr == 8, "Accepted T-Deck Pro cellularDtr changed");
static_assert(board::cellularEnable == 41, "Accepted T-Deck Pro cellularEnable changed");
static_assert(board::cellularPowerKey == 40, "Accepted T-Deck Pro cellularPowerKey changed");
static_assert(board::cellularUartRx == 11, "Accepted T-Deck Pro cellularUartRx changed");
static_assert(board::cellularUartTx == 10, "Accepted T-Deck Pro cellularUartTx changed");
static_assert(board::sdCs == 48, "Accepted T-Deck Pro sdCs changed");

int main() { return 0; }
