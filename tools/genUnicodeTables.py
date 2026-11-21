from __future__ import annotations

import argparse
import re
import sys
import urllib.request
from pathlib import Path

UNICODE_VERSION = "18.0.0"

UCD_FILES = {
    "GraphemeBreakProperty.txt": "auxiliary/GraphemeBreakProperty.txt",
    "GraphemeBreakTest.txt": "auxiliary/GraphemeBreakTest.txt",
    "EastAsianWidth.txt": "EastAsianWidth.txt",
    "emoji-data.txt": "emoji/emoji-data.txt",
    "DerivedCoreProperties.txt": "DerivedCoreProperties.txt",
}

GCB_NAMES = {
    "Other": "Other",
    "CR": "CR",
    "LF": "LF",
    "Control": "Control",
    "Extend": "Extend",
    "ZWJ": "ZWJ",
    "Regional_Indicator": "RegionalIndicator",
    "Prepend": "Prepend",
    "SpacingMark": "SpacingMark",
    "L": "L",
    "V": "V",
    "T": "T",
    "LV": "LV",
    "LVT": "LVT",
}

EAW_NAMES = {
    "N": "Neutral",
    "Na": "Narrow",
    "A": "Ambiguous",
    "H": "Halfwidth",
    "W": "Wide",
    "F": "Fullwidth",
}

INCB_NAMES = {
    "None": "None",
    "Consonant": "Consonant",
    "Linker": "Linker",
    "Extend": "Extend",
}

RANGE_RE = re.compile(r"^([0-9A-Fa-f]+)(?:\.\.([0-9A-Fa-f]+))?$")


def parse_range(text: str) -> tuple[int, int]:
    match = RANGE_RE.match(text.strip())
    if not match:
        raise ValueError(f"bad range: {text!r}")

    first = int(match.group(1), 16)
    last = int(match.group(2), 16) if match.group(2) else first

    if first > last:
        raise ValueError(f"reversed range: {text!r}")

    return first, last


def records(path: Path):
    with path.open(encoding="utf-8") as handle:
        for number, raw in enumerate(handle, 1):
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue

            fields = [field.strip() for field in line.split(";")]
            if len(fields) < 2:
                raise ValueError(f"{path}:{number}: expected ';' separated fields")

            yield number, fields


def merge(ranges: list[tuple[int, int, str]]) -> list[tuple[int, int, str]]:
    ranges.sort(key=lambda item: (item[0], item[1]))
    merged: list[tuple[int, int, str]] = []

    for first, last, value in ranges:
        if merged and first <= merged[-1][1]:
            old_first, old_last, old_value = merged[-1]

            if old_value != value:
                raise ValueError(
                    f"overlapping ranges with different values: "
                    f"{old_first:04X}..{old_last:04X} {old_value} / "
                    f"{first:04X}..{last:04X} {value}"
                )

            merged[-1] = (old_first, max(old_last, last), value)
        elif merged and first == merged[-1][1] + 1 and value == merged[-1][2]:
            old_first, _, _ = merged[-1]

            merged[-1] = (old_first, last, value)
        else:
            merged.append((first, last, value))

    return merged


def parse_gcb(path: Path) -> list[tuple[int, int, str]]:
    ranges = []

    for number, fields in records(path):
        first, last = parse_range(fields[0])
        value = fields[1]

        if value not in GCB_NAMES:
            raise ValueError(f"{path}:{number}: unknown GCB value {value!r}")
        if value != "Other":
            ranges.append((first, last, GCB_NAMES[value]))

    return merge(ranges)


def parse_eaw(path: Path) -> list[tuple[int, int, str]]:
    ranges = []

    for number, fields in records(path):
        first, last = parse_range(fields[0])
        value = fields[1]

        if value not in EAW_NAMES:
            raise ValueError(f"{path}:{number}: unknown EAW value {value!r}")
        if value != "N":
            ranges.append((first, last, EAW_NAMES[value]))

    return merge(ranges)


