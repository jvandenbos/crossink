# CrossInk for the Xteink X4 Pro

I wanted to pick up my reader at night, open the book I was reading on my own BookOrbit server, and find the light exactly as I left it. This is my working fork for that device. The fork keeps the frontlight predictable, protects local books during sync and lets me follow references without losing my reading position. Local reading works offline. Neither BookOrbit nor Nell is required.

## Reading an EPUB

- Jump through the contents, a bookmark or an earlier mention. **Back** returns to where you started, even after several jumps. Nested notes unwind first. Turn a page to stay at the new location. Until then the starting position remains saved. Finish the detour before syncing.
- In **More**, choose **Pin this page** for a reusable return point, then **Return to pin**. The pin and recent history live in the local book cache. Clearing the cache can remove them.
- When creating a clipping from one word, choose **Selected word** or **Save sentence on this page**. Sentence boundaries use punctuation, paragraph and table breaks within that page. Abbreviations can shorten the result. These are ordinary clippings and follow your highlight sync setting.
- **More → Earlier mentions** offers up to three matches from the last 96 recorded pages before your position. It starts with your last dictionary word. Spend at least two seconds on a page and turn forward manually to record it. The search checks existing layouts and skips changed pages. It searches the first 4 KiB of extracted text per page, ignoring ASCII case. It can miss matches after a font or layout change.
- **Quiet reading** in Status Bars replaces both bars after confirmation. It shows estimated chapter time, with page numbers as a fallback. **Quiet Home** is an optional starting layout in Customize on the original, unmodified first BookOrbit Home page.
- [Reading handoff](tools/reading-handoff/) previews a bookmarked passage on a desktop with the same EPUB. An optional Qt helper exports a bookmark for Nell. Transfers are manual.

## Light and controls

- Sliding to zero switches the light off. Turning it back on restores the last positive brightness. An older saved zero has no previous level available and uses 1%.
- Pausing reader gestures keeps an edge swipe from taking you out of the book. Child screens retain Back.

- The light drawer records an on/off change immediately. Restarting with the drawer open used to skip the save.
- Quick Lock can blank the lamp temporarily. Closing the drawer now saves the last user edit without treating that temporary darkness as a request to switch the light off.
- Brightness and warmth save together after 400 ms without edits or when the drawer closes. This limits writes to the SD card during a drag. A sudden reset inside that window can still lose the last slider adjustment.
- USB status reports the live switch, remembered switch and brightness as `light`, `saved` and `level`. A host test exercises the drawer with a simulated clock and lock.

The restore-on-wake setting, clock schedule and deliberate Off still apply. The first build was tested on one X4 Pro. Other build targets are inherited and unverified here.

## Credits and lineage

This project builds on the work of several teams. Please give them credit when sharing it.

- [Dave Allie and the CrossPoint Reader contributors](https://github.com/crosspoint-reader/crosspoint-reader) created the original firmware. Their copyright notices and the [MIT license](LICENSE) remain in this tree.
- [uxjulia and the CrossInk contributors](https://github.com/uxjulia/CrossInk) developed the reader, typography, controls, themes and device support. The hardware layer uses the [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk).
- [agosez/CrossInk-Bookorbit](https://github.com/agosez/CrossInk-Bookorbit/tree/762246f904789b9ae8d70fa9691be85cc74e25d8) is the direct parent, based on CrossInk 2.0.0. The catalog, progress, highlights, bookmarks, reading statistics, BookOrbit Home and clock work come from that fork.
- [BookOrbit](https://github.com/bookorbit/bookorbit) provides the self-hosted library and sync service.

This branch follows the BookOrbit integration. It predates CrossInk 2.1 and replaces the general KOReader Sync setup with BookOrbit Sync. X4 Pro keeps OPDS.

## Setting up your BookOrbit account

Create KOReader credentials in BookOrbit under **Settings → Devices & Sync → KOReader**. On the reader, open **Settings → System → BookOrbit Sync**, enter the server URL and those credentials, then choose **Authenticate**. OPDS uses a separate login. See the [parent's feature guide](BOOKORBIT.md) for details.

Start with **Ask every time** and leave Sync on Sleep off. That prompt concerns progress. Enabled highlights, bookmarks and statistics can transfer independently. Progress history is scoped to your server, username and book. Check the other sync switches before changing accounts. The SD card contains obfuscated credentials and personal reading data. Keep backups private and use File Transfer only on a trusted network.

Catalog scans now recognize books in place and leave every edition on the card. When replacing a download, the reader keeps the previous copy until local state has migrated. Open a replaced book once before updating it again. If migration fails, preserve the EPUB, its `.old` copy and the hidden `.crosspoint` directory for recovery.

## Build and test

Clone recursively to get the pinned SDK and icon assets. See [development prerequisites](docs/development/getting-started.md). The following uses uv, a host C++17 compiler and the X4 Pro target.

```sh
git clone --recurse-submodules https://github.com/jvandenbos/crossink.git
cd crossink
export CROSSINK_RELEASE_VERSION=2.0.0+bookorbit.2.jan.2
uv run --no-project --python 3.14 --with pioarduino==6.1.19 pio run -e x4-pro
uv run --no-project python scripts/test_frontlight_drawer.py
uv run --no-project python test/frontlight_settings_boot/test_boot.py --arduinojson .pio/libdeps/x4-pro/ArduinoJson/src
```

The application image is `.pio/build/x4-pro/firmware.bin`. This is a source fork. The update checker follows this fork. A source tag alone does not provide a downloadable application.

**Keeping factory firmware in a second slot?** Back up the entire flash and SD card first. Check the device's partition table and identify both images and the active slot. An OTA or SD update can overwrite the other slot. Use a targeted USB application write only after verifying its destination and size. Compare the other slot against the backup afterwards. Never assume slot order from a model name.

For a hardware check, enable restore on wake, disable the schedule and select a nonzero level. Switch on and restart before dismissing the drawer. Repeat after Quick Lock and with a deliberate Off. Check both actual light output and USB status.

[Changelog](CHANGELOG.md) · [Plan](PLAN.md) · [Reader guide](docs/user-guide.md) · [Controls](docs/controls.md)
