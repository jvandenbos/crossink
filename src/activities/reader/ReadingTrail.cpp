#include "ReadingTrail.h"

#include <HalStorage.h>
#include <Logging.h>
#include <OwnedFileSwap.h>

#include <algorithm>
#include <cstring>

namespace ReadingTrail {
void History::record(const Place place) {
  if (!place.valid() || !place.fingerprint) return;
  if (count && recent(0).spine == place.spine && recent(0).page == place.page &&
      recent(0).fingerprint == place.fingerprint)
    return;
  entries[next] = place;
  next = (next + 1) % capacity;
  if (count < capacity) ++count;
}

bool History::load(const std::string& cache, int spines) {
  const auto path = cache + "/reading-trail.bin";
  if (!OwnedFileSwap::recover(path)) return false;
  if (!Storage.exists(path.c_str())) return true;
  FsFile f;
  if (!Storage.openFileForRead("TRAIL", path, f)) return false;
  const bool expectedSize = f.size() == sizeof(*this);
  const bool read = expectedSize && f.read(this, sizeof(*this)) == static_cast<int>(sizeof(*this));
  if (!f.close() || (expectedSize && !read)) return false;  // Never overwrite after an I/O error.
  const auto reset = [this]() {
    LOG_ERR("TRAIL", "Ignoring stale or damaged history");
    // Avoid a second full History on the reader task's stack.
    magic = 0x314C5254;
    count = next = 0;
    pin = {};
    entries.fill({});
    return true;
  };
  if (!read || magic != 0x314C5254 || count > capacity || next >= capacity ||
      (count != capacity && next != count))
    return reset();
  if (!pin.valid() || pin.spine >= spines) pin = {};
  for (unsigned i = 0; i < count; ++i) {
    if (!entries[i].valid() || entries[i].spine >= spines || !entries[i].fingerprint) {
      const Place saved = pin;
      reset();
      pin = saved;
      break;
    }
  }
  return true;
}

bool History::save(const std::string& cache) const {
  return OwnedFileSwap::save("TRAIL", cache + "/reading-trail.bin", reinterpret_cast<const uint8_t*>(this),
                             sizeof(*this));
}

std::string excerpt(const std::string_view text, const std::string_view query) {
  if (query.empty() || query.size() > 64 || text.empty()) return {};
  const auto fold = [](unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 32 : int(c); };
  const auto match = std::search(text.begin(), text.end(), query.begin(), query.end(),
                                 [&](char a, char b) { return fold(a) == fold(b); });
  if (match == text.end()) return {};
  const size_t pos = match - text.begin();
  size_t start = pos > 12 ? pos - 12 : 0;
  while (start < pos && (text[start] & 0xc0) == 0x80) ++start;
  size_t end = std::min(text.size(), pos + query.size() + 22);
  while (end < text.size() && (text[end] & 0xc0) == 0x80) --end;
  return std::string(text.substr(start, end - start));
}
}  // namespace ReadingTrail
