# Lnx C Debgr

## Task Metadata

- **Author:** Author (anonymous@example.invalid)
- **Category:** `Software`
- **Tags:** `debugging` `c` `dwarf` `ptrace` `linux` `systems` `x86-only`
- **Expert time:** 12 hours
- **Agent timeout:** 8 hours
- **CPUs:** 2
- **Memory:** 4 GB

See [instruction.md](instruction.md) for the full task instruction. Additional information on the task environment and verifier can be found in [task.toml](task.toml).

## Difficulty explanation

Toolchain, embedded and developer-tooling engineers build and maintain the source-level debuggers their teams work in; this task is that job in miniature, a C debugger for Linux x86-64 driven from a command prompt and written from scratch. The difficulty is that three unforgiving mechanisms have to be right at once: ptrace's control-flow semantics, including how step and continue differ; INT3 patching, which writes 0xcc over a live instruction and must restore the original byte before the target resumes; and reading the DWARF gcc emits to recover the line, function and symbol tables. On top of that the feature set has to be deduced rather than copied -- skip counters, breakpoint sets and the active-set list interact across re-runs in ways the command list implies but never spells out, and a source line that compiled to several separate address ranges still counts one pass per evaluation rather than one per range or one per address. The accompanying data is eleven small C programs -- loops, switch, nested calls, statements split over two lines -- written for this task and held only by the verifier; each exercises one control-flow shape, and the expected values are derived from their compiled addresses.

## Solution explanation

Three layers: a command loop, a middle layer holding the debug-info model (line/function/symbol tables) and breakpoint/set/watch state, and a ptrace wrapper. dwarfdump and objdump are shelled out to and their text parsed, so no ELF/DWARF parsing by hand. The failures concentrate in three places: adding the /proc/<pid>/maps load base to every PIE address, converting DW_OP_fbreg to rbp-relative by adding 16, and walking the saved rbp chain using the byte *before* each return address.

## Verification explanation

The verifier builds the agent's sources with the fixed gcc command, then drives the resulting debugger with scripted command sequences against eleven C targets the verifier image rebuilds from committed sources at build time, capturing the session transcript. The debugger is launched as an unprivileged user with cleared supplementary groups, so the code under test cannot read the mode-0600 test file or rewrite the root-owned reward files. Anchored regexes parse the transcript and assert exact values -- stop line numbers, skip-hit sequences, table row contents and order, register names and order, and disassembly address spans. Three checks are deliberately inexact, each because the quantity it reads is a codegen or load-time detail rather than a property of the source: stepping into a call accepts a landing on line 22 or 23, since which prologue row gcc attributes the first stop to varies, while 30 or 32 still fails and so a step that went over the call is still caught; rip is compared with the target address on its low twelve bits only, because PIE relocation randomises everything above the page offset, and a companion assertion requires rip > 0xfff so an unrelocated value cannot pass; and a line's disassembly is required to hold more instructions than the line map has rows rather than an exact count, since instructions per row varies, with the exact span endpoints and the containment of every mapped address asserted separately. Everything else is a deterministic string or number comparison; no judgement calls.

## Relevant experience

Systems programming in C on Linux, including ptrace-based process control and consuming DWARF debug info produced by gcc. Familiarity with x86-64 frame layout at -O0, PIE load-bias arithmetic, and how breakpoints are implemented with INT3 patching.
