#include <BookOrbitCredentialStore.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include "activities/reader/bookorbit/BookOrbitSyncMarkerFile.h"

namespace {
constexpr char BOOK[] = "/.crosspoint/book_1234";
constexpr char SERVER[] = "https://books.example.test/api/v1/koreader";
class MarkerFileTest : public testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    BOOKORBIT_STORE.serverUrl = SERVER;
    BOOKORBIT_STORE.username = "reader";
  }
};

TEST_F(MarkerFileTest, IgnoresUnscopedHistory) {
  uint8_t raw[BookOrbitSmartSync::MARKER_SIZE];
  BookOrbitSmartSync::encodeMarker(BookOrbitSmartSync::makeMarker(200, {4, 50, 100}), raw);
  Storage.put(std::string(BOOK) + "/bookorbit_sync.bin", {std::begin(raw), std::end(raw)});
  EXPECT_EQ(BookOrbitSyncMarkerFile::read(BOOK).timestamp, 0);
}

TEST_F(MarkerFileTest, MigratingAStateDirectoryDoesNotCopySyncHistoryToAnotherEdition) {
  BookOrbitSyncMarkerFile::write(BOOK, 200, {4, 50, 100});
  // Stable filename shared with the integration harness.
  constexpr char suffix[] = "/bookorbit_sync_v2_f1fd077a407d540e.bin";
  constexpr char other[] = "/.crosspoint/book_5678";
  ASSERT_TRUE(Storage.rename((std::string(BOOK) + suffix).c_str(), (std::string(other) + suffix).c_str()));
  EXPECT_EQ(BookOrbitSyncMarkerFile::read(other).timestamp, 0);
}

TEST_F(MarkerFileTest, AccountChangesRequireNewHistoryAndSwitchingBackPreservesIt) {
  using namespace BookOrbitSmartSync;
  constexpr Position local{4, 50, 100};
  constexpr Position remote{4, 8, 100};
  BookOrbitSyncMarkerFile::write(BOOK, 200, local);
  ASSERT_EQ(decide(local, remote, 100, BookOrbitSyncMarkerFile::read(BOOK)), Decision::UploadLocal);
  BOOKORBIT_STORE.username = "other";
  EXPECT_EQ(decide(local, remote, 100, BookOrbitSyncMarkerFile::read(BOOK)), Decision::AskNoHistory);
  BookOrbitSyncMarkerFile::write(BOOK, 300, remote);
  BOOKORBIT_STORE.username = "reader";
  BOOKORBIT_STORE.serverUrl = "https://other.example.test/api/v1/koreader";
  EXPECT_EQ(BookOrbitSyncMarkerFile::read(BOOK).timestamp, 0);
  BOOKORBIT_STORE.serverUrl = SERVER;
  EXPECT_EQ(BookOrbitSyncMarkerFile::read(BOOK).timestamp, 200);
  BOOKORBIT_STORE.username = "other";
  EXPECT_EQ(BookOrbitSyncMarkerFile::read(BOOK).timestamp, 300);
}
}  // namespace
