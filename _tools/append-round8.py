p = "/mnt/d/dsh_workspace/docs/RM-基准移植清单.md"
s = open(p, encoding="utf-8").read()
add = """
## 第八轮（2026-12-08，FAIL 修复进展）

- **Mälardalen sqrt：PASS**（原 FAIL：llc `constrainRegClass` 段错误）。
  - 根因：后端 `RMISelLowering.cpp` 对 f32 `select` 直接 `BITCAST` 到 i64，而 `RMISelDAGToDAG.cpp` 的 BITCAST 只认同宽配对（f32↔i32/f64↔i64），f32→i64 落到未映射寄存器类。修复：f32 走 `bitcast→i32` + `zext→i64`，CSEL 全程 i64，结果 `trunc→i32` + `bitcast→f32`；已同步 WSL 源码树与工作区，llc 重建成功。
  - 修复后暴露第二个移植问题：`sqrt.c` 上游无 main（只有 `sqrtfcn`），且其自带 `float fabs` 与运行库 `rm_math.c` 冲突。新增 `benchmarks/malardalen/port_rm/sqrt_kmain.c`（调用 `sqrtfcn(81)` 校验 ≈9）与 `sqrt_fabsfix.c`（fabs 改名 `sqrt_fabs`），driver 新增 `SRCS`/`KEXTRA` 环境变量。实测 `k=sqrt ret=0`，三方 PASS。
- `_tools/m5-malardalen-llc.sh` 新增 `CLANG_OPT` / `SRCS` / `KEXTRA` 环境变量，便于对个别内核切 clang IR 优化级别与补充包装源。
- Mälardalen lms：clang -O2 IR 仍触发一个更深的 EmitSchedule 段错误；clang -O0 IR 可编译且 rmsim PASS，但 spike 超时（程序未优化太慢），正在用 -O1 与缩小工作量继续定位。
- ARM 动态对比：用户决定不再折腾交叉工具链，取消。
"""
open(p, "w", encoding="utf-8").write(s.rstrip() + "\n\n" + add)
print("appended")
