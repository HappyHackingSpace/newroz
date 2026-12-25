"""Keeps Veri/ceviriler.json in step with the texts in Source/.

Texts are written in Turkish in the code as NSLOCTEXT("Alan", "Anahtar", "metin") or LOCTEXT("Anahtar", "metin").
Their Kurmancî and English lines live in Veri/ceviriler.json. This script needs no Unreal:

    python3 Araclar/check_translations.py           report what is missing, stale or untranslated
    python3 Araclar/check_translations.py --write   add new texts, drop removed ones, clear lines whose Turkish changed
    python3 Araclar/check_translations.py --ci      the same report as GitHub annotations

It fails only on what would break the game: an unreadable file, a text listed twice, or a translation whose
{placeholders} differ from the Turkish text. Anything untranslated just shows in Turkish.
"""
import argparse
import glob
import json
import re
import sys

TABLE = "Veri/ceviriler.json"
WRITTEN = "tr"
LANGUAGES = ("ku", "en")
LITERAL = r'"((?:[^"\\\n]|\\.)*)"'
# The text may be several adjacent literals, which C++ reads as one string
NSLOCTEXT = re.compile(rf'\bNSLOCTEXT\(\s*{LITERAL}\s*,\s*{LITERAL}\s*,\s*((?:{LITERAL}\s*)+)\)')
LOCTEXT = re.compile(rf'(?<![A-Z_])LOCTEXT\(\s*{LITERAL}\s*,\s*((?:{LITERAL}\s*)+)\)')
NAMESPACE = re.compile(rf'#define\s+LOCTEXT_NAMESPACE\s+{LITERAL}')
ESCAPES = {"n": "\n", "t": "\t", '"': '"', "\\": "\\", "'": "'"}


def unescape(literals):
    joined = "".join(re.findall(LITERAL, literals))
    return re.sub(r"\\(.)", lambda m: ESCAPES.get(m.group(1), m.group(0)), joined)


def placeholders(text):
    return sorted(set(re.findall(r"\{(\w+)\}", text)))


def texts_in_source():
    """(alan, anahtar) -> (Turkish text, file:line) for every localizable text in Source/."""
    found, clashes = {}, []
    for path in sorted(glob.glob("Source/**/*.cpp", recursive=True) + glob.glob("Source/**/*.h", recursive=True)):
        with open(path, encoding="utf-8") as f:
            code = f.read()
        hits = [(m.start(), m.group(1), m.group(2), unescape(m.group(3))) for m in NSLOCTEXT.finditer(code)]
        spaces = [(m.start(), m.group(1)) for m in NAMESPACE.finditer(code)]
        for m in LOCTEXT.finditer(code):
            before = [name for at, name in spaces if at < m.start()]
            if before:
                hits.append((m.start(), before[-1], m.group(1), unescape(m.group(2))))
        for at, space, key, text in hits:
            where = f"{path}:{code.count(chr(10), 0, at) + 1}"
            if (space, key) in found and found[(space, key)][0] != text:
                clashes.append(f"{where}: {space}/{key} is also at {found[(space, key)][1]} with another text")
            found.setdefault((space, key), (text, where))
    return found, clashes


def main():
    args = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    args.add_argument("--write", action="store_true", help="bring the file in step with the code")
    args.add_argument("--ci", action="store_true", help="print GitHub annotations")
    args = args.parse_args()

    def note(level, message, where=None):
        if args.ci:
            place = ""
            if where:
                path, _, line = where.partition(":")
                place = f" file={path},line={line}" if line else f" file={path}"
            print(f"::{level}{place}::{message}")
        else:
            print(f"{level}: {where + ': ' if where else ''}{message}")

    try:
        with open(TABLE, encoding="utf-8") as f:
            table = json.load(f)
        lines = table["metinler"]
    except (OSError, ValueError, KeyError) as problem:
        note("error", f"cannot read it: {problem}", TABLE)
        return 1

    source, broken = texts_in_source()
    listed = {}
    for line in lines:
        key = (line.get("alan"), line.get("anahtar"))
        if key in listed:
            broken.append(f"{TABLE}: {key[0]}/{key[1]} is listed twice")
        listed[key] = line
        for language in LANGUAGES:
            said = line.get(language, "")
            if said and placeholders(said) != placeholders(line.get(WRITTEN, "")):
                broken.append(f"{TABLE}: {key[0]}/{key[1]} [{language}] has other {{placeholders}} than the Turkish text")
    for problem in broken:
        note("error", problem)

    missing = [key for key in source if key not in listed]
    gone = [key for key in listed if key not in source]
    changed = [key for key in source if key in listed and listed[key].get(WRITTEN) != source[key][0]]

    if args.write:
        kept = []
        for key in sorted(source):
            text = source[key][0]
            line = listed.get(key, {})
            fresh = line.get(WRITTEN) == text
            kept.append({"alan": key[0], "anahtar": key[1], WRITTEN: text, **{language: line.get(language, "") if fresh else "" for language in LANGUAGES}})
        table["metinler"] = kept
        with open(TABLE, "w", encoding="utf-8") as f:
            json.dump(table, f, ensure_ascii=False, indent=1)
            f.write("\n")
        print(f"{TABLE}: {len(missing)} added, {len(gone)} removed, {len(changed)} cleared because the Turkish text changed")
        lines = kept
    else:
        for key in missing:
            note("warning", f"{key[0]}/{key[1]} is not in {TABLE} yet: run this script with --write", source[key][1])
        for key in changed:
            note("warning", f"{key[0]}/{key[1]}: the Turkish text changed, so its translations no longer apply: run with --write", source[key][1])
        for key in gone:
            note("warning", f"{key[0]}/{key[1]} is no longer in Source/: run with --write", TABLE)

    for language in LANGUAGES:
        todo = [line for line in lines if not line.get(language)]
        print(f"{language}: {len(lines) - len(todo)} of {len(lines)} texts translated")
        if not args.ci:
            for line in todo[:20]:
                print(f"   {line['alan']}/{line['anahtar']}: {line[WRITTEN]}")
            if len(todo) > 20:
                print(f"   ... and {len(todo) - 20} more")
    return 1 if broken else 0


if __name__ == "__main__":
    sys.exit(main())
