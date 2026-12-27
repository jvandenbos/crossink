#include "BookOrbitSyncMarkerFile.h"

#include <BookOrbitCredentialStore.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstdio>

namespace BookOrbitSyncMarkerFile {
namespace {
// File name v2 scopes the unchanged BOSY record. A moved state directory may
// contain the previous edition's marker, so the directory participates too.
// FNV-1a with a zero separator after every field, including the last one.
std::string markerPath(const std::string& bookStateDir) {
  const std::string server = BOOKORBIT_STORE.getBaseUrl();
  const std::string& user = BOOKORBIT_STORE.getUsername();
  if (server.empty() || user.empty() || bookStateDir.empty()) return {};
  uint64_t scope = 14695981039346656037ULL;
  for (const std::string* field : {&server, &user, &bookStateDir}) {
    for (const unsigned char byte : *field) {
      scope ^= byte;
      scope *= 1099511628211ULL;
    }
    scope *= 1099511628211ULL;
  }
  char suffix[48];
  snprintf(suffix, sizeof(suffix), "/bookorbit_sync_v2_%016llx.bin", static_cast<unsigned long long>(scope));
  return bookStateDir + suffix;
}
}  // namespace

BookOrbitSmartSync::Marker read(const std::string& bookStateDir) {
  const std::string path = markerPath(bookStateDir);
  if (path.empty()) return {};
  FsFile file;
  if (!Storage.openFileForRead("BookOrbit", path.c_str(), file)) return {};
  uint8_t raw[BookOrbitSmartSync::MARKER_SIZE];
  const int length = file.read(raw, sizeof(raw));
  file.close();
  if (length <= 0) return {};
  return BookOrbitSmartSync::decodeMarker(raw, static_cast<size_t>(length));
}

void write(const std::string& bookStateDir, const int64_t timestamp, const BookOrbitSmartSync::Position& position) {
  if (timestamp <= 0) return;  // nothing learned; keep whatever history exists
  const std::string path = markerPath(bookStateDir);
  if (path.empty()) return;
  FsFile file;
  if (!Storage.openFileForWrite("BookOrbit", path, file)) {
    LOG_ERR("BookOrbit", "Could not write sync marker %s", path.c_str());
    return;
  }
  uint8_t raw[BookOrbitSmartSync::MARKER_SIZE];
  BookOrbitSmartSync::encodeMarker(BookOrbitSmartSync::makeMarker(timestamp, position), raw);
  const bool ok = file.write(raw, sizeof(raw)) == sizeof(raw);
  const bool closed = file.close();
  if (!ok || !closed) {
    // What a short write leaves behind could still read as a date without its
    // position; removing it degrades to "unknown" instead.
    LOG_ERR("BookOrbit", "Short write on sync marker %s", path.c_str());
    Storage.remove(path.c_str());
  }
}

}  // namespace BookOrbitSyncMarkerFile
