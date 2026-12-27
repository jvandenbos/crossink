#include <BookOrbitAnnotationStore.h>
#include <BookOrbitBookmarkStore.h>
#include <BookmarkStore.h>
#include <ClippingStore.h>
#include <Epub.h>
#include <HalStorage.h>
#include <KOReaderDocumentId.h>
#include <gtest/gtest.h>

#include "util/BookCacheUtils.h"
#include "util/BookContentId.h"
#include "util/BookUpdateMigration.h"

namespace {
constexpr char BOOK[] = "/title.epub";
constexpr char BACKUP[] = "/title.epub.old";
bool hashOk, cacheOk, rewindOk, orphanOk;
}  // namespace

// The real migration runs against an in-memory card and two one-chapter editions.
std::string KOReaderDocumentId::calculate(const std::string&, uint32_t*) { return "old"; }
void BookContentId::forget(const std::string&) {}
std::string BookContentId::contentHash(const std::string&) { return hashOk ? "new" : ""; }
std::string BookContentId::stateDirNameForHash(const std::string& hash) { return "/state_" + hash; }
std::string BookContentId::bookStateDirName(const std::string& path) { return stateDirNameForHash(contentHash(path)); }
std::string BookmarkStore::storePathForHash(const std::string& hash) { return "/marks_" + hash; }
std::string ClippingStore::storePathForHash(const std::string& hash) { return "/clips_" + hash; }
bool BookOrbitAnnotationStore::rewindWatermark(const std::string&) { return rewindOk; }
bool BookOrbitBookmarkStore::rewindWatermark(const std::string&) { return rewindOk; }
bool clearBookCachePreservingUserState(const std::string&, bool) { return cacheOk; }
bool ClippingStore::markOrphanedChapters(const std::string&, const uint8_t* changed, size_t count) {
  return orphanOk && count == 1 && changed[0] == 1;
}

class BookUpdateMigrationTest : public testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    Storage.put(BACKUP, {42});
    hashOk = cacheOk = rewindOk = orphanOk = true;
  }
};

TEST_F(BookUpdateMigrationTest, RestoresOnlyCompleteCopyAndNeverPublishesPartial) {
  Storage.put("/title.epub.part", {77});
  Storage.failNextRenameFrom(BACKUP);
  EXPECT_FALSE(BookUpdateMigration::begin(BOOK, false));
  ASSERT_TRUE(Storage.exists(BACKUP));
  EXPECT_FALSE(Storage.exists(BOOK));
  ASSERT_TRUE(BookUpdateMigration::begin(BOOK, false));
  ASSERT_NE(Storage.bytes(BOOK), nullptr);
  EXPECT_EQ(*Storage.bytes(BOOK), std::vector<uint8_t>({42}));
  EXPECT_FALSE(BookUpdateMigration::pending(BOOK));
}

TEST_F(BookUpdateMigrationTest, HashMetadataAndCacheFailuresLeaveBackupRetryable) {
  Storage.put(BOOK, {43});
  Storage.put("/marks_old", {8});
  hashOk = false;
  EXPECT_FALSE(BookUpdateMigration::begin(BOOK, false));
  EXPECT_TRUE(Storage.exists(BACKUP));
  hashOk = true;
  Storage.failNextRenameFrom("/marks_old");
  EXPECT_FALSE(BookUpdateMigration::begin(BOOK, false));
  EXPECT_TRUE(Storage.exists(BACKUP));
  rewindOk = false;
  EXPECT_FALSE(BookUpdateMigration::begin(BOOK, false));
  EXPECT_TRUE(Storage.exists(BACKUP));
  rewindOk = true;
  cacheOk = false;
  EXPECT_FALSE(BookUpdateMigration::begin(BOOK, false));
  EXPECT_TRUE(Storage.exists(BACKUP));
  cacheOk = true;
  EXPECT_TRUE(BookUpdateMigration::begin(BOOK, false));
  EXPECT_FALSE(Storage.exists(BACKUP));
  EXPECT_TRUE(Storage.exists("/marks_new"));
}

TEST_F(BookUpdateMigrationTest, ResetAfterMovingClippingsKeepsComparisonAndBackup) {
  Storage.put(BOOK, {43});
  Storage.put("/clips_old", {7});
  Storage.put("/marks_old", {8});
  Storage.failNextRenameFrom("/marks_old");
  EXPECT_FALSE(BookUpdateMigration::begin(BOOK, false));
  EXPECT_TRUE(Storage.exists("/clips_new"));
  EXPECT_TRUE(Storage.exists("/state_new/replaced_chapters.bin"));
  ASSERT_TRUE(BookUpdateMigration::begin(BOOK, false));
  EXPECT_TRUE(Storage.exists(BACKUP));
  // Simulate a torn comparison file. Rebuild from the retained old book.
  Storage.put("/state_new/replaced_chapters.bin", {1});
  orphanOk = false;
  EXPECT_FALSE(BookUpdateMigration::finish(Epub(BOOK)));
  EXPECT_TRUE(Storage.exists(BACKUP));
  orphanOk = true;
  ASSERT_TRUE(BookUpdateMigration::finish(Epub(BOOK)));
  EXPECT_FALSE(Storage.exists(BACKUP));
  EXPECT_FALSE(Storage.exists("/state_new/replaced_chapters.bin"));
}
