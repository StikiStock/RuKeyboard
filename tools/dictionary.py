"""Build a deterministic, offline, memory-mappable RuKeyboard dictionary."""
import argparse
import csv
import hashlib
from pathlib import Path
import re
import struct
import unicodedata

HASHES = {
    "adjectives": "89ab5d10dcd2f21f6b485de704aef372f32251468e3aa96f18b21e259f26b80a",
    "nouns": "c388f9e6dde51932832be8d7e9afdbe9f0acee72fcf70677f0fe25ea61293c84",
    "others": "9f22a16b17fc9a564298112168b667fced11aafb254ccebf5b7544fc37cdaa92",
    "verbs": "8659de6799b949fb35f080b08088fb7d347ed300490954ebb380a31642646e1d",
}
# Small reviewed starter set. Each form can have multiple records.
STARTER = [
    ("язы́к", "язы́к", "language, tongue", "Noun · Masculine · Singular · Nominative or accusative"),
    ("друзья́ми", "друг", "friend", "Noun · Masculine · Plural · Instrumental",
     "Я гуля́ю с друзья́ми.", "I'm walking with friends."),
    ("людьми́", "челове́к", "person", "Noun · Masculine · Plural · Instrumental"),
    ("детьми́", "ребёнок", "child", "Noun · Masculine · Plural · Instrumental"),
    ("кни́гами", "кни́га", "book", "Noun · Feminine · Plural · Instrumental"),
    ("шёл", "идти́", "go on foot", "Verb · Imperfective · Past · Masculine · Singular"),
    ("мне", "я", "me", "Pronoun · First person · Singular · Dative"),
    ("мне", "я", "me", "Pronoun · First person · Singular · Prepositional"),
    ("за́мок", "за́мок", "castle", "Noun · Masculine · Singular · Nominative or accusative"),
    ("замо́к", "замо́к", "lock", "Noun · Masculine · Singular · Nominative or accusative"),
    ("му́ка", "му́ка", "torment", "Noun · Feminine · Singular · Nominative"),
    ("мука́", "мука́", "flour", "Noun · Feminine · Singular · Nominative"),
    ("пла́чу", "пла́кать", "I cry", "Verb · Imperfective · Present · First person · Singular"),
    ("плачу́", "плати́ть", "I pay", "Verb · Imperfective · Present · First person · Singular"),
    ("кто́-нибудь", "кто́-нибудь", "someone, anyone", "Pronoun"),
    ("всё", "весь", "everything", "Pronoun"),
    ("все", "весь", "everyone", "Pronoun"),
]
TAGS = dict(sg="Singular", pl="Plural", m="Masculine", f="Feminine", n="Neuter",
            nom="Nominative", gen="Genitive", dat="Dative", acc="Accusative",
            inst="Instrumental", prep="Prepositional", past="Past",
            imperative="Imperative", short="Short", comparative="Comparative",
            superlative="Superlative", infinitive="Infinitive")
for number in ("sg", "pl"):
    for i, person in enumerate(("First", "Second", "Third"), 1):
        TAGS[number + str(i)] = person + " person · " + TAGS[number]


def key(word):
    return word.lower().replace("ё", "е").replace("\u0301", "")


def accent(word):
    word = unicodedata.normalize("NFC", word.strip().replace("'", "\u0301"))
    if re.fullmatch(r"[а-яёА-ЯЁ][а-яёА-ЯЁ́-]*", word) and len(word) <= 64:
        return word
    return ""


def imported(root):
    for kind, digest in HASHES.items():
        path = root / (kind + ".csv")
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Unexpected source snapshot: {path}")
        with path.open(encoding="utf8", newline="") as stream:
            for row in csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE):
                lemma = accent(row["accented"] or row["bare"])
                if not lemma or None in row or key(lemma) != key(row["bare"]):
                    continue
                gloss = row["translations_en"].strip()
                pos = dict(nouns="Noun", verbs="Verb", adjectives="Adjective", others="")[kind]
                aspect = row.get("aspect", "")
                base = [pos, TAGS.get(row.get("gender"), ""), aspect.capitalize()]
                if kind == "verbs" and row["partner"] not in ("", "-"):
                    base.append("Related: " + row["partner"])
                fields = list(row)[dict(nouns=10, verbs=6, adjectives=4, others=4)[kind]:]
                if kind == "verbs":
                    fields.append("infinitive")
                if not any(row.get(f) for f in fields) and kind != "verbs":
                    fields.append("headword")
                for field in fields:
                    labels = []
                    for tag in field.split("_"):
                        if tag == "presfut":
                            labels.append({"perfective": "Future", "imperfective": "Present"}.get(aspect, "Present/future"))
                        elif tag in TAGS:
                            labels.append(TAGS[tag])
                    for value in re.split("[,;]", row.get(field, lemma)):
                        form = accent(value)
                        if form:
                            yield form, lemma, gloss, " · ".join(filter(None, base + labels))


def build(output, root=None):
    records = set()
    overrides = {(key(r[0]), key(r[1])) for r in STARTER}
    for source in (STARTER, imported(root) if root else ()):
        for row in source:
            if source is not STARTER and ((key(row[0]), key(row[1])) in overrides or row[0] == "мне"):
                continue
            fields = (key(row[0]), *row) + ("",) * (6 - len(row))
            if all(len(s) < 512 for s in fields):
                records.add(fields)
    pool = bytearray()
    offsets = {}

    def offset(s):
        if s not in offsets:
            offsets[s] = len(pool)
            pool.extend(s.encode() + b"\0")
        return offsets[s]

    with output.open("wb") as out:
        out.write(struct.pack("<8sI", b"RUKDICT1", len(records)))
        for row in sorted(records):
            out.write(struct.pack("<7I", *map(offset, row)))
        out.write(pool)
    print(f"{len(records):,} analyses, {len({r[0] for r in records}):,} keys, {output.stat().st_size:,} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--openrussian", type=Path)
    args = parser.parse_args()
    build(args.output, args.openrussian)
