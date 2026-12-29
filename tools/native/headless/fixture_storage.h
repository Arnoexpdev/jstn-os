#pragma once

#include <cstddef>

// In-memory synthetic legacy blob provider, explicitly linked by fixture targets.
namespace fixture {
void failWrites(bool fail);
void failReads(bool fail);
void corruptContacts();
size_t blobCount();
}
