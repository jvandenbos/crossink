#include <HalStorage.h>
#include <gtest/gtest.h>

#include "ReadingTrail.h"
#include "SentenceRange.h"
using namespace ReadingTrail;

TEST(ReadingTrailTest, FirstJumpWinsUntilAccepted) {
  Detour d;
  d.begin({});
  EXPECT_FALSE(d.active());
  d.begin({4, 5, 20, 0, 120});
  d.begin({2, 1, 30});
  ASSERT_TRUE(d.active());
  EXPECT_EQ(d.origin().offset, 120u);
  d.accept();
  EXPECT_FALSE(d.active());
}
TEST(ReadingTrailTest, ReadingOrderHonorsOffsetsAndExcludesTheCurrentPage) {
  const Place cutoff{2, 8, 9, 0, 100};
  EXPECT_FALSE(cutoff.before(cutoff));
  EXPECT_TRUE((Place{2, 11, 16, 0, 98}).before(cutoff));
  EXPECT_FALSE((Place{2, 1, 3, 0, 101}).before(cutoff));
  EXPECT_FALSE((Place{3, 0, 1}).before(cutoff));
}
TEST(ReadingTrailTest, BoundedRecentHistoryAndIndependentPinSurviveReopen) {
  Storage = {};
  History h;
  h.pin = {2, 5, 12, 0, 104};
  for (uint16_t i = 0; i < 180; ++i) {
    Place p{3, i, 200, 0, 100u * i, 15};
    h.record(p);
    h.record(p);
  }
  ASSERT_TRUE(h.save("/book"));
  History loaded;
  ASSERT_TRUE(loaded.load("/book", 4));
  ASSERT_EQ(loaded.count, 96);
  EXPECT_EQ(loaded.recent(95).page, 84);
  EXPECT_EQ(loaded.recent(0).page, 179);
  EXPECT_EQ(loaded.pin.offset, 104u);
  Storage.shortWrite = true;
  h.pin.page = 6;
  EXPECT_FALSE(h.save("/book"));
  ASSERT_TRUE(loaded.load("/book", 4));
  EXPECT_EQ(loaded.pin.page, 5);
  EXPECT_EQ(Storage.openHandles, 0);
}
TEST(ReadingTrailTest, RecoverDamagedHistoryOnNextWrite) {
  Storage = {};
  History h;
  ASSERT_TRUE(h.save("/book"));
  auto& bytes = Storage.files.at("/book/reading-trail.bin");
  bytes[6] = 255;
  ASSERT_TRUE(h.load("/book", 1));
  EXPECT_EQ(h.count, 0);
  EXPECT_EQ(h.next, 0);
  bytes.resize(10);
  ASSERT_TRUE(h.load("/book", 1));
  EXPECT_EQ(h.count, 0);
  h.record({0, 2, 5, 0, 0, 12});
  ASSERT_TRUE(h.save("/book"));
  History fresh;
  ASSERT_TRUE(fresh.load("/book", 1));
  EXPECT_EQ(fresh.count, 1);
  EXPECT_EQ(Storage.openHandles, 0);
}
TEST(ReadingTrailTest, MatchInsensitiveAsciiAndPreserveUtf8) {
  EXPECT_EQ(excerpt("Alice met Nell.", "nELL"), "Alice met Nell.");
  EXPECT_TRUE(excerpt("Last page", "").empty());
  EXPECT_TRUE(excerpt("First page", "second").empty());
  EXPECT_EQ(excerpt("雪雪雪雪雪雪雪雪雪 Alice", "Alice"), "雪雪雪 Alice");
}
TEST(ReadingTrailTest, SentenceStaysOnPageInParagraphAndCell) {
  struct Word {
    std::string_view text;
    int pageIdx = 0;
    int tableSelection = 0;
    bool paragraphStart = false;
  };
  const Word words[] = {{"Previously.”"}, {"Alice"},           {"was"},         {"here!"},
                        {"One"},          {"Two", 0, 0, true}, {"Three", 0, 1}, {"Four", 1, 1}};
  for (int i = 0; i < 8; ++i) {
    int first = i, last = i;
    SentenceRange::expand(
        first, last, 8, [&](int n) -> const Word& { return words[n]; }, [](const Word& w) { return w.text; });
    EXPECT_EQ(first, i >= 1 && i <= 3 ? 1 : i);
    EXPECT_EQ(last, i >= 1 && i <= 3 ? 3 : i);
  }
  EXPECT_TRUE(SentenceRange::endsSentence("終わり。」"));
  EXPECT_FALSE(SentenceRange::endsSentence("3.14"));
}
