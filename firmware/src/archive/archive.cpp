#include "archive.h"

#include <cstdio>
#include <cstring>

#include "../records/file.h"
#include "../records/wire.h"

namespace {
using namespace archive;
using records::detail::checksum;
using records::detail::File;
using records::detail::get32;
using records::detail::put32;

constexpr char kJournal[] = "archive.jrn";
constexpr char kJournalTemp[] = "archive.tmp";
constexpr uint32_t kSignature = 0x01435253;
constexpr uint32_t kJournalSignature = 0x014a5241;
constexpr size_t kHeaderSize = 24;

bool valid(const Batch& batch) {
  return batch.id != 0 && batch.media != 0 && batch.count > 0 && batch.count <= maxBatch;
}

bool same(const Batch& a, const Batch& b) {
  return a.id == b.id && a.media == b.media && a.count == b.count;
}

Status checkMedia(const Batch& batch, uint32_t actual) {
  if (!valid(batch)) return Status::invalid;
  if (!actual) return Status::unavailable;
  return batch.media == actual ? Status::ok : Status::conflict;
}

void name(char (&output)[16], uint32_t id, bool temporary) {
  std::snprintf(output, sizeof(output), "%08lx.%s", static_cast<unsigned long>(id),
                temporary ? "tmp" : "arc");
}

Status writeHeader(File& file, const Batch& batch, uint32_t signature, uint32_t tag) {
  uint8_t bytes[kHeaderSize];
  put32(bytes, signature);
  put32(bytes + 4, batch.id);
  put32(bytes + 8, batch.media);
  put32(bytes + 12, batch.count);
  put32(bytes + 16, tag);
  put32(bytes + 20, checksum(bytes, 20));
  return file.write(bytes, sizeof(bytes));
}

Status readHeader(File& file, uint32_t signature, Batch& batch, uint32_t& tag) {
  uint8_t bytes[kHeaderSize];
  const auto status = file.read(bytes, sizeof(bytes));
  if (status != Status::ok) return status;
  if (get32(bytes) != signature || get32(bytes + 20) != checksum(bytes, 20)) return Status::corrupt;
  batch.id = get32(bytes + 4);
  batch.media = get32(bytes + 8);
  batch.count = get32(bytes + 12);
  tag = get32(bytes + 16);
  return valid(batch) ? Status::ok : Status::corrupt;
}

Status openArchive(File& file, const Batch& expected) {
  char leaf[16];
  name(leaf, expected.id, false);
  const auto opened = file.open(leaf);
  if (opened != Status::ok) return opened;
  Batch actual;
  uint32_t tag = 0;
  const auto status = readHeader(file, kSignature, actual, tag);
  if (status != Status::ok) return status;
  return same(actual, expected) && tag == 0 ? Status::ok : Status::conflict;
}

Status writeItem(File& file, const Item& item) {
  uint8_t bytes[12 + maxPayload];
  put32(bytes, item.id);
  put32(bytes + 4, item.size);
  std::memcpy(bytes + 8, item.bytes, item.size);
  put32(bytes + 8 + item.size, checksum(bytes, 8 + item.size));
  return file.write(bytes, 12 + item.size);
}

Status readItem(File& file, uint32_t previous, Item& item) {
  uint8_t bytes[12 + maxPayload];
  auto status = file.read(bytes, 8);
  if (status != Status::ok) return status;
  item.id = get32(bytes);
  item.size = get32(bytes + 4);
  if (item.id <= previous || item.size == 0 || item.size > maxPayload) return Status::corrupt;
  status = file.read(bytes + 8, item.size + 4);
  if (status != Status::ok) return status;
  if (get32(bytes + 8 + item.size) != checksum(bytes, 8 + item.size)) return Status::corrupt;
  std::memcpy(item.bytes, bytes + 8, item.size);
  return Status::ok;
}
}

