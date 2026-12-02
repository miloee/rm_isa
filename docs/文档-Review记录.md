# 文档 Review 记录（2026-12-02 12:25）

> 用户指令：/loop 一直 review 现在已有的所有文档和说明，都开 git 记录。
> 本轮先做文档一致性审查（RM 项目核心文档），不展开 LLVM 后端大活。

## 审查范围

- `README.md`（项目入口）
- `RM-README.adoc`（项目总览）
- `MEMORY.md`（长期记忆）
- `docs/RM-指令集任务历史.md`（任务历史）
- `docs/RM-完整LLVM计划.md`（LLVM 后端计划）
- 旁证：`RM-ISA-Manual.adoc`、`RM-Encoding-Table.adoc`、`RM-Test-Vectors.csv`、`RM-Tools/isa_table.json`

## 事实核对

| 项目 | 实际值 | 证据 |
|---|---|---|
| ISA 手册行数 | 1549 | 直接读取 |
| 编码表指令数 | 416 | 逐行统计 |
| 测试向量条数 | 416（CSV 417 行含表头） | 直接读取 |
| isa_table.json 键数 | 416 | JSON 解析 |
| 回归测试 | 10/10（含浮点） | 此前运行结果 + MEMORY.md |
| git 基线提交 | `03277fe` | `git log` |
| docs/ 目录 | 未被 git 跟踪（本轮新增 4 个文件） | `git ls-files docs` 为空 |

## 本轮发现并修正的问题

1. `RM-README.adoc`：revdate 停在 12-01；下一步仍写「dhrystone → coremark → linpack 逐步跑通」；
   流水线写「寄存器分配」但实际是栈式分配；LLVM 官方 target 描述没区分旧骨架/新探索骨架。
   → 已改成 12-02、把三基准完成 + 完整 LLVM 转向写进下一步，区分两个 llvm-target 目录，补新工具到交付物表。
2. `MEMORY.md`：顶部还写 414 条 / 8 项测试（与代码事实 416/10 不一致）；
   「用户新指令」段没写 12:06 暂停大活。
   → 已改为 416/10，并补 12:06 状态说明。
3. `docs/RM-指令集任务历史.md`：5.4 节验证状态停在 10:20（dhrystone 461,460 步）；
   手册行数写 1548（实际 1549）。
   → 已改为「回归状态（基准跑通后）」，明确最终 528,296 步，手册行数 1549。
4. `docs/RM-完整LLVM计划.md`：M0 工具路径写 `llvm-target/RM/tools/gen-td.mjs`（不存在），
   第六节第一步仍写旧的 `llvm-target/RM`。
   → 已改成实际存在的 `llvm-target/RM-mc/utils/gen-rm-instrs.mjs`（370+46），
   第六节改成注册新骨架 + 补 46 条复杂格式 + WSL 补丁整理。

## 新增文档

- 本文件：`docs/文档-Review记录.md`（纳入 git，供后续 /loop 追踪）。

## 未改动 / 未确认

- `articles/instruction-encoding-density.md`：是编码密度科普文章（x86/ARM/RISC-V/RVM16 测量），
  与 RM 项目交付物无直接口径冲突，本轮未改。
- `rva-e/` 下的文档属于另一项目（RVM16/RVA-E），本轮不审。
- WSL LLVM 源码里的 `Triple.h`/`Triple.cpp`/`TargetDataLayout.cpp` 补丁未提交（探索态），
  `llvm-target/RM-mc/` 也未注册进 build；按用户 12:06 指令保持现状，继续暂停大活。

## 下一轮 review 清单（/loop）

1. 重新核对 `README.md` / `RM-README.adoc` / `MEMORY.md` / `docs/*.md` 的口径是否仍与 git HEAD 一致。
2. 若本轮之后有代码提交，核对「当前状态」表里的步数/CRC 是否仍与新提交一致。
3. 检查 git 提交是否包含 `docs/`（本轮之前 docs/ 从未提交过）。

---

## 第二轮 review（2026-12-02 20:06 / loop）

- 检查 git 状态：工作区 clean，HEAD = `00e201d`；上一轮文档与代码改动已全部入库。
- 重读主文档（README.md / RM-README.adoc / MEMORY.md / docs/*.md）并用 grep 交叉搜过时口径：
  - 416 条 / 10 项 / 528,296 步 / CoreMark 已知 CRC / Linpack 残差：与 README、任务历史、MEMORY 一致；
  - 仍出现的 414 条 / 8 项 / 461,460 步 / 1548 行都在**历史叙事**语境（Round 2/3 的旧记录或 `docs/RM-设计会话-116轮.md` 的原始会话摘要），属于正确历史，不是待修正错误；
  - `MEMORY.md` 虽未被 git 跟踪（.gitignore 忽略，个人记忆文件），但内容已与上轮同步，不需要入库。
- 结论：**上一轮（00e201d）review 无新问题，文档口径与当前代码/事实一致**。
- 下一轮 /loop 如仍有新提交，重点复查：README.md 当前状态表、docs/RM-指令集任务历史.md 第六节、docs/文档-Review记录.md 本段之后的追加项。
