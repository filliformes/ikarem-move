#!/usr/bin/env python3
"""The chain_params served by the adapter against module.json, plus the pages
and help.  Usage: python -I tests/check_ui.py <dump_dir>"""
import json
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
dump = Path(sys.argv[1])
module = json.loads((root / "src/module.json").read_text(encoding="utf-8"))
chain = json.loads((dump / "chain_params.json").read_text(encoding="utf-8"))
caps = module["capabilities"]
hier = caps["ui_hierarchy"]
errors = []

if chain != caps["chain_params"]:
    errors.append("chain_params differ from module.json")
if (root / "module.json").read_bytes() != (root / "src/module.json").read_bytes():
    errors.append("the two module.json differ")
keys = [p["key"] for p in chain]
if len(keys) != len(set(keys)):
    errors.append("duplicate keys")
for name, level in hier["levels"].items():
    used = level["knobs"] + [p for p in level["params"] if isinstance(p, str)]
    errors += ["%s: unknown key %s" % (name, k) for k in used if k not in keys]
    errors += ["%s: unknown level %s" % (name, p["level"]) for p in level["params"]
               if isinstance(p, dict) and p["level"] not in hier["levels"]]
    if len(level["knobs"]) > 8:
        errors.append("%s: more than 8 knobs" % name)
errors += ["short_name > 5: " + p["key"] for p in chain if len(p["short_name"]) > 5]
help_json = json.loads((root / "src/help.json").read_text(encoding="utf-8"))
errors += ["help line > 20: " + line for c in help_json["children"]
           for line in c["lines"] if len(line) > 20]
text = json.dumps([module, help_json]).lower()
errors += ["brand name in module.json or help.json" for w in ("meraki", "red panda") if w in text]
if subprocess.run([sys.executable, "-I", str(root / "scripts/gen_ui.py"), "--check"]).returncode:
    errors.append("generated files are stale")

for e in errors:
    print("FAIL", e)
print("check_ui: %d params, %d levels, %d errors" % (len(chain), len(hier["levels"]), len(errors)))
sys.exit(1 if errors else 0)
