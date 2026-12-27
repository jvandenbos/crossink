#pragma once

#include <string_view>

namespace SentenceRange {
// A bounded, page-local approximation for clipping. Stay inside the paragraph
// and table cell, even when the previous sentence started on another page.
inline bool endsSentence(std::string_view text) {
  constexpr std::string_view closers[] = {"\"", "'", ")", "]", "”", "’", "»", "」", "』"};
  constexpr std::string_view stops[] = {".", "!", "?", "…", "。", "！", "？", "؟", "।"};
  const auto endsWith = [&text](std::string_view s) {
    return text.size() >= s.size() && text.substr(text.size() - s.size()) == s;
  };
  while (!text.empty()) {
    bool removed = false;
    for (auto s : closers) {
      if (endsWith(s)) {
        text.remove_suffix(s.size());
        removed = true;
        break;
      }
    }
    if (!removed) break;
  }
  for (auto s : stops)
    if (endsWith(s)) return true;
  return false;
}

template <typename WordAt, typename TextOf>
void expand(int& first, int& last, int count, WordAt wordAt, TextOf textOf) {
  const auto joins = [&](int i) {
    const auto& a = wordAt(i);
    const auto& b = wordAt(i + 1);
    return a.pageIdx == b.pageIdx && a.tableSelection == b.tableSelection && !b.paragraphStart &&
           !endsSentence(textOf(a));
  };
  while (first > 0 && joins(first - 1)) --first;
  while (last + 1 < count && joins(last)) ++last;
}
}  // namespace SentenceRange
