# Optional dictionary

The checked-in **starter** is a small curated fixture with 16 analyses. Copy
`RuKeyboard.dict` beside the experimental EXE or select it in Settings → Dictionary.
Try друзьями, людьми, детьми, книгами, шёл, мне, замок, мука, плачу,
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
