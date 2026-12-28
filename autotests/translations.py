#!/usr/bin/env python3
"""The translation is kept by hand: checks that nothing is missing from it nor left over."""
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent
string = r'"((?:[^"\\]|\\.)*)"'
single = re.compile(r"\bk?l?i18nc\(\s*" + string + r"\s*,\s*" + string)
several = re.compile(r"\bi18ncp\(\s*" + string + r"\s*,\s*" + string + r"\s*,\s*" + string)
used, wrong = set(), []
for file in sorted((root / "src").rglob("*")):
    if file.suffix not in {".cpp", ".h", ".qml"}:
        continue
    text = file.read_text()
    found = [(context, one, "") for context, one in single.findall(text)] + several.findall(text)
    used.update(found)
    if len(re.findall(r"\bk?l?i18n\w*\(", text)) != len(found):
        wrong.append(f"{file.relative_to(root)}: a call that is not i18nc(context, text) or i18ncp(context, one, many)")
if "--list" in sys.argv:
    for context, one, many in sorted(used):
        print(f'msgctxt "{context}"\nmsgid "{one}"' + (f'\nmsgid_plural "{many}"\nmsgstr[0] ""\nmsgstr[1] ""\n' if many else '\nmsgstr ""\n'))
    sys.exit()
entry = re.compile(r"^msgctxt " + string + r"\nmsgid " + string + r"\n(?:msgid_plural " + string + r"\nmsgstr\[0\] " + string + r"\nmsgstr\[1\] " + string + r"|msgstr " + string + ")$", re.M)
for file in sorted((root / "po").rglob("*.po")):
    entries = entry.findall(file.read_text())
    known = [e[:3] for e in entries]
    name = file.relative_to(root)
    wrong += [f"{name}: missing: {context} | {text}" for context, text, _ in sorted(used - set(known))]
    wrong += [f"{name}: not used: {context} | {text}" for context, text, _ in sorted(set(known) - used)]
    wrong += [f"{name}: twice: {text}" for text in {e for e in known if known.count(e) > 1}]
    for context, one, many, first, second, only in entries:
        for original, translation in ([(one, first), (many, second)] if many else [(one, only)]):
            if not translation or sorted(re.findall(r"%\d", original)) != sorted(re.findall(r"%\d", translation)):
                wrong.append(f"{name}: bad translation: {original}")
print("\n".join(wrong) or f"{len(used)} strings")
sys.exit(bool(wrong))
