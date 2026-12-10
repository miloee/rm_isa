p = "/mnt/d/dsh_workspace/docs/RM-基准移植清单.md"
add = open("/mnt/d/dsh_workspace/_tmp/round7-append.md", encoding="utf-8").read()
cur = open(p, encoding="utf-8").read()
open(p, "w", encoding="utf-8").write(cur.rstrip() + "\n\n" + add)
print("appended", len(add), "chars")
