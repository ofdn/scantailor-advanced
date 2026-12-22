#!/usr/bin/env python3
"""Writes src/resources/ocr/models.json from the four Tesseract model repositories."""
import json
import os
import urllib.request
from datetime import date

REPOS = ['tessdata_best', 'tessdata_fast', 'tessdata', 'tessdata_contrib']
OUT = os.path.join(os.path.dirname(__file__), '../../src/resources/ocr/models.json')

models = []
for repo in REPOS:
    url = f'https://api.github.com/repos/tesseract-ocr/{repo}/git/trees/main?recursive=1'
    with urllib.request.urlopen(url) as reply:
        tree = json.load(reply)['tree']
    models += [{'repo': repo, 'path': f['path'], 'sha': f['sha'], 'size': f['size']}
               for f in tree if f['path'].endswith('.traineddata')]

with open(OUT, 'w') as f:
    f.write('{"updated": "%s", "models": [\n' % date.today())
    f.write(',\n'.join(json.dumps(m) for m in models))
    f.write('\n]}\n')
print(len(models), 'models')
