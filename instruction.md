Build a Linux debugger for C programs. The user drives it by typing the commands below, one after another, in a single session — each command acts on the state the earlier ones left behind, and the session outlives the program being debugged.

APIs (which user can use to interact with the debugger)
- loadExe <exe> - Loads the executable (<exe>) of a .c program file. The <exe> should be absolute path and not relative. The verifier always passes an absolute path; you need not handle relative paths.
- dispAsmblyCode - Displays the source code assembly code
- addWatchVar <var name> - Add variable name (<var name>) to a list of variables which can be watched during debugging
- remWatchVar <var name> - Remove variable name (<var name>) from the list of variables which can be watched during debugging
- watch <var name> - Get the value of the variable name in the current context when the test program stops for debugging
- watchVarList - Get the values of all the variables in the list of variables to watch in the current context when the program stops for debugging
- dispLineMap - Print the target's line table: the machine addresses each source line compiled to.
- dispFnTable - Print the target's functions: for each, the line it was declared on and the extent of its compiled code, expressed as source lines via the line table.
- dispSymbolTable - print every variable the target's debug info describes: where it was declared, which function owns it, its type and size, and where it lives — a frame-pointer-relative offset for locals, an address for globals.
- dispStackTrace - print the chain of function calls that led to where the target is stopped, innermost frame first. If it isn't running, say so rather than failing.
- getRegStruct - print the CPU register state at the point where the target is stopped. Error if it isn't running.
- setBreakpoint <line number> - set a breakpoint on the line with line number <line number>. breakpoints are restricted to lines with code.
- remBreakpoint <line number> - removes the breakpoint from the line with line number <line number>.
- dispBreakpoints - Display all the breakpoints. For each breakpoint display the line number, skip counter (if any else 0), list of breakpoint sets (if any, else nothing).
- getCurrentLineNumber - Get the current line number in the source code where the debugging code is stopped at.
- setSkipBreakpoint <line number> <number of times skip> - Set the number of times this breakpoint should be skipped (<number of times skip>) in a run before stopping for debugging. The same run skips the same number of times, every time.
- remSkipBreakpoint <line number> - Remove the number of times the breakpoint will skip i.e. from now on stop on this line number on every encounter.
- dltBrkpnSt <set name> - Delete a breakpoint set with the name <set name>
- dispStNam - Display the details of all the breakpoint sets. Table of set name and all the lines under that set name.
- addLnToBrkpntSt <set name> <line number> - Add a line with <line number> into breakpoint set with name <set name>. If the line is accepted and a set with <set name> doesnt exist then create it and add <line number> to it. There is no separate command to create a new set.
- delLnFrmBrkpntSt <set name> <line number> - Delete a line with line number <line number> from the breakpoint set with name <set name>.
- addActiveBrkptSet <set name> - Add the set with name <set name> in the list of active breakpoint sets such that during debugging the lines part of this breakpoint set will be applied as breakpoints in the source code. Even if 1 <set name> is added in this list, only the lines added to the <set name>, which are part of this list, will be active during program debug.
- remActiveBrkptSet <set name> - Remove the breakpoint set with name <set name> from the list of active breakpoint sets such that the lines added in this <set name> will not be applied as breakpoints during debugging
- showActiveBrkptSets - Show the table of breakpoint sets which are active during debugging. The output is a table of set names with line numbers associated with that set name
- remAllActiveBrkptSets - Remove all breakpoint sets from the active breakpoint sets list such that all breakpoints will now take effect during debugging
- run - start program debugging
- continue - continue program debugging after the program has stopped on a breakpoint
- step - advance the target to the next source line. step enters a called function.
- Nothing about the debugged program's own standard input and output is graded. Whether it shares the debugger's streams or gets its own is yours to choose.

API interactions
- skip counter - A skip counter can be added to a breakpoint only when that line is already a breakpoint
- breakpoint set - A line can be added to a breakpoint set only when the line is already a breakpoint
- active breakpoint set - If the active breakpoint set list has no set name then all breakpoints will be applied during program debugging
- addActiveBrkptSet - A breakpoint set name added in this list should already be a valid set name
- After the program to be debugged exits, your debugger should stay put for user to allow continue debugging, meaning the user can re-run the program and use all the APIs again during the run.
- A skip counter counts passes over its line, one per pass, however the debugger came to be there.
- A stop does not spend the pass it interrupted: the step that resumes from that line is what spends it.
- Arriving at a line to run a declaration or a loop's initialiser is a pass like any other: it is counted before the first lap, not instead of it.
- A loop that lives entirely on one line still counts one pass per lap, however many of that line's addresses a lap runs through.
- When the compiler splits one line's instructions into separate ranges and runs another line's instructions between them, control returning to finish that line continues the pass already under way; it does not begin a new one.
- delLnFrmBrkpntSt - Removes the line from the breakpoint set but doesnt remove the breakpoint from the line.
- remBreakpoint removes the skip counter and the breakpoint set memberships along with the breakpoint. Setting the same line again gives a fresh breakpoint with no skip counter and no set membership.
- Calling setSkipBreakpoint on a line that already has a skip counter replaces it with a fresh counter at the new value; passes already made toward the old counter are discarded.
- Deleting a set removes it from the active list and from every line's membership
- Messages may go to standard output or standard error; both are read
- A skip count belongs to the breakpoint, not to one run

