#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Bounded per-book history. Only coordinates and a page fingerprint reach the card.
// Page text is read on demand from an existing layout and must still match.
namespace ReadingTrail {
struct Place {
  uint16_t spine = 0;
  uint16_t page = 0;
  uint16_t pages = 0;
  uint16_t reserved = 0;
  uint32_t offset = UINT32_MAX;
  uint32_t fingerprint = 0;
  bool valid() const { return page < pages; }
  bool before(const Place& other) const {
    if (spine != other.spine) return spine < other.spine;
    if (offset != UINT32_MAX && other.offset != UINT32_MAX) return offset < other.offset;
    return page < other.page;
  }
};

class Detour {
  std::optional<Place> start;

 public:
  bool active() const { return start.has_value(); }
  void begin(Place from) {
    if (!start && from.valid()) start = from;
  }
  void accept() { start.reset(); }
  const Place& origin() const { return *start; }
};

struct History {
  static constexpr uint16_t capacity = 96;
  uint32_t magic = 0x314C5254;  // TRL1
  uint16_t count = 0;
  uint16_t next = 0;
  Place pin;
  std::array<Place, capacity> entries{};
  void record(Place place);
  const Place& recent(unsigned index) const { return entries[(next + capacity - 1 - index) % capacity]; }
  bool load(const std::string& cache, int spines);
  bool save(const std::string& cache) const;
};
static_assert(sizeof(History) == 1560);
std::string excerpt(std::string_view text, std::string_view query);
}  // namespace ReadingTrail
