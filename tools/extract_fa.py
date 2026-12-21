"""Regenerate the optional Russian Wiktionary translation index from Kaikki JSONL."""
from collections import defaultdict
import gzip
import json
from pathlib import Path
import re
import sys
import unicodedata

# Do not infer the meaning of a free-form definition or invert a synonym list.
def pairs(path):
    with gzip.open(path) as stream:
        for raw in stream:
            if b'"fa"' not in raw:
                continue
            entry = json.loads(raw)
            pos = entry.get("pos")
            word = entry["word"]
            if pos not in ("noun", "verb", "adj", "name", "adv", "pron", "prep", "conj",
                           "particle", "intj", "num", "det"):
                continue
            if entry["lang_code"] == "ru":
                for t in entry.get("translations", []):
                    if t.get("lang_code") == "fa" and not t.get("tags"):
                        yield word, pos, t["word"], False
            if entry["lang_code"] == "fa" and len(entry.get("senses", [])) == 1:
                sense = entry["senses"][0]
                if not sense.get("tags") and not sense.get("topics"):
                    for gloss in sense.get("glosses", []):
                        yield gloss, pos, word, True


def extract(path, output):
    groups = defaultdict(lambda: ([], []))
    for ru, pos, fa, reverse in pairs(path):
        ru = ru.replace("́", "").strip()
        if not re.fullmatch("[А-Яа-яЁё]+(?:-[А-Яа-яЁё]+)*", ru):
            continue
        fa = unicodedata.normalize("NFC", fa).translate(str.maketrans("يك", "یک"))
        fa = re.sub("[\u200e\u200f\u064b-\u0652]", "", fa).strip()
        if not re.fullmatch(r"[آ-غفقکگلمنوهیپچژءئؤأإۀ]+(?:[ ‌][آ-غفقکگلمنوهیپچژءئؤأإۀ]+){0,4}", fa):
            continue
        groups[ru, pos][reverse].append(fa)
    with Path(output).open("w", encoding="utf-8", newline="\n") as out:
        for (ru, pos), (direct, reverse) in sorted(groups.items()):
            # Prefer direct translations. Use only a unique, literal reverse match.
            possible = list(dict.fromkeys(direct or reverse))
            if direct or len(possible) == 1:
                print(ru, pos, "، ".join(possible[:4]), sep="\t", file=out)


if __name__ == "__main__":
    extract(*sys.argv[1:])
