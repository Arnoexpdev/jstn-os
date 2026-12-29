#include "wake_reconciliation.h"

namespace cellular {
ReconcileResult reconcileWake(WakeReconState& state, uint32_t riEdges,
                              uint32_t keyEvents, uint32_t inboxRevision) {
  const bool riChanged = riEdges != state.riEdges;
  const bool keyChanged = keyEvents != state.keyEvents;
  state.riEdges = riEdges;
  state.keyEvents = keyEvents;
  if (riChanged || keyChanged) state.wakePending = true;
  if (state.storageError) return ReconcileResult::storageError;
  if (inboxRevision != state.inboxRevision) {
    state.inboxRevision = inboxRevision;
    state.wakePending = true;
    if (state.storageBusy) return ReconcileResult::inboxPending;
  }
  if (state.callActive || state.userInput || state.storageBusy || riChanged || keyChanged) {
    return ReconcileResult::resleepBlocked;
  }
  state.wakePending = false;
  return ReconcileResult::idle;
}

bool permitResleep(const WakeReconState& state) {
  return !state.callActive && !state.userInput && !state.storageBusy &&
         !state.storageError && !state.wakePending;
}
}
