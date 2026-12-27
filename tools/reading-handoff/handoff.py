"""Preview a BookOrbit position offline or exchange a passage with Nell."""

import argparse
import hashlib
import json
import os
import posixpath
import re
import struct
import subprocess
import sys
import xml.etree.ElementTree as ET
import zipfile
from collections import Counter
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import unquote

LIMIT = 8 << 20
QT_TEXT = Path(__file__).resolve().parent / "build" / "qt-text"
POINTER = re.compile(r"/body/DocFragment\[([1-9][0-9]*)\]/body((?:/[\w-]+(?:\[[1-9][0-9]*\])?)*)"
                     r"(?:/text\(\)(?:\[([1-9][0-9]*)\])?\.([0-9]+))?")
HIDDEN = {"head", "script", "style", "title", "rt", "rp"}
BLOCK = {"p", "div", "section", "br", "li", "tr", "td", "blockquote", "h1", "h2", "h3", "h4", "h5", "h6"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_json(path):
    data = sys.stdin.buffer.read(LIMIT + 1) if path == "-" else read_file(path)
    require(len(data) <= LIMIT, "JSON exceeds 8 MiB")
    record = json.loads(data)
    require(isinstance(record, dict), "expected one JSON object")
    return record


def read_file(path):
    with open(path, "rb") as source:
        return source.read(LIMIT + 1)


def document_id(book):
    # Firmware's KOReaderDocumentId::calculate uses sampled content, not the filename.
    digest = hashlib.md5(usedforsecurity=False)
    for offset in [0] + [1024 << (2 * i) for i in range(11)]:
        book.seek(offset)
        block = book.read(1024)
        if not block:
            break
        digest.update(block)
    return digest.hexdigest()


def card_pointer(card, digest, pick):
    # Read only the one book's sidecar. No directory walk or account access.
    folder = card / ".crosspoint" / ("book_" + digest)
    path = folder / "bookorbit_bookmarks.bin"
    require(path.is_file() and path.resolve() == path and not path.is_symlink(),
            "no regular BookOrbit bookmark sidecar for this book")
    data = read_file(path)
    require(8 <= len(data) <= 8 + 1024 * 524 and data[:4] == b"BOB2",
            "expected a version 2 BookOrbit bookmark sidecar")
    records = []
    cursor = 8
    while cursor < len(data):
        require(cursor + 12 <= len(data) and len(records) < 1024, "invalid bookmark record")
        stamp, epoch, spine_index, size = struct.unpack_from("<IIHH", data, cursor)
        cursor += 12
        require(stamp and epoch and 1 <= size <= 512 and cursor + size <= len(data),
                "invalid bookmark position")
        pointer = data[cursor:cursor + size].decode()
        cursor += size
        records.append((stamp, spine_index, pointer))
    require(records, "no BookOrbit bookmark positions")
    if pick is None:
        for i, (stamp, index, _) in enumerate(records, 1):
            when = datetime.fromtimestamp(stamp, timezone.utc).isoformat()
            print(f"{i:4}  {when}  Fragment {index + 1}")
        print("Select a record with --pick NUMBER to preview its passage.")
        return None
    require(1 <= pick <= len(records), "pick a listed bookmark number")
    _, index, pointer = records[pick - 1]
    match = POINTER.fullmatch(pointer)
    require(match and int(match[1]) == index + 1, "unsupported or mismatched bookmark fragment")
    return pointer


def xml_member(archive, path):
    require(path in archive.NameToInfo, "missing EPUB member")
    with archive.open(path) as stream:
        data = stream.read(LIMIT + 1)
    require(len(data) <= LIMIT, "EPUB XML member exceeds 8 MiB")
    html = data.decode("utf-8-sig")
    require("<!ENTITY" not in html and "<![CDATA[" not in html, "unsupported XML entities or CDATA")
    parser = ET.XMLParser(target=ET.TreeBuilder(insert_comments=True, insert_pis=True))
    return ET.fromstring(html, parser=parser), html


def spine(archive):
    require(len(archive.namelist()) == len(set(archive.namelist())), "duplicate EPUB members")
    container, _ = xml_member(archive, "META-INF/container.xml")
    roots = container.findall(".//{*}rootfile")
    require(len(roots) == 1, "expected one package in the EPUB")
    package = unquote(roots[0].get("full-path", ""))
    opf, _ = xml_member(archive, package)
    items = {}
    for item in opf.findall("{*}manifest/{*}item"):
        key = item.get("id")
        require(key and key not in items and item.get("href"), "invalid manifest item")
        items[key] = posixpath.normpath(posixpath.join(posixpath.dirname(package), unquote(item.get("href"))))
    entries = []
    for ref in opf.findall("{*}spine/{*}itemref"):
        path = items.get(ref.get("idref"))
        require(path in archive.NameToInfo, "unknown or missing spine item")
        # CrossInk includes non-linear entries. Nell skips them.
        entries.append((path, ref.get("linear") != "no"))
    return entries


def chapter_text(body, root):
    """Index source text nodes in the same order as ChapterXPathResolver."""
    parts, offsets = [], {}
    size = 0

    def append(s):
        nonlocal size
        parts.append(s)
        size += len(s)

    def visit(element, path, depth):
        require(depth < 64, "XHTML nested too deeply")
        siblings = Counter()
        offsets[path] = (size, 0)

        def add_text(s):
            if s:
                siblings["text()"] += 1
                offsets[f'{path}/text()[{siblings["text()"]}]'] = (size, len(s))
                append(s)

        add_text(element.text)
        for child in element:
            if isinstance(child.tag, str):
                name = child.tag.rsplit("}", 1)[-1]
                siblings[name] += 1
                if name in BLOCK:
                    append("\n")
                if name not in HIDDEN:
                    visit(child, f"{path}/{name}[{siblings[name]}]", depth + 1)
                if name in BLOCK:
                    append("\n")
            # Comments, processing instructions and hidden elements still divide text nodes.
            add_text(child.tail)
        offsets[path] = offsets[path][0], size - offsets[path][0]

    visit(body, root, 0)
    return "".join(parts), offsets


def resolve(match, root, text, offsets):
    _, steps, node, offset = match.groups()
    path = root + re.sub(r"/([\w-]+)(?=/|$)", r"/\1[1]", steps)
    if offset is not None:
        path += f"/text()[{node or '1'}]"
    require(path in offsets, "position does not exist in this chapter")
    start, length = offsets[path]
    index = int(offset or 0)
    require(index <= length and text[start:start + length].strip(), "invalid offset or empty target")
    return start + index


def qt_text(html):
    require(QT_TEXT.is_file(), "build the optional Qt helper first (see README.md)")
    result = subprocess.run([QT_TEXT], input=html.encode(), capture_output=True, timeout=10)
    require(result.returncode == 0, "Qt could not read this chapter")
    return result.stdout.decode()


def translate(source, dest, index):
    # Whitespace and image placeholders differ between DOM text and Qt. Require
    # every other character to agree, then use the next printable character.
    def compact(value):
        return re.sub(r"[\s\ufffc]", "", value)

    require(compact(source) == compact(dest), "Qt and XHTML disagree on chapter text")
    skip = len(compact(source[:index]))
    for n, match in enumerate(re.finditer(r"[^\s\ufffc]", dest)):
        if n == skip:
            return match.start()
    raise ValueError("no text remains in this chapter")


def from_nell(position, qt, text, offsets):
    offset = position.get("offset")
    require(type(offset) is int and 0 <= offset <= len(qt) * 2, "invalid Nell offset")
    prefix = qt.encode("utf-16-le")[:offset * 2]
    require(len(prefix) == offset * 2, "Nell offset outside chapter")
    index = translate(qt, text, len(prefix.decode("utf-16-le")))
    for path, (start, length) in offsets.items():
        if "/text()" in path and start <= index < start + length:
            return index, f"{path}.{index - start}"
    raise ValueError("Nell position has no source text node")


def write_bookmark(path, notes, chapter, offset, snippet):
    marks = notes.get("bookmarks")
    require(isinstance(marks, list) and all(isinstance(m, dict) for m in marks), "invalid Nell bookmarks")
    require(not any(m.get("chapter") == chapter and m.get("offset") == offset for m in marks),
            "there is already a Nell bookmark here")
    mark = {"chapter": chapter, "offset": offset, "title": "BookOrbit", "snippet": snippet,
            "created": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")}
    # No position field. Importing a position replaces the reader's current place.
    export = {"version": 1, "id": notes["id"], "sha256": notes["sha256"],
              "format": "epub", "highlights": [], "bookmarks": [mark]}
    with open(path, "x", encoding="utf-8", opener=lambda p, flags: os.open(p, flags, 0o600)) as output:
        json.dump(export, output, ensure_ascii=False, indent=2)
        output.write("\n")


def run(args):
    with open(args.epub, "rb") as book, zipfile.ZipFile(book) as archive:
        entries = spine(archive)
        linear = [i for i, (_, included) in enumerate(entries) if included]
        pointer = args.xpath
        if args.card:
            card = Path(args.card).resolve()
            require(not args.bookmark or card not in Path(args.bookmark).resolve().parents,
                    "choose an output outside the card directory")
            pointer = card_pointer(card, document_id(book), args.pick)
            if pointer is None:
                return
        if args.progress:
            record = read_json(args.progress)
            if "document" in record:
                require(record["document"] == document_id(book), "BookOrbit document ID does not match")
            else:
                require(not args.bookmark, "bookmark requires progress with a matching document ID")
                print("Unverified book. Check the passage against your copy.")
            pointer = record.get("progress")
            require(isinstance(pointer, str), "missing KOReader XPointer")
        if args.xpath:
            print("Unverified book. Check the passage against your copy.")
        if args.nell:
            notes = read_json(args.nell)
            book.seek(0)
            sha = hashlib.file_digest(book, "sha256").hexdigest()
            require(notes.get("version") == 1 and notes.get("format") == "epub"
                    and notes.get("id") == sha[:16] and notes.get("sha256") == sha,
                    "expected Nell v1 notes for this exact EPUB")
        if pointer is not None:
            match = POINTER.fullmatch(pointer) if len(pointer) <= 2048 else None
            require(match, "expected a structural or text-node KOReader XPointer")
            index = int(match[1]) - 1
            require(index < len(entries), "fragment outside EPUB spine")
            require(not args.bookmark or index in linear, "Nell skips this non-linear spine item")
        else:
            position = notes.get("position")
            chapter = position.get("chapter") if isinstance(position, dict) else None
            require(type(chapter) is int and 0 <= chapter < len(linear), "missing or invalid Nell position")
            index = linear[chapter]
        doc, html = xml_member(archive, entries[index][0])

    bodies = doc.findall("{*}body")
    require(len(bodies) == 1, "expected one XHTML body")
    root = f"/body/DocFragment[{index + 1}]/body"
    text, offsets = chapter_text(bodies[0], root)
    if pointer is not None:
        place = resolve(match, root, text, offsets)
    else:
        place, pointer = from_nell(position, qt_text(html), text, offsets)
    before = " ".join(text[max(0, place - 85):place].split())
    after = " ".join(text[place:place + 160].split())
    print(pointer)
    print(before, "▸", after)
    if args.bookmark:
        qt = qt_text(html)
        target = translate(text, qt, place)
        offset = len(qt[:target].encode("utf-16-le")) // 2
        write_bookmark(args.bookmark, notes, linear.index(index), offset, after[:120])
        print("Wrote one bookmark for review. Nell has not been changed.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("epub", help="original EPUB matching both readers")
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--progress", metavar="FILE", help="BookOrbit progress JSON, or - for stdin")
    source.add_argument("--xpath", help="raw KOReader XPointer for preview only")
    source.add_argument("--card", metavar="DIR", help="list BookOrbit bookmark records in a card backup")
    parser.add_argument("--pick", type=int, metavar="NUMBER", help="preview a listed card record")
    parser.add_argument("--nell", metavar="FILE", help="Nell notes JSON, or - for stdin")
    parser.add_argument("--bookmark", metavar="NEW_FILE", help="prepare a Nell bookmark from verified exports")
    args = parser.parse_args()
    if args.pick is not None and not args.card:
        parser.error("--pick requires --card")
    if (args.progress or (args.card and args.pick is not None)) and args.nell and args.bookmark:
        if args.progress == args.nell == "-":
            parser.error("only one input may use stdin")
    elif args.bookmark or sum(bool(x) for x in (args.progress, args.xpath, args.card, args.nell)) != 1:
        parser.error("choose one preview input, or use --bookmark with --nell and a progress or card record")
    try:
        run(args)
    except FileExistsError:
        parser.error("output already exists, choose a new filename")
    except (OSError, ET.ParseError, zipfile.BadZipFile, RuntimeError, subprocess.TimeoutExpired, UnicodeError):
        parser.error("could not read the EPUB or process the local files")
    except ValueError as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
