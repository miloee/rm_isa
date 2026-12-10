#!/usr/bin/env python3
import json, urllib.request, sys

repos = [
    ("embecosm/mibench", "master"),
    ("mageec/beebs", "master"),
    ("mcmenaminadrian/taclebench-riscv-baremetal", "master"),
    ("robertoxmed/tacle-bench-instrumented", "master"),
    ("TRDDC-TUM/wcet-benchmarks", "master"),
    ("Szpilman2/WCET-BCET-Malardalen", "main"),
    ("Mbed-TLS/mbedtls", "development"),
]

def tree(repo, branch):
    url = f"https://api.github.com/repos/{repo}/git/trees/{branch}?recursive=0"
    try:
        with urllib.request.urlopen(url, timeout=15) as r:
            d = json.load(r)
        return [t["path"] for t in d.get("tree", [])]
    except Exception as e:
        return [f"error: {e}"]

for repo, br in repos:
    print("=====", repo, "(" + br + ")")
    for p in tree(repo, br)[:40]:
        print("  ", p)
