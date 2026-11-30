#!/usr/bin/env bash
# Builds the discovery test on a PC and checks the payloads with Python:
# valid JSON, size within the MQTT buffer, and the Jinja templates that
# Home Assistant will evaluate. Needs g++, python3 with jinja2, and a
# PlatformIO build done once (for ArduinoJson in .pio/libdeps).
set -euo pipefail
cd "$(dirname "$0")"
LIBS=$(ls -d ../../.pio/libdeps/*/ | head -1)
mkdir -p build
g++ -std=c++17 -O1 -I"$LIBS/ArduinoJson/src" -I../../src test.cpp ../../src/ha_discovery.cpp -o build/test
./build/test > build/out.jsonl
python3 - <<'PY'
import json
from jinja2 import Environment
env = Environment()
lines = [json.loads(l) for l in open('build/out.jsonl')]
configs = [l for l in lines if l['kind'] == 'config']
states = [l['payload'] for l in lines if l['kind'] == 'state']
ids = set()
for c in configs:
    p = c['payload']
    assert c['size'] < 1000, c['topic']                     # MQTT buffer is 1280 incl. topic
    assert p['unique_id'] not in ids; ids.add(p['unique_id'])
    assert c['topic'].startswith('homeassistant/') and c['topic'].endswith('/config')
    assert p['device']['identifiers'] == ['tv-ir-bridge-a1b2c3']
    vals = []
    for s in states:
        v = env.from_string(p['value_template']).render(value_json=s) if 'value_template' in p else '-'
        av = [env.from_string(a['value_template']).render(value_json=s) for a in p['availability'] if 'value_template' in a]
        vals.append(v + (' [' + ','.join(av) + ']' if av else ''))
    print(f"{c['topic']:60} {c['size']:4} B  " + ' | '.join(vals))
print(f"{len(configs)} configs OK")
PY
