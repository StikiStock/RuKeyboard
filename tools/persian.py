"""Compile one self-contained RU/FA/EN pack. English-only RUKDICT1 stays unchanged."""
from collections import defaultdict
import csv
from pathlib import Path
import re
import struct
import sys
import dictionary as d

DATA = Path(__file__).resolve().parents[1] / 'data'
GRAMMAR = dict(x.split('=') for x in """Noun=اسم
Adjective=صفت
Pronoun=ضمیر
Verb=فعل
Masculine=مذکر
Feminine=مؤنث
Neuter=خنثی
Singular=مفرد
Plural=جمع
First person=اول شخص
Second person=دوم شخص
Third person=سوم شخص
Infinitive=مصدر
Present/future=حال یا آینده
Present=حال
Past=گذشته
Future=آینده
Nominative=حالت فاعلی
Nominative or accusative=حالت فاعلی یا مفعولی
Genitive=حالت اضافی
Instrumental=حالت ابزاری
Dative=حالت داتیو
Prepositional=حالت حرف اضافه‌ای
Accusative=حالت مفعولی
Perfective=نمود کامل
Imperfective=نمود ناقص
Both=دو نمودی
Imperative=امری
Short=شکل کوتاه
Comparative=صفت برتر
Superlative=صفت برترین""".splitlines())


def grammar_fa(grammar):
    return '، '.join(GRAMMAR[t] for t in grammar.split(' · ') if t in GRAMMAR)


def load():
    wik = {}
    core = {}
    examples = []
    for line in (DATA / 'fa-wiktionary.tsv').read_text(encoding='utf8').splitlines():
        word, pos, fa = line.split('\t')
        wik[word, pos] = fa
    for line in (DATA / 'fa-core.txt').read_text(encoding='utf8').splitlines():
        if line.startswith('#'):
            continue
        word, fa = line.split('=')
        assert word not in core and d.accent(word)
        core[word] = fa
    for line in (DATA / 'fa-examples.tsv').read_text(encoding='utf8').splitlines():
        row = tuple(line.split('\t'))
        assert len(row) == 9 and all(row)
        examples.append(row)
        if row[0] == row[1]:
            core.setdefault(row[0].lower().replace('́', ''), row[6])
    aligned = defaultdict(list)
    for path in sorted(DATA.glob('fa-aligned-*.tsv')):
        pos = path.stem.split('-')[2]
        for line in path.read_text(encoding="utf8").splitlines():
            word, en, fa = line.split('\t')
            if d.accent(word) and not word.endswith('-'):
                aligned[word,pos].append((en,fa))
    return wik, core, examples, aligned


