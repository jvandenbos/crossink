# CrossInk for the Xteink X4 Pro

I wanted to pick up my reader at night, open the book I was reading on my own BookOrbit server, and find the light exactly as I left it. This is my working fork for that device. The first change fixes two ways the frontlight could come back off after a restart.

## What changed here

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

Start with **Ask every time** and a regular Home theme. Keep a backup of the card. BookOrbit Home refresh can move books and remove files it considers duplicates. Avoid refreshing it with multiple editions on the card or retrying an interrupted replacement before checking for a surviving `.old` file. See [open issues](TODO.md).

## Build and test

Clone recursively to get the pinned SDK and icon assets. See [development prerequisites](docs/development/getting-started.md). The following uses uv, a host C++17 compiler and the X4 Pro target.

```sh
git clone --recurse-submodules https://github.com/jvandenbos/crossink.git
cd crossink
export CROSSINK_RELEASE_VERSION=2.0.0+bookorbit.2.jan.1
uv run --no-project --python 3.14 --with pioarduino==6.1.19 pio run -e x4-pro
uv run --no-project python scripts/test_frontlight_drawer.py
uv run --no-project python test/frontlight_settings_boot/test_boot.py --arduinojson .pio/libdeps/x4-pro/ArduinoJson/src
```

The application image is `.pio/build/x4-pro/firmware.bin`. This is a source fork. The inherited update checker still follows the parent project's builds, which omit these local fixes.

**Keeping factory firmware in a second slot?** Back up the entire flash and SD card first. Check the device's partition table and identify both images and the active slot. An OTA or SD update can overwrite the other slot. Use a targeted USB application write only after verifying its destination and size. Compare the other slot against the backup afterwards. Never assume slot order from a model name.

For a hardware check, enable restore on wake, disable the schedule and select a nonzero level. Switch on and restart before dismissing the drawer. Repeat after Quick Lock and with a deliberate Off. Check both actual light output and USB status.

[Changelog](CHANGELOG.md) · [Plan](PLAN.md) · [Reader guide](docs/user-guide.md) · [Controls](docs/controls.md)
