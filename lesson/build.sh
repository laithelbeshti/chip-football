#!/bin/sh
# Packs the engine and the brains into one page: build/lesson/index.html
cd "$(dirname "$0")" && node brains.mjs && mkdir -p ../build/lesson && python3 - <<'P'
p=open('page.html').read().replace('/*APP*/',open('app.js').read().replace('/*ATLAS*/',open('atlas.js').read()))
for k,f in ('/*ENGINE*/','engine.js'),('/*BRAINS*/','brains.js'):
    assert p.count(k)==1; p=p.replace(k,open(f).read())
open('../build/lesson/index.html','w').write(p)
P
