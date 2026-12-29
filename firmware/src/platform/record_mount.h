#pragma once

// ESP-only setup operation, called by the existing sole storage owner.
// Does not run migration, open a Store, or publish readiness.
namespace record_mount {
bool mount();
}
