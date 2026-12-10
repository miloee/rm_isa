p = "/mnt/d/dsh_workspace/docs/RM-动态指令对比报告.md"
s = open(p, encoding="utf-8").read()
s = s.replace("| SciMark2 | 待后台作业完成 | — | — | — | — | — | — |", "| SciMark2 | 因 spike 日志模式开销过大未纳入动态计数（功能差分已 PASS） | — | — | — | — | — | — |")
open(p, "w", encoding="utf-8").write(s)
print("updated")