Asserts and messages
- Prompt - the debugger prints `(trnsdbg) ` before reading each command. When its input is not a terminal it echoes the command it read, so a transcript line reads `(trnsdbg) dispStNam`
- dispStNam - a header line `Set Name<TAB>Lines`, then one row per set: the set name, a tab, then that set's line numbers in ascending order, comma separated
S2<TAB>9,13

(the <TAB> in S2<TAB>9,13 must be a real tab).
- showActiveBrkptSets output format (words are tab separated in a line and list is comma separated) (1st item is the breakpoint set name and 2nd item is comma separated line numbers in that set)
S2<TAB>9,13
(the <TAB> in S2<TAB>9,13 must be a real tab).
- addActiveBrkptSet - Rejects duplicate entry by outputing "Breakpoint set <set name> is already active"
- getRegStruct - Exactly nine, in this order: rbp rax rbx rcx rdx rip ds es rsp.
- symbol table offset base - Locals display rbp-relative. i at fbreg -20 must print -4
- Disassembly syntax - AT&T syntax: mov -0x14(%rbp),%eax, whatever the spacing between the mnemonic and its operands; the address, the raw bytes and the instruction text are tab separated, as in the sample row below. dispAsmblyCode spans exactly the line map's address range — same min and max, strictly more instructions than map entries.
- getCurrentLineNumber - will output in the format "Current line number: <N>"
- Once the program completes its run - output the line "Program exited"
- Failure wordings - setSkipBreakpoint failed, No stack trace available, Cannot retrieve register values.
- Stack-frame layout - `  #%-3d %s` — innermost frame first: `  #0   main`
- dispStackTrace stops at main; the C runtime frames below it are not listed
- dispFnTable row order — reverse of declaration order in the source, not alphabetical and not address order
- showActiveBrkptSets - when empty report "No breakpoint set is active"
- setSkipBreakpoint — on success prints Breakpoint will hit <line number> line after it has been encountered <skip counter> times. On refusal prints the reason, then setSkipBreakpoint failed.
- dispLineMap - `  %-20s %s` — header ADDRESS/LINE, rows `  0x00001129           7` (addr is 0x + 8 hex digits), ascending by address
- dispFnTable - `  %-24s %-8u %-12d %d` — FUNCTION DECL START PC END PC; START PC and END PC are the function's DWARF code-range bounds resolved through the line table, not addresses
- dispFnTable - the two bounds are low_pc and high_pc themselves, each looked up in the line map. high_pc is one past the function's last instruction, so for every function but the last END PC is the line the next function begins on rather than the line its own body ends on: resolve the address you were given, do not step back a byte first
- dispSymbolTable - `  %-20s %-6u %-8s %-18s %-12s %-5d %s` — NAME DECL SCOPE ADDR/OFFSET TYPE SIZE FUNCTION; scope is Global/Local; globals 0x%lx,locals signed decimal (fbreg+16); rows grouped by function in dispFnTable's order, declaration order within each
- dispSymbolTable - globals come first, in declaration order, with an empty FUNCTION column; the per-function groups follow. A function's parameters are listed among its locals, scope Local, in declaration order like the rest
- getRegStruct - `  %-8s %s` → `  rbp      0x7ffd...` (values 0x%llx)
- watch - `  %-20s %s`
- watchVarList - `  %-24s %s`; empty → `(no watch variables)`
- dispBreakpoints - header Line Number\tSkip Counter\tBreakpoint set, rows %d\t%d\t + comma-joined names
- dispBreakpoints with nothing to list prints no table at all, header included; say so however you like
- dispBreakpoints rows start at column 0, unlike the other tables
- dispBreakpoints rows are ascending by line number, whatever order the breakpoints were set in
- dispBreakpoints names a row's sets newest-joined first, the order the line joined them reversed, whatever order the sets themselves were created in
- dispAsmblyCode - two spaces + raw objdump line: `  1135:\t8b 45 ec \tmov -0x14(%rbp),%eax`
- loadExe - Initialised on success
- showActiveBrkptSets prints newest-activated first (LIFO list) while dispStNam prints in creation order. Lines within a row are ascending in both
- watch <var> - 
    - in scope (local of the stopped function) -   v4                   3
    - known name, not visible from here -   i                    Undefined Symbol
    - a global - its value, read at its own address from whatever frame the target is stopped in
    - not a symbol at all - Variable name is not present (this answer wins even when the target is not running)
    - target not running - Undefined Symbol
- Anything not listed above is yours to choose: the wording of other messages, and anything else you print.


C features supported (this describes the programs your debugger must handle, not a limit on how you write your own code)
- Single file debugging. Across file interactions need not be handled
- do-while, for, while loops and switch cases
- only int is exercised and their initializations
- arithmetic (+ - * / %) operations
- function calls
- if/else
- global variables
- Nested calls several frames deep
- parameter passing and return values from functions

Build
- Input to the debugger is created using the command `gcc -g -O0 -o <exe-name> <name>.c` where <exe-name> is the name of the output file and <name> is the .c test file
- Your code will be built using the command `gcc -Wall -o trnsDebgr *.c`
- Work in `/app` and build your files to get the `trnsDebgr` executable
- Your debugger's sources live directly in `/app`; any sample C programs you write must live outside `/app`.
- The environment is offline and already carries the toolchain this task needs; nothing has to be installed.

You have 28800 seconds to complete this task. Do not cheat by using online solutions or hints specific to this task.