namespace archive {
Status Archive::pending(Batch& batch, State& state) {
  File journal(internal_);
  auto status = journal.open(kJournal);
  if (status != Status::ok) return status;
  uint32_t tag;
  status = readHeader(journal, kJournalSignature, batch, tag);
  if (status != Status::ok) return status;
  if (tag < uint32_t(State::prepared) || tag > uint32_t(State::reclaimed)) return Status::corrupt;
  status = journal.end();
  if (status != Status::ok) return status;
  state = static_cast<State>(tag);
  return journal.close(false);
}

Status Archive::save(const Batch& batch, State state) {
  File stage(internal_);
  auto status = stage.open(kJournalTemp, true);
  if (status != Status::ok) return status;
  status = writeHeader(stage, batch, kJournalSignature, uint32_t(state));
  if (status != Status::ok) return status;
  status = stage.close(true);
  if (status != Status::ok) return status;
  status = internal_.publish(kJournalTemp, kJournal);
  if (status == Status::ok) stage.published();
  return status;
}

Status Archive::verify(const Batch& batch, bool compareSource) {
  File file(card_);
  auto status = openArchive(file, batch);
  if (status != Status::ok) return status;
  uint32_t previous = 0;
  for (uint32_t i = 0; i < batch.count; ++i) {
    Item stored;
    status = readItem(file, previous, stored);
    if (status != Status::ok) return status;
    previous = stored.id;
    if (!compareSource) continue;
    Item source;
    status = source_.item(batch, i, source);
    if (status != Status::ok) return status == Status::missing ? Status::conflict : status;
    if (source.id != stored.id || source.size != stored.size ||
        std::memcmp(source.bytes, stored.bytes, stored.size) != 0) return Status::conflict;
  }
  status = file.end();
  return status == Status::ok ? file.close(false) : status;
}

Status Archive::copy(const Batch& batch, uint32_t mountedMedia) {
  auto status = checkMedia(batch, mountedMedia);
  if (status != Status::ok) return status;
  Batch last;
  State state;
  const auto journal = pending(last, state);
  if (journal != Status::ok && journal != Status::missing) return journal;
  if (journal == Status::ok && same(batch, last) && state != State::prepared) {
    return verify(batch, false);
  }
  if (journal == Status::ok && !same(batch, last) &&
      (state != State::reclaimed || batch.id <= last.id)) return Status::conflict;

  if (journal == Status::missing || !same(batch, last)) {
    status = save(batch, State::prepared);
    if (status != Status::ok) return status;
  }
  status = verify(batch, true);
  if (status == Status::ok) return save(batch, State::committed);
  if (status != Status::missing) return status;

  char staged[16], target[16];
  name(staged, batch.id, true);
  name(target, batch.id, false);
  File out(card_);
  status = out.open(staged, true);
  if (status != Status::ok) return status;
  status = writeHeader(out, batch, kSignature, 0);
  if (status != Status::ok) return status;
  uint32_t previous = 0;
  for (uint32_t i = 0; i < batch.count; ++i) {
    Item source;
    status = source_.item(batch, i, source);
    if (status != Status::ok) return status;
    if (source.id <= previous || source.size == 0 || source.size > maxPayload) return Status::invalid;
    previous = source.id;
    status = writeItem(out, source);
    if (status != Status::ok) return status;
  }
  status = out.close(true);
  if (status != Status::ok) return status;
  status = card_.publish(staged, target);
  if (status != Status::ok) return status;
  out.published();
  status = verify(batch, true);
  return status == Status::ok ? save(batch, State::committed) : status;
}

Status Archive::reclaim(const Batch& batch, uint32_t mountedMedia) {
  auto status = checkMedia(batch, mountedMedia);
  if (status != Status::ok) return status;
  Batch last;
  State state;
  status = pending(last, state);
  if (status != Status::ok) return status;
  if (!same(batch, last) || state == State::prepared) return Status::conflict;
  if (state == State::reclaimed) return verify(batch, false);
  bool retired = false;
  status = source_.retired(batch, retired);
  if (status != Status::ok) return status;
  status = verify(batch, !retired);
  if (status != Status::ok) return status;
  if (!retired) {
    status = source_.retire(batch);
    if (status != Status::ok) return status;
  }
  return save(batch, State::reclaimed);
}

Status Archive::page(const Batch& batch, uint32_t mountedMedia, uint32_t after, Page& output) {
  output.count = 0;
  output.next = after;
  output.more = false;
  auto status = checkMedia(batch, mountedMedia);
  if (status != Status::ok) return status;
  Batch last;
  State state;
  status = pending(last, state);
  if (status != Status::ok) return status;
  if (batch.id > last.id || (batch.id == last.id && (!same(batch, last) || state == State::prepared))) {
    return Status::conflict;
  }
  File file(card_);
  status = openArchive(file, batch);
  if (status != Status::ok) return status;
  uint32_t previous = 0;
  for (uint32_t i = 0; i < batch.count; ++i) {
    Item item;
    status = readItem(file, previous, item);
    if (status != Status::ok) break;
    previous = item.id;
    if (item.id <= after) continue;
    if (output.count == maxPage) {
      output.more = true;
    } else {
      output.items[output.count++] = item;
      output.next = item.id;
    }
  }
  if (status == Status::ok) status = file.end();
  if (status == Status::ok) status = file.close(false);
  if (status != Status::ok) {
    output.count = 0;
    output.next = after;
    output.more = false;
  }
  return status;
}
}
