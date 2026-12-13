#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
awk '/ZIP_BEGIN/{f=1;next}/ZIP_END/{f=0}f' ../launcher/launcher.cpp > zipbody.inc
g++ -std=c++17 -o zip_test zip_test.cpp
./zip_test /tmp/dv_test.zip
python3 - <<'PY'
import zipfile
z = zipfile.ZipFile('/tmp/dv_test.zip')
assert z.testzip() is None
assert z.namelist() == ['pack.mcmeta', 'data/a/b.mcfunction']
assert 'привет' in z.read('data/a/b.mcfunction').decode()
print('zip OK')
PY
rm -f zipbody.inc zip_test
