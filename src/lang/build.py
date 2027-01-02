#!/usr/bin/env python3
# Fabrique lang_extra.h a partir des fichiers lang/xx.txt ("numero|texte", un par ligne de kRows).
import re, pathlib
here = pathlib.Path(__file__).parent
src = (here.parent / "obsidian_lang.h").read_text(encoding="utf-8")
body = src[src.index("kRows[] = {"):]
rows = re.findall(r'\{"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)"\}', body[:body.index("\n};")])
CODES = ["es", "de", "it", "pt", "nl", "pl", "tr", "zh", "ja", "ko"]
esc = lambda s: s.replace("\\", "\\\\").replace('"', '\\"')
out = ["// Genere par lang/build.py : ne pas modifier a la main.", "#pragma once",
       f"inline const char* const kExtra[{len(CODES)}][{len(rows)}] = {{"]
for c in CODES:
    lines = (here / f"{c}.txt").read_text(encoding="utf-8").rstrip("\n").split("\n")
    assert len(lines) == len(rows), f"{c}: {len(lines)} lignes pour {len(rows)} textes"
    texts = []
    for i, line in enumerate(lines):
        n, t = line.split("|", 1)
        assert int(n) == i and t, f"{c}: ligne {i}"
        texts.append(f'"{esc(t)}"')
    out.append("    { " + ",\n      ".join(texts) + " },")
out.append("};")
(here.parent / "lang_extra.h").write_text("\n".join(out) + "\n", encoding="utf-8")
print(len(CODES), "langues,", len(rows), "textes")
