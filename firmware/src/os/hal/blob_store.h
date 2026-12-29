#pragma once

#include "storage_capacity.h"

namespace storage {
enum class ReadResult { ok, missing, error };

// Existing keyed-blob contract; implementation is selected by the final link.
// On success, size is the number of bytes copied into the caller's buffer.
ReadResult read(const char* key, void* data, size_t& size);
bool write(const char* key, const void* data, size_t size);
Capacity capacity();
}
