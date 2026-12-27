# Reading handoff

Find a bookmarked passage in the same EPUB on a desktop, even if the two
readers paginate it differently. The tool works locally with Python 3.11+
and the standard library. It never contacts a server or opens a reader
account. Only `--bookmark` writes a file, and it requires a new name.

## From CrossInk to any reader

Bookmark the page on the reader, then use a backup containing the matching
`.crosspoint/book_<contentHash>/bookorbit_bookmarks.bin`. Keep that directory
structure. Run these commands from this folder with the original EPUB.
Replace `2` with a number from the listing.

```sh
uv run --offline --no-cache --no-project python handoff.py book.epub --card /path/to/backup
uv run --offline --no-cache --no-project python handoff.py book.epub --card /path/to/backup --pick 2
```

The listing gives the UTC timestamp and spine fragment for each saved
position. The preview puts `▸` at the position. Search for a few words
after it in the other reader. Inspect the passage before using it. A sync
can bring in older bookmarks and deleted records can linger until a sync.

This reads the [BOB2 bookmark sidecar](../../docs/file-formats.md#bookorbit_bookmarksbin)
for one document. CrossInk creates these positions when BookOrbit is
configured and the device clock is valid. A plain local bookmark or the
current page in `progress.bin` alone has no such XPointer.

If you already have a BookOrbit progress JSON object or a KOReader XPointer,
either can supply the preview instead.

```sh
uv run --offline --no-cache --no-project python handoff.py book.epub --progress progress.json
uv run --offline --no-cache --no-project python handoff.py book.epub --xpath '/body/DocFragment[2]/body/p[3]/text()[1].0'
```

The JSON uses `progress` for the XPointer and `document` for the KOReader
sampled content ID. A mismatched ID stops the command. A missing ID or a
bare XPointer allows preview only. Percentages alone cannot locate a passage.

## Optional Nell bookmark

The two readers count characters differently. Build the small offline Qt
helper once to use Nell v1 notes. This needs a C++17 compiler, pkg-config
and Qt 6 Gui development files.

```sh
mkdir -p build
c++ -std=c++17 qt_text.cpp -o build/qt-text $(pkg-config --cflags --libs Qt6Gui)
```

Close the book in Nell and make sure the identical EPUB is in its library.
Pipe a fresh export to check the book's SHA-256 and existing bookmarks
without saving your notes to a temporary file. Use the same record you
previewed. You can substitute `--progress progress.json` for the card options.

```sh
nell notes book.epub --json | uv run --offline --no-cache --no-project python handoff.py book.epub \
  --card /path/to/backup --pick 2 --nell - --bookmark handoff.json
```

Review the passage and the new file. It contains one bookmark and a short
excerpt. Keep it private. The tool refuses an existing bookmark at that
location in the supplied export. If the library has changed, repeat with a
fresh export and a new filename. Nell's importer merges by chapter and
offset, so importing a stale file can replace a bookmark at that exact spot.

To accept the bookmark, run `nell import handoff.json`. Open the book and
choose the **BookOrbit** entry under Bookmarks. The file omits the saved
position so the import leaves the current reading place alone.

## From Nell back to CrossInk

```sh
nell notes book.epub --json | uv run --offline --no-cache --no-project python handoff.py book.epub --nell -
```

This prints the corresponding XPointer and passage. Use the text in the
reader's book search. No position is uploaded or written to the card.

## Limits and checks

Use the same unmodified, unencrypted EPUB in both readers. The sampled ID
can miss changes elsewhere in a file. The tool expects UTF-8 XML, a single
package and ordinary XHTML spine items. Individual XML and JSON inputs
are limited to 8 MiB. CDATA, custom entities and remapped editions are
unsupported. Nell skips non-linear items, which remain available for preview.

The helper renders text through Qt without loading linked stylesheets or
resources. It checks that all non-whitespace text agrees with the XHTML
before translating offsets, skipping image placeholders. Positions in
whitespace advance to the next text character. External styling and unusual
markup can still move a bookmark. Verify the passage in the reader.

Run `uv run --offline --no-cache --no-project python -B -m unittest -v` here. Tests
create synthetic EPUBs and card records. Qt tests skip until the helper is
built. The Nell import smoke test uses a disposable library if the `nell`
command is installed.
