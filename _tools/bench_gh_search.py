#!/usr/bin/env python3
import json, urllib.parse, urllib.request, sys

queries = ["beebs", "taclebench", "malardalen wcet", "scimark2", "mibench"]
for q in queries:
    print("===== query:", q)
    url = "https://api.github.com/search/repositories?q=" + urllib.parse.quote(q) + "&per_page=8"
    try:
        with urllib.request.urlopen(url, timeout=15) as r:
            d = json.load(r)
        for it in d.get("items", []):
            print("  {:45s} size={:7d} branch={}".format(
                it["full_name"], it["size"], it.get("default_branch")))
    except Exception as e:
        print("  error:", e)
