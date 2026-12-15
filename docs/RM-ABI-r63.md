# RM ABI: Register r63 (the Zero Register)

## Status

**r63 is an ABI-defined zero register. It is NOT hardwired to zero by the hardware.**

The RM ISA does not reserve any physical register slot for a constant zero.
Instead, the RM ABI assigns this role to register `r63` by convention, in the
same spirit as ARM's `xzr`/`wzr` being an architectural zero register — here
implemented as a software convention on an otherwise general-purpose register.

## Contract

1. **Process entry / startup code guarantees `r63 == 0`.** The C runtime's
   `_start` (or whatever the platform's entry point is) must clear r63 before
   transferring control to any compiled function. If a bootloader or hand-written
   entry sequence cannot guarantee this, it must explicitly execute
   `lu12i r63, 0` (or equivalent) before calling compiled code. Note: `r0` is **not** a zero
   register — `addi r63, r0, 0` would copy r0, not clear r63.

2. **All publicly visible functions may assume `r63 == 0` on entry.** Compiler-generated
   code treats r63 as read-only: it never writes r63, and uses it wherever a zero
   operand is needed (e.g. `add rd, rs, r63` as `mv`, `beq rs, r63, label` as
   `beqz`).

3. **Hand-written assembly may use r63 as a scratch register**, because it is a
   real physical register. However, **before calling or returning to any
   compiler-generated code**, the assembly must restore `r63 = 0`. Violating this
   contract is undefined behavior — compiled code will silently compute wrong
   results (e.g. a "zero" compare will compare against a non-zero value).

## Why r63 is not a normal callee-saved or caller-clobbered register

- Treating r63 as **callee-saved** would mean a callee could freely write r63
  (saving/restoring the caller's value). But compiled callers *never save r63* —
  they assume it is constant zero — so a callee that writes it for its own purposes
  and restores the caller's value is correct only if the caller's value is still
  zero. If the caller's r63 was corrupted by hand-written assembly, callee-saved
  semantics would propagate the corruption instead of containing it.

- Treating r63 as **caller-clobbered** would permit any function to write r63
  without restoring it, immediately breaking the zero-register contract for all
  subsequently called compiled code (which relies on r63 being zero for
  materializing constants, comparisons, address calculations, etc.).

- Treating it as a **normal allocatable register** would let the register allocator
  place live values in r63, which directly contradicts the ABI's zero-register
  role and would make every "zero" operand in compiled code wrong.

The only consistent model is: **r63 is read-only to compiled code, guaranteed zero
at all public function boundaries, and writable only by assembly that restores it
before re-entering compiled code.**

## Implementation notes for compiler writers

- The register allocator must mark r63 as reserved (never allocated).
- Peepholes and pseudo-instruction expansions that need a zero operand use r63.
- No compiler-generated code should emit an instruction that defines r63. The
  simulator does not hardwire r63; a write simply changes the register. This is
  intentional — it lets hand-written assembly use all 64 registers when needed,
  at the cost of requiring the ABI discipline described above.
- There is no need to change the simulator to make r63 read-only or hardwired;
  the contract is enforced by the compiler and by startup code, not by hardware.
