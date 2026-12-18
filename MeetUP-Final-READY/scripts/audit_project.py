#!/usr/bin/env python3
"""Source-only checks that do not replace a Qt build or on-device tests."""
from __future__ import annotations

import json
import re
import sqlite3
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
errors: list[str] = []
checked: list[str] = []

required = [
    "CMakeLists.txt", "src/main.cpp", "src/Database.cpp", "src/DriveSync.cpp",
    "src/QrScanner.cpp", "qml/Main.qml", "qml/pages/ValidatorPage.qml",
    "android/AndroidManifest.xml", "android/build.gradle",
    "android/src/com/meetup/app/MeetUpActivity.java",
]
for relative in required:
    if not (ROOT / relative).is_file():
        errors.append(f"Missing required file: {relative}")
checked.append("required files")

for relative in ["android/AndroidManifest.xml", "android/res/xml/file_paths.xml", "android/res/values/strings.xml"]:
    try:
        ET.parse(ROOT / relative)
    except ET.ParseError as exc:
        errors.append(f"XML {relative}: {exc}")
checked.append("Android XML")

cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
for match in re.finditer(r"(?:src|qml|assets|tests)/[A-Za-z0-9_./-]+", cmake):
    value = match.group(0)
    line_start = cmake.rfind("\n", 0, match.start()) + 1
    if "${" in cmake[line_start:match.start()]:
        continue  # Paths inside FetchContent dependency roots.
    if not (ROOT / value).exists():
        errors.append(f"CMake references missing path: {value}")
checked.append("CMake source paths")

# A lightweight delimiter check; QML/JavaScript strings and comments are skipped.
def check_delimiters(path: Path) -> None:
    text = path.read_text(encoding="utf-8")
    stack: list[tuple[str, int]] = []
    pairs = {")": "(", "]": "[", "}": "{"}
    quote: str | None = None
    escaped = False
    line_comment = False
    block_comment = False
    line = 1
    i = 0
    while i < len(text):
        char = text[i]
        nxt = text[i + 1] if i + 1 < len(text) else ""
        if char == "\n":
            line += 1
            line_comment = False
            i += 1
            continue
        if line_comment:
            i += 1
            continue
        if block_comment:
            if char == "*" and nxt == "/":
                block_comment = False
                i += 2
            else:
                i += 1
            continue
        if quote:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = None
            i += 1
            continue
        if char == "/" and nxt == "/":
            line_comment = True
            i += 2
            continue
        if char == "/" and nxt == "*":
            block_comment = True
            i += 2
            continue
        if char in {'"', "'", "`"}:
            quote = char
            i += 1
            continue
        if char in "([{":
            stack.append((char, line))
        elif char in ")]}":
            if not stack or stack[-1][0] != pairs[char]:
                errors.append(f"QML {path.relative_to(ROOT)}:{line}: unmatched {char}")
                return
            stack.pop()
        i += 1
    if stack:
        errors.append(f"QML {path.relative_to(ROOT)}:{stack[-1][1]}: unclosed {stack[-1][0]}")

for path in ROOT.glob("qml/**/*.qml"):
    check_delimiters(path)
    ids = re.findall(r"\bid\s*:\s*([A-Za-z_][A-Za-z0-9_]*)", path.read_text(encoding="utf-8"))
    duplicates = sorted({value for value in ids if ids.count(value) > 1})
    if duplicates:
        errors.append(f"QML {path.relative_to(ROOT)} duplicate ids: {duplicates}")
checked.append("QML delimiters and ids")

# Validate the actual schema literal with the host SQLite parser.
database_cpp = (ROOT / "src/Database.cpp").read_text(encoding="utf-8")
schema_match = re.search(r"schema\[\] = R\"SQL\((.*?)\)SQL\";", database_cpp, re.S)
if not schema_match:
    errors.append("SQL schema literal not found")
else:
    try:
        connection = sqlite3.connect(":memory:")
        connection.executescript(schema_match.group(1))
        tables = {row[0] for row in connection.execute("SELECT name FROM sqlite_master WHERE type='table'")}
        if not {"events", "guests", "meta"}.issubset(tables):
            errors.append("SQL schema misses required tables")
        connection.close()
    except sqlite3.Error as exc:
        errors.append(f"SQL schema: {exc}")
checked.append("SQLite schema")

manifest = (ROOT / "android/AndroidManifest.xml").read_text(encoding="utf-8")
for token in ["android.permission.CAMERA", "android.permission.INTERNET", "com.meetup.app.fileprovider", "com.meetup.app"]:
    if token not in manifest:
        errors.append(f"Manifest missing: {token}")
checked.append("Android permissions and OAuth/share declarations")

result = {"status": "PASS" if not errors else "FAIL", "checked": checked, "errors": errors}
print(json.dumps(result, ensure_ascii=False, indent=2))
sys.exit(0 if not errors else 1)