def build(root, dest):
    wik, core, examples, aligned = load()
    readings = defaultdict(set)
    for kind in d.HASHES:
        with (root / (kind+'.csv')).open(encoding='utf8') as f:
            for r in csv.DictReader(f, delimiter='\t', quoting=csv.QUOTE_NONE):
                lemma = d.accent(r['accented'] or r['bare'])
                readings[lemma.replace('́',''),kind].add(lemma)
    special = {'за́мок':'قلعه، قصر', 'замо́к':'قفل', 'му́ка':'عذاب، رنج', 'мука́':'آرد',
               'писа́ть':'نوشتن', 'пи́сать':'ادرار کردن'}
    def translate(lemma, grammar, gloss):
        bare = lemma.replace('́','')
        kind, pos = {'Noun':('nouns','noun'), 'Verb':('verbs','verb'),
                     'Adjective':('adjectives','adj')}.get(grammar.split(' · ')[0], ('others','adv'))
        if lemma in special:
            return special[lemma]
        if kind == 'nouns' and bare in ('мочь','знать','тут'):
            return {'мочь':'توان، قدرت','знать':'اشراف','тут':'توت'}[bare]
        if kind == 'others' and bare == 'есть':
            return 'وجود دارد، هست'
        if bare.lower() in core:
            return core[bare.lower()]
        # Align the spelling, part of speech and English gloss when available.
        candidates = aligned.get((lemma, pos), [])
        senses = {s.strip().removeprefix('to ') for s in re.split('[,;]', gloss.lower())}
        matched = [fa for en, fa in candidates if en.lower() in senses]
        if matched:
            return '، '.join(matched)
        if len(readings[bare,kind]) > 1:
            return ''
        if (bare, pos) in wik:
            return wik[bare, pos]
        return '، '.join(fa for _, fa in candidates)

    # Keep case distinctions. Attach an example to just one compatible reading.
    records = set()
    overrides = {(d.key(r[0]), d.key(r[1])) for r in d.STARTER}
    for form, lemma, gloss, grammar in d.imported(root):
        if (d.key(form), d.key(lemma)) in overrides or form == 'мне':
            continue
        if (form == 'бу́дет' and lemma == form) or (form == 'извини́те' and lemma == form):
            continue
        # Some paradigms omit the accent even on the dictionary form.
        # Recover it only for identical singular noun headwords, never
        # extrapolate the lemma's stress onto different inflected spellings.
        if (form == lemma.replace('́', '') and grammar.startswith('Noun · ') and
                grammar.endswith(('Singular · Nominative', 'Singular · Accusative'))):
            form = lemma
        fa = translate(lemma, grammar, gloss)
        if form == 'есть' and lemma == 'быть':
            fa = 'هست، وجود دارد'
        records.add((d.key(form),form,lemma,gloss,grammar,'','',fa,grammar_fa(grammar),''))
    for r in d.STARTER:
        if any(x[:2] == r[:2] for x in examples):
            continue
        fa = {'мне':'به من، برای من' if 'Dative' in r[3] else 'دربارهٔ من',
              'кто́-нибудь':'کسی، یک نفر', 'людьми́':'آدم‌ها، افراد','детьми́':'بچه‌ها'}[r[0]]
        records.add((d.key(r[0]),*r[:4],'','',fa,grammar_fa(r[3]),''))
    # Keep grammar for the original inflection. Merge examples into matching
    # readings without changing alternative analyses of the same spelling.
    by_form = defaultdict(list)
    for r in examples:
        by_form[r[:2]].append(r)
    used = set()
    for record in list(records):
        matches = by_form.get(record[1:3])
        if not matches:
            continue
        row = next((r for r in matches if r[3].split(' · ')[-1] in record[4]), None)
        if not row and len(matches) == 1:
            row = matches[0]
        if row:
            records.remove(record)
            used.add(row)
            records.add((*record[:3], row[2], record[4] or row[3], *row[4:7],
                         record[8] or row[7], row[8]))
    for row in examples:
        if row not in used:
            records.add((d.key(row[0]),*row))
    # Add unmatched headwords as standalone entries without inventing stress
    # or paradigms. Do not mix in a different meaning of an existing headword.
    keys = {r[0] for r in records}
    labels = {'noun':('Noun','اسم'), 'adj':('Adjective','صفت'), 'adv':('Adverb','قید'),
              'verb':('Verb','فعل'), 'name':('Proper noun','اسم خاص'), 'prep':('Preposition','حرف اضافه'),
              'pron':('Pronoun','ضمیر'), 'intj':('Interjection','صوت'), 'conj':('Conjunction','حرف ربط'),
              'num':('Numeral','عدد'), 'particle':('Particle','ادات')}
    for (word, pos), pairs in aligned.items():
        key = d.key(word)
        if key not in keys:
            en, label = labels[pos]
            meanings, translations = zip(*pairs)
            fa = core.get(word.lower().replace('́', ''), '، '.join(translations))
            records.add((key,word,word,', '.join(meanings),en,'','',fa,label,''))
    keys.update(r[0] for r in records)
    for (word, pos), fa in wik.items():
        key = d.key(word)
        if key not in keys and d.accent(word):
            en, label = labels.get(pos, ('',''))
            records.add((key,word,word,'',en,'','',fa,label,''))
    for word, fa in core.items():
        if d.key(word) not in keys and not any(w.lower() == word for w, _ in wik):
            records.add((d.key(word),word,word,'','','','',fa,'',''))
    # Keep search keys ordered. Within a key prefer curated examples, then
    # translated headwords to rare inflections (уро́к before у́рок).
    def order(r):
        return r[0], not r[7], not r[5], r[1] != r[2], r
    records = sorted((r for r in records if all(len(x)<512 and '\0' not in x for x in r)), key=order)
    pool, offsets = bytearray(), {}
    def offset(x):
        if x not in offsets:
            offsets[x] = len(pool)
            pool.extend(x.encode()+b'\0')
        return offsets[x]
    with dest.open('wb') as out:
        out.write(struct.pack('<8sI', b'RUKDICT2', len(records)))
        for r in records:
            out.write(struct.pack('<10I', *map(offset,r)))
        out.write(pool)
    translated = [r for r in records if r[7]]
    print(f'{len(translated):,}/{len(records):,} translated analyses, '
          f'{len({r[2] for r in translated}):,} lemmas, '
          f'{len({r[0] for r in translated}):,} normalized keys, {dest.stat().st_size:,} bytes')


if __name__ == '__main__':
    build(Path(sys.argv[1]), Path(sys.argv[2]))
