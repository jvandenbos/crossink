#pragma once

#include <cstdint>
#include <string>

class ZipFile {
 public:
  explicit ZipFile(const std::string& path) : old_(path.ends_with(".old")) {}
  struct EntryTarget {
    uint64_t hash;
    uint16_t len;
    uint16_t index;
    const char* href;
  };
  struct EntryIdentity {
    uint32_t crc32;
    bool found;
  };
  static uint64_t fnvHash64(const char*, size_t) { return 1; }
  int fillEntryIdentities(const EntryTarget*, size_t, EntryIdentity* output, size_t) const {
    output[0] = {old_ ? 1u : 2u, true};
    return 1;
  }

 private:
  bool old_;
};
