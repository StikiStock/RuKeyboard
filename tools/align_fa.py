"""Align Russian and Persian translations in the same English Wiktionary sense."""
from collections import defaultdict
import gzip
import json
from pathlib import Path
import re
import sys
import unicodedata

def paired(path):
    with (gzip.open(path) if path.endswith('.gz') else open(path, 'rb')) as stream:
        for raw in stream:
            if b'"fa"' not in raw or b'"ru"' not in raw:
                continue
            entry = json.loads(raw)
            pos, english = entry['pos'], entry['word']
            if pos not in ('noun','name','verb','adj','adv') or not re.fullmatch('[a-zA-Z -]+', english):
                continue
            by_sense = defaultdict(lambda: ([], [], []))
            for t in entry.get('translations', []):
                if not t.get('sense') or not t.get('word') or t.get('topics'):
                    continue
                ru, iran, general = by_sense[t['sense']]
                w = unicodedata.normalize("NFC", t['word']).strip()
                if t['lang'] == 'Russian' and re.fullmatch('[А-Яа-яЁё][А-Яа-яЁё́-]*', w):
                    ru.append(w)
                if t['lang'] in ('Persian', 'Iranian Persian') and not t.get('tags'):
                    w = re.sub('[\u064b-\u0652\u200e\u200f]', '', w).translate(str.maketrans('يك','یک'))
                    if re.fullmatch(r"[آ-غفقکگلمنوهیپچژءئؤأإۀ]+(?:[ ‌][آ-غفقکگلمنوهیپچژءئؤأإۀ]+){0,3}", w):
                        (iran if t['lang'] == 'Iranian Persian' else general).append(w)
            for ru, iran, general in by_sense.values():
                for word in ru:
                    if iran or general:
                        yield word, pos, english, (iran or general)[0]


def index(path, directory):
    groups = defaultdict(list)
    for ru, pos, en, fa in paired(path):
        groups[ru, pos].append((en, fa))
    for pos in ('noun','name','verb','adj','adv'):
        with (Path(directory) / f'fa-aligned-{pos}.tsv').open('w', encoding='utf8', newline='\n') as out:
            for (word, tag), items in sorted(groups.items()):
                if pos != tag:
                    continue
                seen = set()
                for en, fa in items:
                    if fa not in seen and len(seen) < 3:
                        print(word, en, fa, sep='\t', file=out)
                        seen.add(fa)


if __name__ == '__main__':
    index(*sys.argv[1:])
