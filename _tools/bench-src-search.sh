#!/bin/bash
set -uo pipefail
for q in beebs taclebench "malardalen wcet" scimark; do
  echo "===== query: $q"
  curl -s --max-time 15 "https://api.github.com/search/repositories?q=$(python3 -c "import urllib.parse,sys;print(urllib.parse.quote('$q'))")&per_page=8" \
    | python3 -c 'import sys,json
d=json.load(sys.stdin)
for it in d.get("items",[]):
    print(f"  {it[\"full_name\"]:45s} size={it[\"size\"]:7d} branch={it.get(\"default_branch\")}")'
done