def parse_incb(path: Path) -> list[tuple[int, int, str]]:
    ranges = []

    for number, fields in records(path):
        if len(fields) < 3 or fields[1] != "InCB":
            continue

        first, last = parse_range(fields[0])
        value = fields[2]

        if value not in INCB_NAMES:
            raise ValueError(f"{path}:{number}: unknown InCB value {value!r}")
        if value != "None":
            ranges.append((first, last, INCB_NAMES[value]))

    return merge(ranges)


def parse_emoji(path: Path, property_name: str) -> list[tuple[int, int]]:
    ranges = []

    for _number, fields in records(path):
        if fields[1] != property_name:
            continue

        ranges.append(parse_range(fields[0]))

    merged: list[tuple[int, int]] = []
    for first, last in sorted(ranges):
        if merged and first <= merged[-1][1] + 1:
            merged[-1] = (merged[-1][0], max(merged[-1][1], last))
        else:
            merged.append((first, last))

    return merged


def detect_version(data_dir: Path) -> str:
    path = data_dir / "GraphemeBreakProperty.txt"

    with path.open(encoding="utf-8") as handle:
        first = handle.readline()
    match = re.search(r"-(\d+\.\d+\.\d+)\.txt", first)

    return match.group(1) if match else "unknown"


def emit_value_array(name: str, type_name: str, ranges, enum_name: str) -> str:
    lines = [f"inline constexpr {type_name} {name}[] = {{"]

    for first, last, value in ranges:
        lines.append(f"    {{0x{first:04X}U, 0x{last:04X}U, {enum_name}::{value}}},")
    lines.append("};")

    return "\n".join(lines)


def emit_bool_array(name: str, ranges) -> str:
    lines = [f"inline constexpr CodePointRange {name}[] = {{"]

    for first, last in ranges:
        lines.append(f"    {{0x{first:04X}U, 0x{last:04X}U}},")
    lines.append("};")

    return "\n".join(lines)


