p = "/mnt/d/dsh_workspace/docs/RM-基准移植清单.md"
s = open(p, encoding="utf-8").read()
old = "Embench 前 8 核 PASS，剩余核含后端挂死/段错误。"
new = "Embench 10 PASS（crc32、md5sum、matmult-int、nettle-sha256、nettle-aes、edn、huffbench、statemate、ud、depthconv）；6 核未通过：slre/wikisort/xgboost/aha-mont64 属 RM 后端 llc -O2 挂死或 i128 段错误，sglib-combined/nsichneu 双模拟器超时空输出，均为已知后端缺陷。"
assert old in s
open(p, "w", encoding="utf-8").write(s.replace(old, new))
print("updated")
