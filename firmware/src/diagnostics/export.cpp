#include "export.h"

#include <cstdio>
#include <cstring>

#include "../records/file.h"
#include "../records/wire.h"

namespace diagnostics {
records::Status exportSummary(records::Files& destination, uint8_t slot,
                              const ExportSummary& summary) {
  using records::Status;
  if (slot >= exportSlots) return Status::invalid;
  char output[exportMaxBytes];
  const int length = std::snprintf(
      output, sizeof(output),
      "atlas_diagnostics=1\nreset=%lu\nwake=%lu\nlog_dropped=%lu\n"
      "log_queue_peak=%lu\nheap_low_bytes=%lu\nfull_frame_max_us=%lu\n"
      "input_frame_max_us=%lu\nmodem_gap_max_us=%lu\n",
      static_cast<unsigned long>(summary.resetCode),
      static_cast<unsigned long>(summary.wakeCode),
      static_cast<unsigned long>(summary.dropped),
      static_cast<unsigned long>(summary.queuePeak),
      static_cast<unsigned long>(summary.heapLow),
      static_cast<unsigned long>(summary.maxFullFrameUs),
      static_cast<unsigned long>(summary.maxInputFrameUs),
      static_cast<unsigned long>(summary.maxModemGapUs));
  if (length < 0 || static_cast<size_t>(length) >= sizeof(output)) return Status::full;

  constexpr char staged[] = "diag.tmp";
  char target[] = "diag-0.txt";
  target[5] = static_cast<char>('0' + slot);
  records::detail::File file(destination);
  auto status = file.open(staged, true);
  if (status != Status::ok) return status;
  status = file.write(reinterpret_cast<const uint8_t*>(output), static_cast<size_t>(length));
  if (status != Status::ok) return status;
  status = file.close(true);
  if (status != Status::ok) return status;
  status = destination.publish(staged, target);
  if (status == Status::ok) file.published();
  return status;
}

records::Status verifyExport(records::Files& source, uint8_t slot) {
  using records::Status;
  if (slot >= exportSlots) return Status::invalid;
  char name[] = "diag-0.txt";
  name[5] += slot;
  int handle = -1;
  const auto opened = source.open(name, false, handle);
  if (opened != Status::ok) return opened;
  uint8_t bytes[exportMaxBytes];
  size_t size = 0;
  const auto read = source.read(handle, bytes, sizeof(bytes), size);
  const auto closed = source.close(handle, false);
  if (read != Status::ok) return read;
  if (closed != Status::ok) return closed;
  constexpr char header[] = "atlas_diagnostics=1\n";
  size_t offset = sizeof(header) - 1;
  if (size < offset || size >= sizeof(bytes) || std::memcmp(bytes, header, offset) != 0) {
    return Status::corrupt;
  }
  constexpr const char* fields[] = {"reset=", "wake=", "log_dropped=", "log_queue_peak=",
                                    "heap_low_bytes=", "full_frame_max_us=",
                                    "input_frame_max_us=", "modem_gap_max_us="};
  for (const char* field : fields) {
    const size_t length = std::strlen(field);
    if (size - offset < length || std::memcmp(bytes + offset, field, length) != 0) {
      return Status::corrupt;
    }
    offset += length;
    const size_t firstDigit = offset;
    uint32_t value = 0;
    while (offset < size && bytes[offset] >= '0' && bytes[offset] <= '9') {
      const uint32_t digit = bytes[offset++] - '0';
      if (value > (UINT32_MAX - digit) / 10) return Status::corrupt;
      value = value * 10 + digit;
    }
    if (offset == firstDigit || offset == size || bytes[offset++] != '\n') {
      return Status::corrupt;
    }
  }
  return offset == size ? Status::ok : Status::corrupt;
}
}
