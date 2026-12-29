#pragma once

#include "../settings/settings.h"
#include "files.h"

namespace records {
enum class MigrationStage {
  marker, legacyContacts, legacyMessages, legacyPreferences, contacts, messages
};

struct MigrationInfo {
  uint32_t contactCount = 0;
  uint32_t messageCount = 0;
  settings::Values preferences;
};

struct MigrationResult {
  Status status;
  MigrationStage stage;
  bool alreadyCommitted;
};

Status readMigration(Files& files, MigrationInfo& info);

// Run under the sole storage owner before apps, radios, or SMS processing
// can mutate the legacy source. The destination is a mounted LittleFS volume
// selected by the caller. This function never writes to NVS.
MigrationResult migrateLegacy(Files& files, MigrationInfo& info);
}
