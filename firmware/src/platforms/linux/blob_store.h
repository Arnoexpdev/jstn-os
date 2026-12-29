#pragma once
#include "private_files.h"
#include "../../os/hal/blob_store.h"

namespace hoststorage {
// Explicit single-owner binding, no default path or implicit fallback.
// The provider must outlive its binding; pass nullptr before destroying it.
bool bindBlobFiles(PrivateFiles* files);
}
