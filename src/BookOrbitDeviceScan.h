#pragma once

#include <cstddef>
#include <cstdint>

/**
 * Recognises BookOrbit books that reached the SD card by other means than this catalog
 * (copied over USB, sent by another app, downloaded by another reader), and adds them
 * in place to the download index. The catalog lists them under "On device" and the
 * BookOrbit Home counts them.
 *
 * The candidates come from the Library index, which already lists every book on the card:
 * the EPUBs it saw arrive since the last pass (its records' `firstSeen`, kept across
 * renames) that the download index does not know. Each is hashed the way KOReader and
 * BookOrbit do (partial MD5) and the server is asked which book the hash belongs to,
 * through the KOReader plugin's match check. That also recognises files the server has
 * since rewritten or delivered converted, and hashes linked by hand. Files the server does
 * not recognise are listed in its "KOReader Books to Review", named after the Library's
 * title and author, and remembered here with their hash: when the server's library token
 * changes (a book added, a file linked by hand), they are asked about again.
 *
 * Scanning never moves or removes books. Several files can match one catalog ID,
 * including editions whose progress and notes belong to different content hashes.
 *
 * Runs in two halves around the network, from the BookOrbit theme's syncs (the sleep sync
 * and the Home tile's refresh). Both are blocking and poll `cancelled` between steps.
 */
namespace BookOrbitDeviceScan {

// What a pass is busy with, for a screen to show. Reported only when there is work: a card
// with nothing new reports nothing.
enum class Step : uint8_t {
  ReadingCard,  // the Library index is rebuilt; `done` counts the books found so far
  SortingCard,  // the Library index is written
  Hashing,      // prepare(): `done` of the Library's `total` books gone through
  Matching,     // run(): `done` of the `total` books found asked about
};

// Called often (once per book): the receiver decides when to repaint.
struct Progress {
  void* context = nullptr;
  void (*report)(void* context, Step step, size_t done, size_t total) = nullptr;
};

// What run() did to the card.
struct Summary {
  size_t recognised = 0;  // books the server identified, now in the download index
};

// Offline half, before Wi-Fi: rebuilds the Library index when the card changed since it was
// built, then hashes the books that arrived since the last pass into a work file for run().
void prepare(bool (*cancelled)(), const Progress* progress = nullptr);

// Online half, with Wi-Fi up: identifies what prepare() found (and, when the server's
// library changed, the files it did not recognise before), then indexes the recognised books.
Summary run(bool (*cancelled)(), const Progress* progress = nullptr);

}  // namespace BookOrbitDeviceScan
