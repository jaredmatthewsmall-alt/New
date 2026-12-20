#!/usr/bin/env python3
"""Builds Pillar's optional Bibles (bibles/optional/*.json and catalog.json) and the installer's
list of them (packaging/optional-bibles.nsh).

Only translations that are public domain or under an open licence are included. The texts come
from https://github.com/thiagobodruk/bible (json folder). That repository's MIT licence covers
only its file layout, not the texts, and it also holds copyrighted translations (ESV, NIV, NLT,
NASB, CSB, …), which must never be added here.

    python3 -I tools/make_optional_bibles.py <path to thiagobodruk/bible/json>
"""
import hashlib
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "bibles", "optional")

PD = "Public domain."
# id, source file, name, language code, language (English), licence
BIBLES = [
    ("ASV", "en_asv", "American Standard Version (1901)", "en", "English", PD),
    ("BSB", "en_bsb", "Berean Standard Bible", "en", "English",
     "Public domain (dedicated to the public domain by the Berean Bible translators, 2023)."),
    ("BBE", "en_bbe", "Bible in Basic English (1965)", "en", "English", PD),
    ("DARBY", "en_darby", "Darby Translation (1890)", "en", "English", PD),
    ("DRA", "en_dra", "Douay-Rheims American (1899)", "en", "English", PD),
    ("GNV", "en_gnv", "Geneva Bible (1599)", "en", "English", PD),
    ("RV1885", "en_engrv", "Revised Version (1885)", "en", "English", PD),
    ("YLT", "en_ylt98", "Young's Literal Translation (1898)", "en", "English", PD),
    ("LSV", "en_lsv", "Literal Standard Version", "en", "English",
     "Literal Standard Version, © Covenant Press. Licensed under CC BY-SA 4.0 (creativecommons.org/licenses/by-sa/4.0)."),
    ("FBV", "en_fbv", "Free Bible Version", "en", "English",
     "Free Bible Version, © Dr. Jonathan Gallagher. Licensed under CC BY-SA 4.0 (creativecommons.org/licenses/by-sa/4.0)."),
    ("TB1917", "pt_tb", "Tradução Brasileira (1917)", "pt", "Portuguese", PD),
    ("VULG", "la_vulg", "Biblia Sacra Vulgata (Clementina)", "la", "Latin", PD),
    ("BKR", "cs_bkr", "Bible kralická (1613)", "cs", "Czech", PD),
    ("KAROLI", "hu_hunk", "Károli Biblia (1908)", "hu", "Hungarian", PD),
    ("FI1938", "fi_fb38", "Pyhä Raamattu (1933/1938)", "fi", "Finnish", PD),
    ("SRDK", "sr_dk", "Даничић-Караџић (Serbian, 1865)", "sr", "Serbian", PD),
    ("ESP1926", "eo_esp", "La Sankta Biblio (1926)", "eo", "Esperanto", PD),
    ("ABTAG", "tl_abtag", "Ang Biblia (1905)", "tl", "Tagalog", PD),
    ("VIE1925", "vi_vie", "Kinh Thánh Tiếng Việt (1925)", "vi", "Vietnamese", PD),
]

# Shorter, everyday book names where the edition's own are formal titles
SERBIAN = ("Постање Излазак Левитска Бројеви Поновљени_закони Исус_Навин Судије Рута 1_Самуилова 2_Самуилова "
           "1_Царевима 2_Царевима 1_Дневника 2_Дневника Јездра Немија Јестира Јов Псалми Приче Проповедник "
           "Песма_над_песмама Исаија Јеремија Плач_Јеремијин Језекиљ Данило Осија Јоило Амос Авдија Јона Михеј "
           "Наум Авакум Софонија Агеј Захарија Малахија Матеј Марко Лука Јован Дела Римљанима 1_Коринћанима "
           "2_Коринћанима Галатима Ефесцима Филибљанима Колошанима 1_Солуњанима 2_Солуњанима 1_Тимотију "
           "2_Тимотију Титу Филимону Јеврејима Јаковљева 1_Петрова 2_Петрова 1_Јованова 2_Јованова 3_Јованова "
           "Јудина Откривење").split(" ")
SERBIAN = [n.replace("_", " ") for n in SERBIAN]
assert len(SERBIAN) == 66


def book_name(bid, i, name):
    if bid == "SRDK":
        return SERBIAN[i]
    if bid == "VULG":   # "Regum 1" → "1 Regum", "ad Corinthios 1" → "1 Corinthios", "ad Romanos" → "Romanos"
        name = re.sub(r"^ad ", "", name)
        m = re.match(r"^(.*) ([1-4])$", name)
        if m:
            name = m.group(2) + " " + m.group(1)
        return name[:1].upper() + name[1:]
    return name.strip()


