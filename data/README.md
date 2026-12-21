# Optional dictionary

The checked-in **starter** is a small curated fixture with 17 analyses. Copy
`RuKeyboard.dict` beside the keyboard EXE or select it in Settings → Dictionary.
Try язык, друзьями, людьми, детьми, книгами, шёл, мне, замок, мука, плачу,
кто-нибудь, все and всё. The two spellings of все share a search key.
The example for друзьями comes from the project brief.

## Build a larger file

Only the developer preparing a dictionary needs Python 3.9+ and Git.
Run from the repository root in an empty build workspace. The following
commands download only the upstream data repository during preparation.
The importer itself works offline and verifies all four SHA-256 digests.

```bat
git -c core.autocrlf=false clone https://github.com/Badestrand/russian-dictionary.git openrussian
git -C openrussian -c core.autocrlf=false checkout 50e210c4803237779cb562bc1abcea529066031c
python tools/dictionary.py src/RuKeyboard.dict --openrussian openrussian
```

To regenerate just the starter run `python tools/dictionary.py data/RuKeyboard.dict`.
Do not replace an installed dictionary while a lookup is running.

## Attribution for the large dictionary

**Russian Dictionary Data**, OpenRussian.org team and contributors, distributed
by [Badestrand](https://github.com/Badestrand/russian-dictionary/tree/50e210c4803237779cb562bc1abcea529066031c).
This backup credits sources including Wiktionary and user corrections.
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
[Original license](https://github.com/Badestrand/russian-dictionary/blob/50e210c4803237779cb562bc1abcea529066031c/LICENSE).

The large file is an adaptation under CC BY-SA 4.0. Distribute this notice
and the upstream LICENSE with it, preserve attribution and identify further changes.
The importer converts apostrophe stress to combining acute, indexes inflections,
adds grammatical labels and starter overrides, omits unsupported rows and fields,
and deduplicates strings. It imports no external example sentences.
The generated large file is separate from the EXE and excluded from Git.

The 2021 backup is imperfect. Some words have no English gloss, no structured
grammar or no stress. Forms can have multiple readings. An aspect partner
may have more than one sense, hence the label “Related”. The importer uses
source paradigms without guessing unknown words. The 16 starter records
override selected source pairs, so tests of these words exercise the curated
answers. Test additional words such as читать, хорошего and привет against
the large dictionary before shipping a new snapshot.

## File format v1

Little-endian integers. Eight ASCII bytes `RUKDICT1`, a 32-bit row count,
then rows of seven 32-bit offsets into the following NUL-terminated UTF-8 pool.
Columns are key, stressed form, lemma, gloss, grammar, example and translation.
Rows are sorted by normalized key then remaining fields. The reader maps
a local file up to 512 MiB read-only, binary searches, bounds checks accessed
fields, copies up to 24 analyses, and unmaps before displaying them. A plus
after the count means more records exist. Use trusted local files only.

## RuHover transcription

Settings → Dictionary → Show phonetic transcription displays an approximate
Cyrillic reading under the selected form, for example язы́к [й’изы́к].
The option defaults to on. Hiding stress on the spelling leaves the reading
intact. Switch between за́мок and замо́к to compare vowel reduction.

The app generates the reading offline from the selected form. Existing
dictionaries work without conversion. For multisyllabic words the engine
needs a combining acute or a single ё. It skips compounds and conflicting
stress marks. It uses simplified school notation. Loanwords, consonant
clusters, unstressed endings and irregular pronunciations can be inaccurate.
Audio and copied dictionary text still use the original fields.

Run the portable regression suite from the repository root with
`cc -std=c11 -Wall -Wextra src/phonetics.c tests/phonetics.c -o phonetics-test`
and `./phonetics-test`.

## Russian to Persian

With the same pinned OpenRussian checkout, run the following command at the repository root.

```bat
python tools/persian.py openrussian src/RuKeyboard.fa.dict
```

The build uses the checked-in Persian sources and needs no online translation service.
Distribute the file with [PERSIAN.txt](PERSIAN.txt) and the OpenRussian license.
The English pack remains compatible. Each language has its own saved pack path.

- `fa-core.txt` and `fa-examples.tsv` supply learner vocabulary and examples.
- `fa-wiktionary.tsv` contains Russian Wiktionary translations prepared by `tools/extract_fa.py`.
- `fa-aligned-*.tsv` contains additional candidates from `tools/align_fa.py`, which pairs Russian and Persian translations within an English Wiktionary sense. These automatic matches can be ambiguous. Check the source sense before editing.

The first edition has Persian glosses on 190,354 of 786,071 analyses, covering
19,148 distinct lemma strings and 139,313 normalized search keys. The counts
include inflections and variant readings. They do not predict coverage in prose.

### File format v2

`RUKDICT2` uses the v1 header layout and ten offsets per row. The three
additional columns are Persian gloss, grammar and example translation.
Rows are ordered by normalized key and prioritize translations, example
sentences and headwords within each group. Explicit stress selects matching
readings. A missing translation is an empty field. In Persian mode,
turning off English fallback shows a missing-translation message instead.
