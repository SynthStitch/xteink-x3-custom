#!/usr/bin/env python3
"""Consistency checks for the UI string table (src/I18n.h) and L3(...) literals.

Run from the repository root: python3 scripts/check_i18n.py
"""
import re
import sys
from pathlib import Path

EXPECTED_COUNT = 416
CJK = re.compile(r"[\u2e80-\u9fff\uac00-\ud7af\uf900-\ufaff\ufe30-\ufe4f\uff00-\uffef]")
LITERAL = r'"((?:\\.|[^"\\])*)"'
FORMAT = re.compile(r"%(?:%|[-+ #0]*[\d*]*(?:\.[\d*]+)?(?:hh|h|ll|l|z|j|t)?[a-zA-Z])")

errors = []


def split_args(text):
    """Split macro arguments on top-level commas, honouring string literals."""
    return [a.strip() for a in re.findall(r'(?:"(?:\\.|[^"\\])*"|[^,"])+', text)]


def check_strings(where, zh_cn, zh_tw, en):
    if CJK.search(en):
        errors.append(f"{where}: English text contains CJK characters: {en}")
    specs = [FORMAT.findall(s) for s in (zh_cn, zh_tw, en)]
    if not specs[0] == specs[1] == specs[2]:
        errors.append(f"{where}: format specifiers differ: {specs}")


source = Path("src/I18n.h").read_text(encoding="utf-8")
table = source[source.index("#define STR_TABLE"):source.index("enum class Str")]
rows = re.findall(r"^\s*STR\((.*)\)\s*\\?\s*$", table, re.M)
if len(rows) != len(re.findall(r"\bSTR\(", table)):
    errors.append("some STR(...) entries could not be parsed")

keys = []
for row in rows:
    args = split_args(row)
    keys.append(args[0])
    if len(args) != 4 or not all(re.fullmatch(LITERAL, a) for a in args[1:]):
        errors.append(f"{args[0]}: expected key + 3 string literals, got {len(args)} arguments")
        continue
    check_strings(args[0], *(a[1:-1] for a in args[1:]))
    if not args[3][1:-1].strip():
        errors.append(f"{args[0]}: English text is empty")

if len(keys) != EXPECTED_COUNT:
    errors.append(f"expected {EXPECTED_COUNT} entries, found {len(keys)}")
for key in sorted({k for k in keys if keys.count(k) > 1}):
    errors.append(f"duplicate key {key}")

l3_count = 0
for path in sorted(Path("src").rglob("*")):
    if path.suffix not in (".h", ".cpp") or path.name == "I18n.h":
        continue
    text = path.read_text(encoding="utf-8")
    calls = re.findall(rf"\bL3\({LITERAL},\s*{LITERAL},\s*{LITERAL}\)", text)
    if len(calls) != len(re.findall(r"\bL3\(", text)):
        errors.append(f"{path}: L3() call without exactly 3 string literals")
    for call in calls:
        l3_count += 1
        check_strings(f"{path} L3", *call)

for error in errors:
    print("ERROR", error)
print(f"{len(keys)} table entries, {len(set(keys))} unique keys, {l3_count} L3 literals, {len(errors)} errors")
sys.exit(1 if errors else 0)