def clean(bid, v):
    v = v.replace("\u00a0", " ")
    v = re.sub(r"^\(\d+(?:[:\-]\d+)?\)\s*", "", v)          # another numbering's verse number, e.g. "(32:1) "
    v = re.sub(r"\s*\[(?:[1-4] )?[A-Z][a-z]+\.? \d+(?:[:,]\s?\d+)?\]\s*$", "", v) if bid == "DRA" else v   # cross-references
    v = v.replace("***", "…")
    v = re.sub(r"\s+([,.;:?!])", r"\1", v)                   # "she , God" → "she, God"
    v = re.sub(r"\s{2,}", " ", v)
    return v.strip()


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    src = sys.argv[1]
    os.makedirs(OUT, exist_ok=True)
    catalog = []
    for bid, f, name, lang, language, lic in BIBLES:
        with open(os.path.join(src, f + ".json"), encoding="utf-8-sig") as fh:
            data = json.load(fh)
        assert len(data) == 66, (f, len(data))
        books = []
        for i, b in enumerate(data):
            books.append({"name": book_name(bid, i, b["name"]),
                          "chapters": [[clean(bid, v) for v in ch] for ch in b["chapters"]]})
        # the header first, so Pillar can list a Bible without reading all of it
        out = {"id": bid, "name": name, "lang": lang, "language": language, "copyright": lic, "books": books}
        raw = json.dumps(out, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        with open(os.path.join(OUT, bid + ".json"), "wb") as fh:
            fh.write(raw)
        catalog.append({"id": bid, "name": name, "lang": lang, "language": language, "copyright": lic,
                        "file": bid + ".json", "size": len(raw), "sha256": hashlib.sha256(raw).hexdigest()})
        print(bid, len(raw))
    # the Spanish Reina-Valera Antigua (made earlier from CrossWire's text) is one of them too
    rva = os.path.join(OUT, "RVA.json")
    if os.path.exists(rva):
        raw = open(rva, "rb").read()
        catalog.insert(0, {"id": "RVA", "name": "Reina-Valera Antigua (1909)", "lang": "es", "language": "Spanish",
                           "copyright": PD, "file": "RVA.json", "size": len(raw), "sha256": hashlib.sha256(raw).hexdigest()})
    catalog.sort(key=lambda c: (c["language"] != "English", c["language"], c["name"]))
    with open(os.path.join(OUT, "catalog.json"), "w", encoding="utf-8") as fh:
        json.dump({"version": 1, "bibles": catalog}, fh, ensure_ascii=False, indent=1)
        fh.write("\n")

    # the installer's Components page: one tick box per Bible, under "More Bibles".
    # Its description box (under the list) holds about two lines: the Bible's full name and a short licence.
    def installer_desc(c):
        cr = c["copyright"]
        if cr.lower().startswith("public domain"):
            text = f'{c["name"]}. Public domain.'
        else:
            text = re.sub(r"\s*Licensed under (CC BY-SA [0-9.]+).*$", r" \1.", cr)
        return text.replace(chr(34), chr(39))

    lines = ["; Made by tools/make_optional_bibles.py from bibles/optional/catalog.json. Do not edit.", ""]
    lines.append('SectionGroup "$(SecMoreBibles)" SecMoreBibles')
    for c in catalog:
        sec = "SecBible_" + c["id"]
        lines += [f'  Section /o "{c["language"]}: {c["name"]}" {sec}',
                  '    SetOutPath "$INSTDIR\\bibles"',
                  f'    File "${{SRC}}\\bibles\\optional\\{c["file"]}"',
                  "  SectionEnd"]
    lines.append("SectionGroupEnd")
    lines += ["", "!macro OptionalBiblesInit"]
    for c in catalog:
        lines += [f'  IfFileExists "$INSTDIR\\bibles\\{c["file"]}" 0 +2',
                  f'    SectionSetFlags ${{SecBible_{c["id"]}}} ${{SF_SELECTED}}']
    lines += ["!macroend", "", "!macro OptionalBiblesDone"]
    for c in catalog:   # unticked: taken away from an existing copy
        lines += [f'  SectionGetFlags ${{SecBible_{c["id"]}}} $0',
                  "  IntOp $0 $0 & ${SF_SELECTED}",
                  "  StrCmp $0 ${SF_SELECTED} +2 0",
                  f'    Delete "$INSTDIR\\bibles\\{c["file"]}"']
    lines += ["!macroend", "", "!macro OptionalBiblesDescriptions",
              "  !insertmacro MUI_DESCRIPTION_TEXT ${SecMoreBibles} $(SecMoreBiblesDesc)"]
    for c in catalog:
        lines.append(f'  !insertmacro MUI_DESCRIPTION_TEXT ${{SecBible_{c["id"]}}} "{installer_desc(c)}"')
    lines += ["!macroend", ""]
    with open(os.path.join(ROOT, "packaging", "optional-bibles.nsh"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines))


if __name__ == "__main__":
    main()