def generate(data_dir: Path) -> str:
    version = detect_version(data_dir)
    gcb = parse_gcb(data_dir / "GraphemeBreakProperty.txt")
    eaw = parse_eaw(data_dir / "EastAsianWidth.txt")
    incb = parse_incb(data_dir / "DerivedCoreProperties.txt")
    ext_pict = parse_emoji(data_dir / "emoji-data.txt", "Extended_Pictographic")
    emoji_pres = parse_emoji(data_dir / "emoji-data.txt", "Emoji_Presentation")

    parts = [
        "// Generated by tools/genUnicodeTables.py.",
        f"// Unicode version: {version}",
        "// Do not edit by hand; regenerate with:",
        "//   python3 tools/genUnicodeTables.py --data-dir data",
        "//       --output include/ansi/unicode_tables.hpp",
        "",
        "#ifndef ANSI_UNICODE_TABLES_HPP",
        "#define ANSI_UNICODE_TABLES_HPP",
        "",
        "#include <algorithm>",
        "#include <cstddef>",
        "#include <cstdint>",
        "#include <iterator>",
        "#include <string_view>",
        "",
        "namespace ansi {",
        "",
        f'inline constexpr std::string_view k_unicode_version = "{version}";',
        "",
        "enum class GraphemeBreak : std::uint8_t {",
        "    Other,",
        "    CR,",
        "    LF,",
        "    Control,",
        "    Extend,",
        "    ZWJ,",
        "    RegionalIndicator,",
        "    Prepend,",
        "    SpacingMark,",
        "    L,",
        "    V,",
        "    T,",
        "    LV,",
        "    LVT,",
        "};",
        "",
        "enum class EastAsianWidth : std::uint8_t {",
        "    Neutral,",
        "    Narrow,",
        "    Ambiguous,",
        "    Halfwidth,",
        "    Wide,",
        "    Fullwidth,",
        "};",
        "",
        "enum class IndicConjunctBreak : std::uint8_t {",
        "    None,",
        "    Consonant,",
        "    Linker,",
        "    Extend,",
        "};",
        "",
        "struct GcbRange {",
        "    char32_t first;",
        "    char32_t last;",
        "    GraphemeBreak value;",
        "};",
        "",
        "struct EawRange {",
        "    char32_t first;",
        "    char32_t last;",
        "    EastAsianWidth value;",
        "};",
        "",
        "struct InCbRange {",
        "    char32_t first;",
        "    char32_t last;",
        "    IndicConjunctBreak value;",
        "};",
        "",
        "struct CodePointRange {",
        "    char32_t first;",
        "    char32_t last;",
        "};",
        "",
        emit_value_array("gcb_ranges", "GcbRange", gcb, "GraphemeBreak"),
        "",
        emit_value_array("eaw_ranges", "EawRange", eaw, "EastAsianWidth"),
        "",
        emit_value_array("incb_ranges", "InCbRange", incb, "IndicConjunctBreak"),
        "",
        emit_bool_array("extended_pictographic_ranges", ext_pict),
        "",
        emit_bool_array("emoji_presentation_ranges", emoji_pres),
        "",
        """template <class Range, class Value, std::size_t N>
constexpr Value lookup_range(const Range (&ranges)[N], char32_t cp,
                            Value fallback) noexcept {
    auto it = std::upper_bound(std::begin(ranges), std::end(ranges), cp,
                               [](char32_t value, const Range& range) {
                                   return value < range.first;
                               });
    if (it == std::begin(ranges)) return fallback;
    --it;
    return cp <= it->last ? it->value : fallback;
}

template <std::size_t N>
constexpr bool in_ranges(const CodePointRange (&ranges)[N],
                        char32_t cp) noexcept {
    auto it = std::upper_bound(std::begin(ranges), std::end(ranges), cp,
                               [](char32_t value, const CodePointRange& range) {
                                   return value < range.first;
                               });
    if (it == std::begin(ranges)) return false;
    --it;
    return cp <= it->last;
}

constexpr GraphemeBreak grapheme_break(char32_t cp) noexcept {
    return lookup_range(gcb_ranges, cp, GraphemeBreak::Other);
}

constexpr EastAsianWidth east_asian_width(char32_t cp) noexcept {
    return lookup_range(eaw_ranges, cp, EastAsianWidth::Neutral);
}

constexpr IndicConjunctBreak indic_conjunct_break(char32_t cp) noexcept {
    return lookup_range(incb_ranges, cp, IndicConjunctBreak::None);
}

constexpr bool is_extended_pictographic(char32_t cp) noexcept {
    return in_ranges(extended_pictographic_ranges, cp);
}

constexpr bool is_emoji_presentation(char32_t cp) noexcept {
    return in_ranges(emoji_presentation_ranges, cp);
}

}  // namespace ansi

#endif  // ANSI_UNICODE_TABLES_HPP
""",
    ]
    return "\n".join(parts)


def download(data_dir: Path, version: str) -> None:
    data_dir.mkdir(parents=True, exist_ok=True)
    base = f"https://www.unicode.org/Public/{version}/ucd"

    for name, relative in UCD_FILES.items():
        url = f"{base}/{relative}"
        target = data_dir / name
        print(f"fetching {url}", file=sys.stderr)

        with urllib.request.urlopen(url, timeout=60) as response:
            target.write_bytes(response.read())


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data-dir", type=Path, default=Path("data"))
    parser.add_argument(
        "--output", type=Path, default=Path("include/ansi/unicode_tables.hpp")
    )
    parser.add_argument("--version", default=UNICODE_VERSION)
    parser.add_argument("--download", action="store_true")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    if args.download:
        download(args.data_dir, args.version)

    missing = [
        name
        for name in UCD_FILES
        if name != "GraphemeBreakTest.txt" and not (args.data_dir / name).exists()
    ]
    if missing:
        parser.error(
            "missing data files in "
            f"{args.data_dir}: {', '.join(sorted(missing))} "
            "(use --download to fetch them)"
        )

    generated = generate(args.data_dir)

    if args.check:
        if not args.output.exists():
            print(f"{args.output}: missing", file=sys.stderr)
            return 1
        if args.output.read_text(encoding="utf-8") != generated:
            print(f"{args.output}: out of date", file=sys.stderr)
            return 1
        print(f"{args.output}: up to date", file=sys.stderr)
        return 0

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(generated, encoding="utf-8")
    print(f"wrote {args.output}", file=sys.stderr)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
