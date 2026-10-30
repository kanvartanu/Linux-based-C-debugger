"""
Regression tests for the step / skip-counter rules in trnsDebgr.

A `step` that LEAVES a breakpointed line executes that line, so it spends
one of that line's remaining skips.

A line owns several machine addresses -- a loop header owns its initialiser,
its jump, its increment and its test -- but all of them belong to one pass
over that line, so the line counts as reached once per pass.  That is what
makes a skip count on a loop header mean laps rather than instructions.

A skip count belongs to the breakpoint, not to one run: every run reloads
the counts as last set, so the same program under the same configuration
stops in the same place every time.

Eleven fixtures.  None carries a header comment; the tests address their lines
by number.

  step_skip_test.c       puts x++ on line 14 inside a 10-iteration loop, so
                         the line walk is 14 -> 15 -> 12 -> 14.

  loop_skip_test.c       is the program the cdbg reference transcripts were
                         recorded against.  x++ is on line 7 inside the loop
                         that starts on line 6, and lines 8 and 9 add two
                         more increments after the loop, so it returns 12.

  while_skip_test.c      a while header on line 6: two addresses, one pass.

  dowhile_skip_test.c    the same loop with its test at the bottom, line 10:
                         one address, so the rule above cannot bite.

  switch_skip_test.c     a switch on line 7: two addresses, the remainder
                         and the dispatch.

  multiline_skip_test.c  one statement split over lines 7 and 8, labelled
                         7 -> 8 -> 7.  Line 7 owns three addresses with line
                         8's in the middle of them; line 8 owns one.

  deep_skip_test.c       main -> lvl1 -> lvl2 -> lvl3 -> lvl4, bodies on 23,
                         17, 11 and 5.  Each level adds 1 on the way down, so
                         the four parameters hold 0, 1, 2 and 3 at once.

  inline_for_skip_test.c a declaration and a whole for loop sharing line 5:
                         six addresses, the first of them running before
                         anything on the line is initialised.

  skip_in_sets_test.c    ten lines, 8 to 17, inside a three-lap loop, so a
                         skip counter on any of them is observable as a line
                         that goes missing from the early laps.

  sets_scenario_test.c   ten one-shot statements on lines 5 to 14, nothing
                         looping, so a stop list is a plain record of which
                         breakpoints were armed.

  global_scope_test.c    two file-scope variables on lines 2 and 3 that both
                         functions read and write, so the symbol table has to
                         carry static addresses and frame offsets at once.

Set TRNSDBGR to point the tests at a different build of the debugger.
"""

import os
import re
import signal
import subprocess
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
FIXTURES = os.path.join(HERE, "test_folder")
DEBUGGER = os.environ.get("TRNSDBGR", os.path.join(HERE, "trnsDebgr"))

# The debugger shells out to objdump and dwarfdump and reads the results back
# from files it writes in its working directory, so it runs from a scratch
# directory that is writable and starts empty.
SCRATCH = tempfile.mkdtemp(prefix="trnsdbgr-")
os.chmod(SCRATCH, 0o777)

# This file is the answer key, and the debugger under test runs as a child of
# this process -- as root in the verifier image, where it could read the file
# and print the values the assertions expect. Run it as an unprivileged user
# that cannot read it instead. Locally, where the suite is not run as root,
# there is nothing to drop and the subject runs as the current user.
# "nobody" alone would set only the uid, leaving the subject with gid 0 and
# root's supplementary groups; name the group and clear the extras too. Both
# take names rather than ids, so neither pwd nor grp has to be imported.
SUBJECT_USER = "nobody" if os.geteuid() == 0 else None
SUBJECT_GROUP = "nogroup" if SUBJECT_USER else None
SUBJECT_EXTRA_GROUPS = [] if SUBJECT_USER else None
STEP_TARGET = os.path.join(FIXTURES, "step_skip_test")
LOOP_TARGET = os.path.join(FIXTURES, "loop_skip_test")
WHILE_TARGET = os.path.join(FIXTURES, "while_skip_test")
DOWHILE_TARGET = os.path.join(FIXTURES, "dowhile_skip_test")
SWITCH_TARGET = os.path.join(FIXTURES, "switch_skip_test")
MULTILINE_TARGET = os.path.join(FIXTURES, "multiline_skip_test")
DEEP_TARGET = os.path.join(FIXTURES, "deep_skip_test")
INLINE_FOR_TARGET = os.path.join(FIXTURES, "inline_for_skip_test")
SKIP_SETS_TARGET = os.path.join(FIXTURES, "skip_in_sets_test")
SETS_TARGET = os.path.join(FIXTURES, "sets_scenario_test")
GLOBAL_TARGET = os.path.join(FIXTURES, "global_scope_test")
TIMEOUT = 30

# Park on line 14 with x = 0, allow 3 skips, step twice, then continue.
# The first step leaves line 14 and spends a skip, so continue has 2 left,
# passes x = 1 and x = 2, and stops on x = 3.
STEP_OFF_BREAKPOINT = [
    "loadExe " + STEP_TARGET,
    "setBreakpoint 14",
    "addWatchVar x",
    "run",
    "setSkipBreakpoint 14 3",
    "step",
    "step",
    "continue",
    "watch x",
]

# cdbg transcript 1.  run stops on encounter 3 (x = 2).  Two steps walk
# 7 -> 6 -> 7 spending nothing, because line 7's counter is exhausted.
# The counter is then reset to 2 and one more step LEAVES line 7, spending
# one of the two.  continue has 1 left, passes x = 4, and stops on x = 5.
TRANSCRIPT_ONE = [
    "loadExe " + LOOP_TARGET,
    "setBreakpoint 7",
    "setSkipBreakpoint 7 2",
    "addWatchVar x",
    "run",
    "watch x",
    "step",
    "step",
    "setSkipBreakpoint 7 2",
    "step",
    "continue",
    "watch x",
]

# cdbg transcript 2.  Same opening, but the last setSkipBreakpoint comes
# immediately before continue and overwrites whatever stepping spent, so
# continue always has a full 2 and stops on line 7 with x = 7.
#
# The rest of the transcript arms line 6 -- the `for` line -- and continues.
# Line 6 owns four addresses: the initialiser, the jump to the condition,
# the increment and the condition itself.  All four belong to one pass over
# the loop header, so the line counts once a lap.  Seven laps are already
# done by this point, so line 6's skip of 3 is spent on the three that are
# left and the continue runs the program out to exit: there is no fourth
# arrival for it to stop on.
#
# The re-run is the interesting part.  Both counters go back to what was
# last set, 3 and 4, so the second run is a fresh start and stops exactly
# where SKIP_ON_BOTH_LINES stops: line 6, x = 3.
#
# cdbg's transcript also asked for setSkipBreakpoint on lines 8 and 15 here.
# Both are refused -- line 8 has no breakpoint on it and line 15 is past the
# end of the file -- so they did nothing for the transcript and are covered
# on their own below instead.
TRANSCRIPT_TWO = [
    "loadExe " + LOOP_TARGET,
    "setBreakpoint 7",
    "setSkipBreakpoint 7 2",
    "addWatchVar x",
    "run",
    "step",
    "step",
    "setSkipBreakpoint 7 3",
    "step",
    "step",
    "step",
    "setSkipBreakpoint 7 2",
    "continue",
    "getCurrentLineNumber",
    "watch x",
    "setBreakpoint 6",
    "setSkipBreakpoint 6 3",
    "setSkipBreakpoint 7 4",
    "continue",
    "getCurrentLineNumber",
    "watch x",
    "run",
    "getCurrentLineNumber",
    "watch x",
]


# cdbg transcript 3.  Breakpoints on both 6 and 7, skipping 3 and 4.  Line 6
# owns four addresses and line 7 owns one, so line 6 is encountered three
# times (initialiser, jump, condition) before line 7 is reached even once.
# Its skip of 3 is therefore spent first, and the stop lands on line 6's
# fourth encounter -- the l++ -- by which point x++ has run once, so x = 1.
#
# cdbg stops on line 7 at x = 4.  That is the one-address-per-line
# limitation again: arming only 0x1134 makes line 6 a once-per-run event, so
# a skip of 3 on it can never expire and only line 7's counter is in play.
SKIP_ON_BOTH_LINES = [
    "loadExe " + LOOP_TARGET,
    "setBreakpoint 7",
    "setBreakpoint 6",
    "setSkipBreakpoint 7 4",
    "setSkipBreakpoint 6 3",
    "addWatchVar x",
    "run",
    "getCurrentLineNumber",
    "watch x",
]


# Skip counters belong to the breakpoint, not to a run.  The first run
# spends line 7's two skips and stops at x = 2; the second run gets them
# back and stops at x = 2 again.  Carrying the spent counter over gives
# x = 0 on the second run, which is what the debugger used to do.
RERUN_RELOADS_COUNTER = [
    "loadExe " + LOOP_TARGET,
    "setBreakpoint 7",
    "setSkipBreakpoint 7 2",
    "addWatchVar x",
    "run",
    "watch x",
    "run",
    "watch x",
]

# Line 8 is reached once, so a skip of 2 swallows it and the program exits
# with one skip still unspent.  dispBreakpoints afterwards reads 2 again,
# not the 1 that was left when the program ended.
EXIT_RELOADS_COUNTER = [
    "loadExe " + LOOP_TARGET,
    "setBreakpoint 8",
    "setSkipBreakpoint 8 2",
    "run",
    "dispBreakpoints",
]


# setSkipBreakpoint needs a breakpoint on the line before it will take one.
# Line 8 is the x++ after the loop, so it is reached exactly once: a skip of
# 2 there swallows that only encounter and the program runs to exit.  That
# makes the difference between the request being taken and being refused
# visible in how the program behaves, with no need to read the message.
SKIP_BEFORE_BREAKPOINT = [
    "loadExe " + LOOP_TARGET,
    "setSkipBreakpoint 8 2",
    "setBreakpoint 8",
    "addWatchVar x",
    "run",
    "getCurrentLineNumber",
    "watch x",
]

# The control: the same two commands the other way round.
SKIP_AFTER_BREAKPOINT = [
    "loadExe " + LOOP_TARGET,
    "setBreakpoint 8",
    "setSkipBreakpoint 8 2",
    "addWatchVar x",
    "run",
    "getCurrentLineNumber",
    "watch x",
]

# Line 15 is past the end of an 11-line file.  The refusal is checked by what
# it left behind rather than by what it said: nothing in the breakpoint table,
# and the count of 2 not stashed and handed to the next breakpoint made.
SKIP_ON_UNKNOWN_LINE = [
    "loadExe " + LOOP_TARGET,
    "setSkipBreakpoint 15 2",
    "dispBreakpoints",
    "setBreakpoint 8",
    "dispBreakpoints",
    "addWatchVar x",
    "run",
    "getCurrentLineNumber",
    "watch x",
]


# setBreakpoint, setSkipBreakpoint, remBreakpoint: removing the breakpoint
# takes its skip with it.  Re-adding the line afterwards gives a plain
# breakpoint that stops on the first encounter.
REMOVE_BREAKPOINT_DROPS_SKIP = [
    "loadExe " + LOOP_TARGET,
    "setBreakpoint 7",
    "setSkipBreakpoint 7 2",
    "remBreakpoint 7",
    "dispBreakpoints",
    "setBreakpoint 7",
    "addWatchVar x",
    "run",
    "watch x",
]

# remSkipBreakpoint drops the skip and keeps the breakpoint -- and the drop
# has to outlive the run, or the reload at the start of the next one would
# quietly put the skip back.
REMOVE_SKIP_KEEPS_BREAKPOINT = [
    "loadExe " + LOOP_TARGET,
    "setBreakpoint 7",
    "setSkipBreakpoint 7 2",
    "remSkipBreakpoint 7",
    "dispBreakpoints",
    "addWatchVar x",
    "run",
    "watch x",
    "run",
    "watch x",
]


# Four nested calls, one breakpoint in each body.  main calls lvl1 calls lvl2
# calls lvl3 calls lvl4, and each level adds 1 to what it passes down, so the
# four parameters hold 0, 1, 2 and 3 at the same moment -- distinct, which is
# what makes the scoping check below mean something.
DEEP_DESCENT = [
    "loadExe " + DEEP_TARGET,
    "setBreakpoint 23",
    "setBreakpoint 17",
    "setBreakpoint 11",
    "setBreakpoint 5",
    "addWatchVar v1",
    "addWatchVar v2",
    "addWatchVar v3",
    "addWatchVar v4",
    "run",
    "getCurrentLineNumber",
    "watch v1",
    "continue",
    "getCurrentLineNumber",
    "watch v2",
    "continue",
    "getCurrentLineNumber",
    "watch v3",
    "continue",
    "getCurrentLineNumber",
    "watch v4",
]

# Stop in lvl4, four frames below main, and ask who called.
DEEP_STACK = [
    "loadExe " + DEEP_TARGET,
    "setBreakpoint 5",
    "run",
    "dispStackTrace",
]

# The control: the same command with only main on the stack.
SHALLOW_STACK = [
    "loadExe " + DEEP_TARGET,
    "setBreakpoint 29",
    "run",
    "dispStackTrace",
]


# Ten one-shot lines, 5 to 14.  S1 takes 5, 9 and 13; S2 takes 9, 11 and 14,
# so the two sets share line 9 and cover five lines between them.  Each phase
# runs to exit, so the continues per phase are exactly the stops expected:
# all ten with no set active, then S1's three, then the five in the union.
SETS_THREE_PHASES = (
    ["loadExe " + SETS_TARGET]
    + ["setBreakpoint %d" % n for n in range(5, 15)]
    + ["addLnToBrkpntSt S1 %d" % n for n in (5, 9, 13)]
    + ["addLnToBrkpntSt S2 %d" % n for n in (9, 11, 14)]
    + ["run"] + ["getCurrentLineNumber", "continue"] * 10
    + ["addActiveBrkptSet S1", "run"] + ["getCurrentLineNumber", "continue"] * 3
    + ["addActiveBrkptSet S2", "run"] + ["getCurrentLineNumber", "continue"] * 5
)

# Fourth phase, deactivating both sets: the active list empties and the
# fallback arms every breakpoint again.
SETS_SCENARIO = (
    SETS_THREE_PHASES
    + ["remAllActiveBrkptSets", "run"] + ["getCurrentLineNumber", "continue"] * 10
)

# Fourth phase, deleting both sets outright.  The breakpoints must survive --
# deleting a set is not deleting its lines -- and the deleted names must not
# linger in the active list, where they would match nothing and arm nothing.
SETS_DELETED = (
    SETS_THREE_PHASES
    + ["dltBrkpnSt S1", "dltBrkpnSt S2", "dispBreakpoints", "showActiveBrkptSets"]
    + ["run"] + ["getCurrentLineNumber", "continue"] * 10
)


def laps(*groups):
    """Lap-by-lap line numbers as the flat list of strings stop_lines returns."""
    return [str(n) for group in groups for n in group]


ALL_TEN = (8, 9, 10, 11, 12, 13, 14, 15, 16, 17)

# Ten breakpoints on lines 8 to 17 of a three-lap loop.  S1 = {9, 12, 14} and
# S2 = {12, 16, 17} share line 12.  Skip 2 sits on line 10 (in neither set),
# line 16 (in S2 only) and line 12 (shared), so each phase below exercises a
# different subset of the three counters.  Each entry is the command that
# changes the configuration and the stops the run after it must produce.
MIXED_PHASES = [
    ("addActiveBrkptSet S1",
     # S1 arms 9, 12 and 14.  Line 12 is the only one of those carrying a
     # counter, so exactly one of the three is in play; the counters on 10
     # and 16 sit idle because nothing arms their lines.
     laps((9, 14), (9, 14), (9, 12, 14))),
    ("remActiveBrkptSet S1",
     # The active list is empty now, so the fallback arms all ten and all
     # three counters suppress their line for two laps.
     laps((8, 9, 11, 13, 14, 15, 17), (8, 9, 11, 13, 14, 15, 17), ALL_TEN)),
    ("addActiveBrkptSet S2",
     # S2 arms 12, 16 and 17: both of S2's counters, none of S1's lines.
     laps((17,), (17,), (12, 16, 17))),
    ("addActiveBrkptSet S1",
     # Both sets, so the union 9, 12, 14, 16, 17.  The same two counters as
     # the last phase, with more lines around them.
     laps((9, 14, 17), (9, 14, 17), (9, 12, 14, 16, 17))),
    ("remSkipBreakpoint 12",
     # The shared line loses its counter and starts firing every lap.
     laps((9, 12, 14, 17), (9, 12, 14, 17), (9, 12, 14, 16, 17))),
    ("remSkipBreakpoint 10",
     # Line 10 is in neither set, so it is not armed here and this phase is
     # identical to the last.  The removal is real but only becomes visible
     # in the next phase, where line 10 fires on every lap.
     laps((9, 12, 14, 17), (9, 12, 14, 17), (9, 12, 14, 16, 17))),
    ("remAllActiveBrkptSets",
     # All ten armed again with only line 16's counter left.  Lines 10 and 12
     # firing on every lap is what proves the two removals took effect.
     laps((8, 9, 10, 11, 12, 13, 14, 15, 17),
          (8, 9, 10, 11, 12, 13, 14, 15, 17), ALL_TEN)),
]

MIXED_SKIPS_AND_SETS = (
    ["loadExe " + SKIP_SETS_TARGET]
    + ["setBreakpoint %d" % n for n in range(8, 18)]
    + ["addLnToBrkpntSt S1 %d" % n for n in (9, 12, 14)]
    + ["addLnToBrkpntSt S2 %d" % n for n in (12, 16, 17)]
    + ["setSkipBreakpoint %d 2" % n for n in (10, 16, 12)]
    + ["dispBreakpoints"]
    + [c for command, stops in MIXED_PHASES
       for c in [command, "run"] + ["getCurrentLineNumber", "continue"] * len(stops)]
)


def kill_subject_group(proc):
    """Kill the subject's whole session, including anything it forked off."""
    try:
        os.killpg(proc.pid, signal.SIGKILL)
    except (OSError, ProcessLookupError):
        pass
    try:
        proc.wait(timeout=5)
    except subprocess.TimeoutExpired:
        pass


def run_debugger(commands):
    """Feed commands to trnsDebgr on stdin and return everything it printed.

    The transcript is captured to an unlinked temp file rather than a pipe: a
    daemonised grandchild holding a pipe open would keep the read blocked long
    past TIMEOUT.  start_new_session puts the subject in its own process group
    so everything it spawned can be killed once the session is over, whether it
    exited on its own or ran out of time.
    """
    with tempfile.TemporaryFile(mode="w+") as sink:
        proc = subprocess.Popen(
            [DEBUGGER],
            stdin=subprocess.PIPE,
            stdout=sink,
            stderr=subprocess.STDOUT,
            universal_newlines=True,
            cwd=SCRATCH,
            user=SUBJECT_USER,
            group=SUBJECT_GROUP,
            extra_groups=SUBJECT_EXTRA_GROUPS,
            start_new_session=True,
        )
        try:
            proc.communicate(input="\n".join(commands) + "\n", timeout=TIMEOUT)
        finally:
            kill_subject_group(proc)
        sink.seek(0)
        return sink.read()


def watched_values(output, var="x"):
    """Every value trnsDebgr printed for one watched variable, in order."""
    return re.findall(r"^\s+%s\s+(\S+)\s*$" % re.escape(var), output, re.M)


def watch_lists(output):
    """One (name, value) list per watchVarList call, [] when it reported none.

    Rows are indented.  The debugged program may share the debugger's streams
    and its own writing starts at column 0, so the indent keeps it out.
    """
    readings = []
    for chunk in output.split("(trnsdbg) watchVarList\n")[1:]:
        block = chunk.split("(trnsdbg) ")[0]
        if "(no watch variables)" in block:
            readings.append([])
            continue
        readings.append([(m.group(1), m.group(2).strip()) for m in
                         re.finditer(r"^ +(\S+) +(\S.*?) *$", block, re.M)])
    return readings


def watch_replies(output, var):
    """What the debugger answered each `watch <var>`, one entry per call.

    A `  <name>  <value>` row reduces to the value; a bare refusal is kept as
    it was written, so the two refusal wordings stay distinguishable.
    """
    replies = []
    for chunk in output.split("(trnsdbg) watch %s\n" % var)[1:]:
        block = chunk.split("(trnsdbg) ")[0].strip()
        first = block.splitlines()[0] if block else ""
        m = re.match(r"\s*%s\s+(\S.*?)\s*$" % re.escape(var), first)
        replies.append(m.group(1) if m else first.strip())
    return replies


def stop_lines(output):
    """Every line number trnsDebgr reported it was stopped on, in order."""
    return re.findall(r"^Current line number: (\d+)\s*$", output, re.M)


def stops_before_exit(output):
    """The stops reported while the program was still running.

    getCurrentLineNumber asked once the program has exited is asking after a
    target that is no longer there, and instruction.md pins no answer for
    that case -- a number, a message, silence are all fair readings.  So a
    run that met no breakpoint is checked over the transcript up to
    "Program exited"; if the program never reached it, the whole transcript
    is read and a stop anywhere in it still counts.
    """
    return stop_lines(output.split("Program exited")[0])


def accepted_skips(output):
    """The (line, count) pairs setSkipBreakpoint reported it had accepted.

    Matching on the one message that means success keeps these tests off
    the wording of the failures, which is free to change: a line missing
    from here was refused, whatever it was told.  A refusal also prints the
    fixed `setSkipBreakpoint failed` line, which the tests below assert on
    directly.
    """
    return re.findall(
        r"^Breakpoint will hit (\d+) line after it has been encountered (\d+) times",
        output, re.M)


def listed_skips(output, lnno):
    """Every skip count dispBreakpoints printed for one line, in order."""
    return re.findall(r"^%d\t(\d+)\t" % lnno, output, re.M)


def listed_sets(output):
    """dispBreakpoints as {line number: [set names]}; [] where none claim it."""
    rows = re.findall(r"^(\d+)\t\d+\t(\S*)\s*$", output, re.M)
    return {int(ln): [n for n in names.split(",") if n] for ln, names in rows}


def listed_lines(output):
    """The line numbers dispBreakpoints printed, in the order it printed them.

    listed_sets answers what each row says and throws the order away; this
    keeps the order and throws the contents away, which is what the sorting
    rule needs.
    """
    return [int(n) for n in re.findall(r"^(\d+)\t\d+\t", output, re.M)]


def active_sets(output):
    """One list of names per showActiveBrkptSets call, [] when it reported none.

    Only tab-separated rows count.  The debugged program may share the
    debugger's streams, so a line of its output can land anywhere in the
    transcript; a set row always carries its lines after a tab, and anything
    without one is somebody else's writing.
    """
    readings = []
    for chunk in output.split("(trnsdbg) showActiveBrkptSets\n")[1:]:
        block = chunk.split("(trnsdbg) ")[0]
        readings.append([] if "No breakpoint set is active" in block
                        else [ln.split("\t")[0] for ln in block.splitlines()
                              if "\t" in ln])
    return readings


def set_rows(output, command):
    """The last dispStNam / showActiveBrkptSets listing as {name: [lines]}."""
    block = output.split("(trnsdbg) %s\n" % command)[-1].split("(trnsdbg) ")[0]
    rows = {}
    for ln in block.splitlines():
        if "\t" not in ln or ln.startswith("Set Name"):
            continue
        name, lines = ln.split("\t", 1)
        rows[name] = [int(n) for n in lines.split(",") if n]
    return rows


def set_order(output, command):
    """The names in the last dispStNam / showActiveBrkptSets listing, in order.

    set_rows answers what each set holds; this answers the order they were
    printed in, which dispStNam and showActiveBrkptSets deliberately differ on.
    """
    block = output.split("(trnsdbg) %s\n" % command)[-1].split("(trnsdbg) ")[0]
    return [ln.split("\t")[0] for ln in block.splitlines()
            if "\t" in ln and not ln.startswith("Set Name")]


def stops_per_run(output):
    """Split the transcript at each program exit and list each run's stops."""
    return [stop_lines(chunk) for chunk in output.split("Program exited")[:-1]]


def stack_frames(output):
    """The function names dispStackTrace printed, innermost caller first."""
    return re.findall(r"^  #\d+\s+(\S+)\s*$", output, re.M)


def stack_traces(output):
    """One frame list per dispStackTrace call, [] when it reported none."""
    return [stack_frames(chunk.split("(trnsdbg) ")[0])
            for chunk in output.split("(trnsdbg) dispStackTrace\n")[1:]]


def line_map(output):
    """dispLineMap as [(address, line number)] in the order it printed them."""
    return [(int(a, 16), int(n)) for a, n in
            re.findall(r"^  (0x[0-9a-f]{8}) +(\d+)$", output, re.M)]


def fn_table(output):
    """dispFnTable as [(name, decl line, start PC, end PC)]."""
    return [(n, int(d), int(st), int(e)) for n, d, st, e in
            re.findall(r"^  (\S+) +(\d+) +(\d+) +(\d+)$", output, re.M)]


def symbol_table(output):
    """dispSymbolTable as [(name, decl, scope, loc, type, size, function)].

    Fixed-width columns, because TYPE and FUNCTION can both be empty.  Rows
    whose DECL is not a number are the header.
    """
    rows = []
    for m in re.finditer(r"^  (.{20}) (.{6}) (.{8}) (.{18}) (.{12}) (.{5}) ?(.*)$",
                         output, re.M):
        name, decl, scope, loc, typ, size, fn = (g.strip() for g in m.groups())
        if decl.isdigit():
            rows.append((name, int(decl), scope, loc, typ, int(size), fn))
    return rows


def reg_struct(output):
    """getRegStruct as [(register name, value)] in the order it printed them."""
    return re.findall(r"^  ([a-z][a-z0-9]*) +(0x[0-9a-f]+)$", output, re.M)


def disasm_addrs(output):
    """The set of instruction offsets dispAsmblyCode listed."""
    return set(int(a, 16) for a in re.findall(r"^ +([0-9a-f]+):\t", output, re.M))


def skip_to_stop(target, lnno, skips, var="i"):
    """Arm one line with a skip count, run, and report where it stopped."""
    output = run_debugger([
        "loadExe " + target,
        "setBreakpoint %d" % lnno,
        "setSkipBreakpoint %d %d" % (lnno, skips),
        "addWatchVar " + var,
        "run",
        "getCurrentLineNumber",
        "watch " + var,
    ])
    return stop_lines(output), watched_values(output, var), output


def test_debugger_and_fixtures_exist():
    """The debugger and every program it debugs are built.

    Expect: the debugger and all ten fixture binaries are on disk.
    Assert: os.path.exists holds for the debugger and for each of the ten
            targets.
    """
    assert os.path.exists(DEBUGGER), f"debugger not built: {DEBUGGER}"

    for target in (STEP_TARGET, LOOP_TARGET, WHILE_TARGET, DOWHILE_TARGET,
                   SWITCH_TARGET, MULTILINE_TARGET, DEEP_TARGET,
                   INLINE_FOR_TARGET, SETS_TARGET,
                   SKIP_SETS_TARGET):
        assert os.path.exists(target), f"fixture not built: {target}"


def test_loadExe_reports_the_executable_is_initialised():
    """loadExe answers Initialised, once, and that is all it answers.

    Every other test leans on the load having happened; this one checks the
    debugger says so.  A second command follows it so the word is read out
    of loadExe's own reply rather than found anywhere in the transcript.

    Expect: Initialised printed exactly once, inside loadExe's reply.
    Assert: the count over the whole transcript, and that the reply carries
            it.
    """
    output = run_debugger(["loadExe " + DEEP_TARGET, "dispBreakpoints"])
    reply = output.split("(trnsdbg) loadExe %s\n" % DEEP_TARGET)[-1]
    reply = reply.split("(trnsdbg) ")[0]

    assert output.count("Initialised") == 1, (
        f"expected one Initialised, got {output.count('Initialised')}\n{output}"
    )
    assert "Initialised" in reply, (
        f"loadExe did not report Initialised in its own reply\n{output}"
    )


def test_step_off_breakpoint_spends_a_skip():
    """Stepping off line 14 spends a skip, so continue stops at x = 3.

    x = 3 identifies this rule uniquely.  Charging the skip on arrival at
    line 14 rather than on departure gives 4, and not charging it at all
    also gives 4, so this assertion separates all three.

    Expect: x = 3 after two steps and a continue.
    Assert: at least one x was printed; the last one is "3".
    """
    output = run_debugger(STEP_OFF_BREAKPOINT)
    values = watched_values(output)

    assert values, f"debugger printed no value for x\n{output}"
    assert values[-1] == "3", (
        f"expected x = 3 after two steps and continue, got {values[-1]!r}\n"
        f"{output}"
    )


def test_step_after_reset_counter_stops_one_encounter_early():
    """cdbg transcript 1: x is 2 at the first stop and 5 after continue.

    The step taken after the counter is reset to 2 leaves line 7, which
    spends one of them.  That is the only step in this sequence that costs
    anything, and it is what makes continue stop on x = 5.

    Expect: x = 2 at the first stop, x = 5 after continue.
    Assert: values == ["2", "5"].
    """
    output = run_debugger(TRANSCRIPT_ONE)
    values = watched_values(output)

    assert values == ["2", "5"], (
        f"expected x values ['2', '5'], got {values}\n{output}"
    )


def test_breakpoint_on_a_for_line_fires_every_lap():
    """cdbg transcript 2: line 7 at x = 7, the loop runs out, then line 6
    at x = 3.

    A breakpoint on a `for` line has to cover every address that line owns,
    not just the first one.  Line 6 owns the initialiser, the jump to the
    condition, the increment and the condition; arming only the first makes
    line 6 a once-per-run event, and a skip of 3 on it could never expire.

    Three separate things are checked.  The opening still stops on line 7
    with x = 7, so covering the extra addresses did not disturb line 7.  The
    continue after line 6 is armed spends line 6's three skips on the three
    laps that are left and reaches the end of the program, because a skip of
    3 asks to pass more arrivals than the loop still has.  And the re-run,
    with both counters restored to 3 and 4, stops on line 6 at x = 3 -- the
    same place a first run with that configuration stops.

    Expect: line 7 at x = 7, then the loop runs out, then the re-run stops on
            line 6 at x = 3.
    Assert: stop_lines == ["7", "6"]; watched_values == ["7", "3"]; "Program
            exited" is in the output.
    """
    output = run_debugger(TRANSCRIPT_TWO)

    assert stop_lines(output) == ["7", "6"], (
        f"expected stops on lines 7 then 6, got {stop_lines(output)}\n{output}"
    )
    assert watched_values(output) == ["7", "3"], (
        f"expected x values ['7', '3'], got {watched_values(output)}\n{output}"
    )
    assert "Program exited" in output, (
        f"expected the second continue to run the loop out\n{output}"
    )


def test_skip_before_breakpoint_is_refused():
    """setSkipBreakpoint 8 2 is refused while line 8 has no breakpoint.

    Rather than matching the wording of the refusal, this checks that the
    request had no effect.  Line 8 is reached exactly once, so a skip of 2
    would swallow that encounter and the program would run to exit; it stops
    on line 8 instead, which says the skip was never recorded.

    Expect: the skip is refused, so the run stops on line 8 with x = 10 instead
            of exiting.
    Assert: "setSkipBreakpoint failed" is in the output; accepted_skips == [];
            "Program exited" is not; stop_lines == ["8"]; watched_values
            == ["10"].
    """
    output = run_debugger(SKIP_BEFORE_BREAKPOINT)

    assert "setSkipBreakpoint failed" in output, (
        f"the refusal was not reported as a failure\n{output}"
    )
    assert accepted_skips(output) == [], (
        f"setSkipBreakpoint reported success it should have refused\n{output}"
    )
    assert "Program exited" not in output, (
        f"the refused skip was applied anyway and swallowed line 8\n{output}"
    )
    assert stop_lines(output) == ["8"], (
        f"expected a stop on line 8, got {stop_lines(output)}\n{output}"
    )
    assert watched_values(output) == ["10"], (
        f"expected x = 10 at line 8, got {watched_values(output)}\n{output}"
    )


def test_skip_after_breakpoint_is_accepted():
    """The same skip, asked for after setBreakpoint 8, is accepted.

    The control for the test above, the same two commands the other way
    round.  Acceptance is read off the run, not off the reply: line 8 is
    reached once, the skip of 2 swallows that one encounter, so the program
    never stops and goes straight to exit.  The test above ran this same
    program and stopped on line 8, so the ordering is the only difference.

    Expect: no stop at all, and the program exits.
    Assert: stops_before_exit == []; nothing watchable; "Program exited".
    """
    output = run_debugger(SKIP_AFTER_BREAKPOINT)

    assert stops_before_exit(output) == [], (
        f"expected the skip to swallow line 8's one encounter, "
        f"got stops on {stops_before_exit(output)}\n{output}"
    )
    assert watched_values(output) == [], (
        f"expected nothing watchable with the program never stopped, "
        f"got {watched_values(output)}\n{output}"
    )
    assert "Program exited" in output, (
        f"expected the program to run to exit\n{output}"
    )


def test_setBreakpoint_refuses_a_line_with_no_code():
    """Lines 1 and 2 compiled to nothing and line 99 is past the end of the
    file, so none of the three can carry a breakpoint.

    Breakpoints are restricted to lines with code, and this fixture's line
    map starts at 3 -- the #include and the declaration above it have no
    address to patch.  A refusal has no pinned wording, so what is checked
    is the state it left behind: nothing listed, and a run that meets no
    breakpoint at all and goes straight through to exit.

    Expect: an empty listing, then a clean run to completion.
    Assert: "Line Number" is not in the output, "Program exited" is, and no
            stop was reported while the program was running.
    """
    output = run_debugger(["loadExe " + SETS_TARGET,
                           "setBreakpoint 1", "setBreakpoint 2",
                           "setBreakpoint 99", "dispBreakpoints",
                           "run", "getCurrentLineNumber"])

    assert "Line Number" not in output, (
        f"a line with no code was accepted as a breakpoint\n{output}"
    )
    assert "Program exited" in output, (
        f"expected the run to finish having met no breakpoint\n{output}"
    )
    assert stops_before_exit(output) == [], (
        f"expected no stop while the program ran, "
        f"got {stops_before_exit(output)}\n{output}"
    )


def test_skip_on_a_line_with_no_code_is_refused():
    """setSkipBreakpoint 15 2 is refused; the file is 11 lines long.

    The other way the command can fail, checked by what the refusal left
    behind rather than by what it said.  Nothing may appear in the breakpoint
    table, and the count of 2 may not be stashed and handed to whatever
    breakpoint is made next: line 8, set afterwards, still stops on its very
    first encounter, with x at 10 rather than at some later value.

    Expect: no breakpoint from the refused command, then one plain breakpoint
            on line 8 with no skip, stopping on its first encounter.
    Assert: listed_sets == {8: []}; listed_skips(8) == ["0"];
            stop_lines == ["8"]; watched_values == ["10"].
    """
    output = run_debugger(SKIP_ON_UNKNOWN_LINE)

    assert listed_sets(output) == {8: []}, (
        f"expected line 8 the only breakpoint ever listed, "
        f"got {listed_sets(output)}\n{output}"
    )
    assert listed_skips(output, 8) == ["0"], (
        f"expected line 8 to carry no skip, "
        f"got {listed_skips(output, 8)}\n{output}"
    )
    assert stop_lines(output) == ["8"], (
        f"expected one stop on line 8, got {stop_lines(output)}\n{output}"
    )
    assert watched_values(output) == ["10"], (
        f"expected x = 10 at line 8's first encounter, "
        f"got {watched_values(output)}\n{output}"
    )


def test_the_shorter_counter_on_the_busier_line_expires_first():
    """Breakpoints on 6 and 7 skipping 3 and 4: line 6 runs out first.

    Line 6 owns four addresses -- initialiser, jump, increment, condition --
    but they are all one pass over the loop header, so the line counts once
    a lap, same as line 7.  Line 6's skip of 3 is therefore spent one lap
    before line 7's 4, and the stop lands on lap four's l++, by which point
    x++ has run three times: x = 3.

    cdbg stops on line 7 at x = 4 here, which was the report that prompted
    this test.  With only 0x1134 armed line 6 happens once per run, a skip
    of 3 on it can never expire, and line 7's counter is the only one in
    play.  Counting every address instead would stop on line 6 at x = 1, a
    third of the way through the first lap -- a number the source cannot
    explain.

    Expect: both skips accepted; the stop is on line 6 with x = 3.
    Assert: accepted_skips == [("7", "4"), ("6", "3")]; stop_lines == ["6"];
            watched_values == ["3"].
    """
    output = run_debugger(SKIP_ON_BOTH_LINES)

    assert accepted_skips(output) == [("7", "4"), ("6", "3")], (
        f"both skips should have been accepted, got {accepted_skips(output)}\n"
        f"{output}"
    )
    assert stop_lines(output) == ["6"], (
        f"expected the stop on line 6, got {stop_lines(output)}\n{output}"
    )
    assert watched_values(output) == ["3"], (
        f"expected x = 3 at the stop, got {watched_values(output)}\n{output}"
    )


def test_a_rerun_gets_the_skip_counters_back():
    """Both runs stop at x = 2, because the second run reloads what was set.

    A skip count is a property of the breakpoint, not a one-shot budget, so
    the same program under the same configuration stops in the same place
    every time.  ['2', '0'] would mean the second run inherited the spent
    counter and stopped on line 7's very first encounter instead.

    Expect: x = 2 on the first run and x = 2 on the second.
    Assert: watched_values == ["2", "2"].
    """
    output = run_debugger(RERUN_RELOADS_COUNTER)

    assert watched_values(output) == ["2", "2"], (
        f"expected x = 2 on both runs, got {watched_values(output)}\n{output}"
    )


def test_the_counters_are_restored_once_the_program_ends():
    """After the program exits, line 8's skip reads 2 again, not 1.

    The run consumes one of line 8's two skips and then ends.  Reporting 1
    afterwards would describe a state no future run will ever be in.

    Expect: the program exits, and line 8 then lists 2 skips rather than the 1
            that was left.
    Assert: "Program exited" is in the output; listed_skips(output, 8) == ["2"].
    """
    output = run_debugger(EXIT_RELOADS_COUNTER)

    assert "Program exited" in output, (
        f"expected the skip to swallow line 8 and the program to end\n{output}"
    )
    assert listed_skips(output, 8) == ["2"], (
        f"expected line 8 listed with 2 skips after the exit, got "
        f"{listed_skips(output, 8)}\n{output}"
    )


def test_a_while_header_counts_one_pass_per_lap():
    """`while (n < 10)` on line 6, skipping 3, stops with i = 3.

    The header owns two addresses, the entry jump and the test, and both
    belong to one pass over it.  Counting passes, the fourth arrival is
    three laps in, so i = 3.  Counting addresses would stop halfway through
    the second lap instead.

    Expect: a stop on line 6 with i = 3.
    Assert: lines == ["6"]; values == ["3"].
    """
    lines, values, output = skip_to_stop(WHILE_TARGET, 6, 3)

    assert lines == ["6"], f"expected the stop on line 6, got {lines}\n{output}"
    assert values == ["3"], f"expected i = 3, got {values}\n{output}"


def test_a_do_while_test_at_the_bottom_counts_each_lap():
    """`} while (n < 10);` on line 10, skipping 3, stops with i = 4.

    This line owns a single address, so it is the control: whatever the rule
    does to multi-address lines, it must leave an ordinary one alone.  The
    test sits after the body, so the first arrival already has i = 1 and the
    fourth has i = 4 -- one more than the while fixture above, which is the
    whole difference between testing at the top and at the bottom.

    Expect: a stop on line 10 with i = 4.
    Assert: lines == ["10"]; values == ["4"].
    """
    lines, values, output = skip_to_stop(DOWHILE_TARGET, 10, 3)

    assert lines == ["10"], f"expected the stop on line 10, got {lines}\n{output}"
    assert values == ["4"], f"expected i = 4, got {values}\n{output}"


def test_a_switch_header_counts_one_dispatch_per_lap():
    """`switch (n % 3)` on line 7, skipping 3, stops with i = 111.

    The header owns two addresses: the remainder, which gcc compiles to a
    multiply rather than a division, and the jump that dispatches on it.
    One pass a lap, so the fourth arrival is the fourth time round with
    cases 0, 1 and default already taken: 1 + 10 + 100.  The value names
    which arms ran, so a miscount cannot land on it by accident.

    Expect: a stop on line 7 with i = 111.
    Assert: lines == ["7"]; values == ["111"].
    """
    lines, values, output = skip_to_stop(SWITCH_TARGET, 7, 3)

    assert lines == ["7"], f"expected the stop on line 7, got {lines}\n{output}"
    assert values == ["111"], f"expected i = 111, got {values}\n{output}"


def test_a_statement_split_over_two_lines_counts_once():
    """`i = i + a + b` on line 7, skipping 3, stops with i = 30.

    Line 7 and line 8 are one statement, and the compiler labels its
    instructions 7 -> 8 -> 7: line 7 owns three addresses with line 8's in
    the middle of them.  A line is reached once per evaluation even when its
    own addresses are interrupted, so the fourth arrival is three
    evaluations in and each adds a + b + c + d = 10.

    Expect: a stop on line 7 with i = 30.
    Assert: lines == ["7"]; values == ["30"].
    """
    lines, values, output = skip_to_stop(MULTILINE_TARGET, 7, 3)

    assert lines == ["7"], f"expected the stop on line 7, got {lines}\n{output}"
    assert values == ["30"], f"expected i = 30, got {values}\n{output}"


def test_the_continuation_line_of_a_split_statement_counts_once():
    """`  + c + d;` on line 8, skipping 2, stops with i = 20.

    The other half of the same statement, and the second control: line 8
    owns one address, in the middle of the statement, so nothing special
    applies to it.  The third arrival follows two completed evaluations, and
    the third has not stored yet, so i = 20.

    Expect: a stop on line 8 with i = 20.
    Assert: lines == ["8"]; values == ["20"].
    """
    lines, values, output = skip_to_stop(MULTILINE_TARGET, 8, 2)

    assert lines == ["8"], f"expected the stop on line 8, got {lines}\n{output}"
    assert values == ["20"], f"expected i = 20, got {values}\n{output}"


def test_removing_a_breakpoint_takes_its_skip_with_it():
    """remBreakpoint 7 clears the line, and re-adding it gives a plain one.

    The listing in between is empty -- no breakpoint, so no row at all --
    and the re-added breakpoint stops on line 7's first encounter at x = 0.
    A skip surviving on the line would pass two and stop at x = 2.

    Expect: the listing between the remove and the re-add is empty, and the
            re-added breakpoint stops at x = 0.
    Assert: "Line Number" is not in the output; watched_values == ["0"].
    """
    output = run_debugger(REMOVE_BREAKPOINT_DROPS_SKIP)

    assert "Line Number" not in output, (
        f"dispBreakpoints listed a breakpoint after it was removed\n{output}"
    )
    assert watched_values(output) == ["0"], (
        f"expected the re-added breakpoint to stop at x = 0, got "
        f"{watched_values(output)}\n{output}"
    )


def test_removing_a_breakpoint_takes_its_set_memberships_with_it():
    """remBreakpoint drops the line from every set that claimed it.

    The companion to the test above, which covers the skip half of the same
    rule.  Line 9 is armed three ways -- a breakpoint, a skip of 2 and
    membership of S1 -- then removed and set again.  The second listing must
    show a plain breakpoint: an implementation whose set table is keyed by
    line number and never pruned still shows S1 there.

    Only dispBreakpoints is read.  Whether the now-empty S1 still appears in
    dispStNam, and how an empty set's row is shaped, is not something the
    instruction pins, so it is left alone.

    Expect: 9 -> skip 2, in S1; then after the remove and re-add,
            9 -> skip 0, in no set.
    Assert: first listing {9: ["S1"]} with skip "2"; second {9: []} with "0".
    """
    output = run_debugger(["loadExe " + SKIP_SETS_TARGET,
                           "setBreakpoint 9", "addLnToBrkpntSt S1 9",
                           "setSkipBreakpoint 9 2", "dispBreakpoints",
                           "remBreakpoint 9",
                           "setBreakpoint 9", "dispBreakpoints"])
    listings = output.split("(trnsdbg) dispBreakpoints\n")[1:]

    assert len(listings) == 2, (
        f"expected two dispBreakpoints listings, got {len(listings)}\n{output}"
    )
    before, after = (chunk.split("(trnsdbg) ")[0] for chunk in listings)

    assert listed_sets(before) == {9: ["S1"]}, (
        f"expected line 9 in S1 before the remove, "
        f"got {listed_sets(before)}\n{output}"
    )
    assert listed_skips(before, 9) == ["2"], (
        f"expected line 9 carrying a skip of 2 before the remove, "
        f"got {listed_skips(before, 9)}\n{output}"
    )
    assert listed_sets(after) == {9: []}, (
        f"expected line 9 in no set once it was set again, "
        f"got {listed_sets(after)}\n{output}"
    )
    assert listed_skips(after, 9) == ["0"], (
        f"expected the re-added breakpoint to carry no skip, "
        f"got {listed_skips(after, 9)}\n{output}"
    )

def test_removing_a_skip_keeps_the_breakpoint_and_outlives_the_run():
    """remSkipBreakpoint 7 drops the skip, keeps the breakpoint, and sticks.

    Line 7 is still listed, with a skip of 0, and both runs stop at x = 0.
    This is the case the reload rule can break: every run reloads the count
    last set, so removing a skip has to clear what it reloads from as well.
    Leaving that behind gives x = 2 on both runs -- the removal undone
    before the first run even starts.

    Expect: line 7 still listed with 0 skips, and x = 0 on both runs.
    Assert: listed_skips(output, 7) == ["0"]; watched_values == ["0", "0"].
    """
    output = run_debugger(REMOVE_SKIP_KEEPS_BREAKPOINT)

    assert listed_skips(output, 7) == ["0"], (
        f"expected line 7 still listed with 0 skips, got "
        f"{listed_skips(output, 7)}\n{output}"
    )
    assert watched_values(output) == ["0", "0"], (
        f"expected x = 0 on both runs, got {watched_values(output)}\n{output}"
    )


def test_step_enters_the_function_the_line_calls():
    """A step off a call line ends up inside the callee, not past the call.

    Line 31 is `i = lvl1(i);`.  Stepping over it would report 30 or 32 --
    the loop header or the printf below.  Entering it reports lvl1's own
    first line, and the frame the debugger is stopped in is lvl1's.  Which
    of lvl1's two opening lines the step lands on depends on whether the
    prologue is stepped through or past, so both are accepted; the frame is
    what settles that the call was entered.

    Expect: stopped at 31 in main, then somewhere in lvl1 with lvl1
            innermost.
    Assert: the two reported lines and the two innermost frames.
    """
    output = run_debugger(["loadExe " + DEEP_TARGET, "setBreakpoint 31", "run",
                           "getCurrentLineNumber", "dispStackTrace",
                           "step",
                           "getCurrentLineNumber", "dispStackTrace"])

    before, after = (stop_lines(output) + ["", ""])[:2]
    assert before == "31", (
        f"expected the first stop on the call line 31, got {before}\n{output}"
    )
    assert after in ("22", "23"), (
        f"expected the step to land on lvl1's line 22 or 23, got {after}; "
        f"30 or 32 would mean it stepped over the call\n{output}"
    )

    traces = stack_traces(output)
    assert len(traces) == 2, (
        f"expected two stack traces, got {traces}\n{output}"
    )
    assert traces[0] == ["main"], (
        f"expected to be in main before the step, got {traces[0]}\n{output}"
    )
    assert traces[1][:1] == ["lvl1"], (
        f"expected lvl1 as the innermost frame after the step, got "
        f"{traces[1]}\n{output}"
    )


def test_the_stack_trace_names_every_caller_four_frames_down():
    """Stopped in lvl4, the trace is lvl4, lvl3, lvl2, lvl1, main.

    The whole chain in one assertion: the frame pointers are walked in the
    right order, each return address is translated out of the running
    process's address space into a source line, and the walk stops at main
    rather than running on into the C runtime.

    This used to crash the debugger outright.  The return addresses were
    compared against the line table without the load base taken off, so every
    lookup missed and the line number stayed at whatever it was; the failed
    read past the top of the stack was not detected, so the walk never ended;
    and the frame counter had no bound, so it wrote off the end of the array.

    Expect: five frames, lvl4 lvl3 lvl2 lvl1 main, in that order.
    Assert: stack_frames(output) == ["lvl4", "lvl3", "lvl2", "lvl1", "main"].
    """
    output = run_debugger(DEEP_STACK)

    assert stack_frames(output) == ["lvl4", "lvl3", "lvl2", "lvl1", "main"], (
        f"expected the full chain down to main, got {stack_frames(output)}\n"
        f"{output}"
    )


def test_the_stack_trace_in_main_has_one_frame():
    """Stopped in main, the trace is main and nothing else.

    The control for the test above.  It pins the five frames there on there
    being five callers, not on the walk printing a fixed number of rows, and
    it checks the far end of the same rule: main's caller is outside the line
    table, so the walk has to stop rather than report the C runtime.

    Expect: one frame, main.
    Assert: stack_frames(output) == ["main"].
    """
    output = run_debugger(SHALLOW_STACK)

    assert stack_frames(output) == ["main"], (
        f"expected main alone, got {stack_frames(output)}\n{output}"
    )


def test_breakpoints_fire_in_order_four_frames_down():
    """One breakpoint per level: the stops arrive 23, 17, 11, 5.

    Four nested frames are entered in order and each breakpoint survives
    being set while three others are armed.  A missing stop here would be a
    breakpoint the descent walked past.

    Expect: stops on lines 23, 17, 11 and 5, in that order.
    Assert: stop_lines(output) == ["23", "17", "11", "5"].
    """
    output = run_debugger(DEEP_DESCENT)

    assert stop_lines(output) == ["23", "17", "11", "5"], (
        f"expected the descent 23 -> 17 -> 11 -> 5, got {stop_lines(output)}\n"
        f"{output}"
    )


def test_each_frame_reads_its_own_parameter():
    """v1, v2, v3 and v4 read 0, 1, 2 and 3 at their own stops.

    All four are live at once, four frames deep, and each level adds 1 on the
    way down, so every parameter holds a different number.  Reading them
    right means the value comes from the frame the debugger is stopped in.  A
    lookup that took the first match in the variable table, or that always
    read the outermost frame, would give the same number four times.

    Expect: v1 = 0 at line 23, v2 = 1 at 17, v3 = 2 at 11, v4 = 3 at 5.
    Assert: watched_values for v1, v2, v3, v4 are ["0"], ["1"], ["2"], ["3"].
    """
    output = run_debugger(DEEP_DESCENT)

    for var, want in (("v1", "0"), ("v2", "1"), ("v3", "2"), ("v4", "3")):
        assert watched_values(output, var) == [want], (
            f"expected {var} = {want}, got {watched_values(output, var)}\n"
            f"{output}"
        )


def test_a_skip_counter_four_frames_down_survives_the_unwinding():
    """Line 5, four frames deep, skipping 2, stops with v4 = 2231.

    lvl4 is entered once a lap and the stack is torn down to main between
    laps, so this asks whether a skip count outlives the frame it was
    counting in.  The third entry is the one that stops: two chains have
    completed, each adding 1114, and v4 is three more than the running total.
    2231 is therefore 2 * 1114 + 3, and no other arrival produces it.

    Expect: a stop on line 5 with v4 = 2231.
    Assert: lines == ["5"]; values == ["2231"].
    """
    lines, values, output = skip_to_stop(DEEP_TARGET, 5, 2, var="v4")

    assert lines == ["5"], f"expected the stop on line 5, got {lines}\n{output}"
    assert values == ["2231"], f"expected v4 = 2231, got {values}\n{output}"


def test_active_sets_narrow_and_widen_which_breakpoints_fire():
    """Ten breakpoints, two overlapping sets, four runs of the same program.

    With no set active every breakpoint is armed.  Activating S1 narrows the
    run to S1's three lines; adding S2 widens it to the union, five lines,
    because the two sets share line 9 and it is not hit twice.  Removing all
    the active sets returns the debugger to the no-set case, so all ten fire
    again -- deactivating a set arms more lines, not fewer.

    Expect: 10 stops, then 3, then 5, then 10.
    Assert: stops_per_run gives [5..14], [5,9,13], [5,9,11,13,14], [5..14].
    """
    output = run_debugger(SETS_SCENARIO)
    runs = stops_per_run(output)

    assert len(runs) == 4, f"expected four runs to exit, got {len(runs)}\n{output}"

    for phase, want in enumerate((
            ["5", "6", "7", "8", "9", "10", "11", "12", "13", "14"],
            ["5", "9", "13"],
            ["5", "9", "11", "13", "14"],
            ["5", "6", "7", "8", "9", "10", "11", "12", "13", "14"]), 1):
        assert runs[phase - 1] == want, (
            f"phase {phase}: expected stops {want}, got {runs[phase - 1]}\n{output}"
        )


def test_a_line_joins_a_set_only_once_it_is_a_breakpoint():
    """addLnToBrkpntSt is turned down while line 7 is not a breakpoint, and
    the refusal does not bring the set into being either.

    The same command is issued twice with a setBreakpoint between them.  The
    first must leave no set behind at all -- an implementation that creates
    S1 and only then rejects the line would show an empty S1 -- and the
    second must be accepted.

    Expect: no sets before line 7 is a breakpoint, {S1: [7]} after.
    Assert: dispStNam lists nothing up to the setBreakpoint, and S1 with
            line 7 once the whole transcript is read.
    """
    output = run_debugger(["loadExe " + SETS_TARGET,
                           "addLnToBrkpntSt S1 7", "dispStNam",
                           "setBreakpoint 7",
                           "addLnToBrkpntSt S1 7", "dispStNam"])

    before = output.split("(trnsdbg) setBreakpoint 7")[0]

    assert set_rows(before, "dispStNam") == {}, (
        f"a line that was not a breakpoint created a set, got "
        f"{set_rows(before, 'dispStNam')}\n{output}"
    )
    assert set_rows(output, "dispStNam") == {"S1": [7]}, (
        f"expected S1 to hold line 7 once it was a breakpoint, got "
        f"{set_rows(output, 'dispStNam')}\n{output}"
    )


def test_removing_a_line_from_a_set_leaves_its_breakpoint_standing():
    """delLnFrmBrkpntSt edits the set's membership and nothing else.

    Lines 5, 9 and 13 all carry breakpoints and all three joined S1, then
    line 9 is taken out of S1.  With S1 the only active set the run reaches
    just the lines S1 still holds, so 9 stays quiet -- but it is still
    listed as a breakpoint, now with no set beside it, and once no set is
    active it fires again.  A version that deleted the breakpoint along
    with the membership would miss 9 in the second run too.

    Expect: S1 -> 5,13; line 9 listed with no set; stops 5,13 then 5,9,13.
    Assert: the set row, the breakpoint listing, and both runs' stops.
    """
    output = run_debugger(
        ["loadExe " + SETS_TARGET]
        + ["setBreakpoint %d" % n for n in (5, 9, 13)]
        + ["addLnToBrkpntSt S1 %d" % n for n in (5, 9, 13)]
        + ["delLnFrmBrkpntSt S1 9", "dispStNam", "dispBreakpoints",
           "addActiveBrkptSet S1", "run"]
        + ["getCurrentLineNumber", "continue"] * 2
        + ["remAllActiveBrkptSets", "run"]
        + ["getCurrentLineNumber", "continue"] * 3
    )

    assert set_rows(output, "dispStNam") == {"S1": [5, 13]}, (
        f"unexpected sets {set_rows(output, 'dispStNam')}\n{output}"
    )
    assert listed_sets(output) == {5: ["S1"], 9: [], 13: ["S1"]}, (
        f"unexpected breakpoint listing {listed_sets(output)}\n{output}"
    )
    assert stop_lines(output) == ["5", "13", "5", "9", "13"], (
        f"expected 5,13 under S1 then 5,9,13 with no set active, got "
        f"{stop_lines(output)}\n{output}"
    )


def test_activating_a_set_that_does_not_exist_is_refused():
    """addActiveBrkptSet names a set that was never created; nothing becomes
    active and no set is conjured to satisfy it.

    The refusal has to leave the active list empty rather than quietly
    activating an empty NOPE, and the difference shows: while any set is
    active only that set's lines are breakpoints, so an empty one would
    suppress both and the run would reach the end without stopping.

    Expect: no active sets, no sets at all, and stops on 5 and 9.
    Assert: showActiveBrkptSets reports none once, dispStNam lists nothing,
            stop_lines == ["5", "9"].
    """
    output = run_debugger(["loadExe " + SETS_TARGET,
                           "setBreakpoint 5", "setBreakpoint 9",
                           "addActiveBrkptSet NOPE",
                           "showActiveBrkptSets", "dispStNam",
                           "run", "getCurrentLineNumber",
                           "continue", "getCurrentLineNumber"])

    assert active_sets(output) == [[]], (
        f"expected nothing active after the refusal, got "
        f"{active_sets(output)}\n{output}"
    )
    assert set_rows(output, "dispStNam") == {}, (
        f"the refused activation created set NOPE, got "
        f"{set_rows(output, 'dispStNam')}\n{output}"
    )
    assert stop_lines(output) == ["5", "9"], (
        f"expected both breakpoints to still fire, got "
        f"{stop_lines(output)}\n{output}"
    )


def test_activating_a_set_that_is_already_active_is_refused():
    """The second addActiveBrkptSet is turned down and changes nothing.

    S1 is activated twice.  The refusal names the set, the active listing
    still carries one S1 row, and the run stops once per line rather than
    twice -- a second copy of the set in the active list would arm its
    lines again.

    Expect: the refusal wording, one S1 row, stops 5 and 13.
    Assert: all three.
    """
    output = run_debugger(
        ["loadExe " + SETS_TARGET]
        + ["setBreakpoint %d" % n for n in (5, 13)]
        + ["addLnToBrkpntSt S1 %d" % n for n in (5, 13)]
        + ["addActiveBrkptSet S1", "addActiveBrkptSet S1",
           "showActiveBrkptSets", "run"]
        + ["getCurrentLineNumber", "continue"] * 2
    )

    assert "Breakpoint set S1 is already active" in output, (
        f"expected the duplicate activation to be refused by name\n{output}"
    )
    assert active_sets(output) == [["S1"]], (
        f"expected one S1 row in the active listing, got "
        f"{active_sets(output)}\n{output}"
    )
    assert stop_lines(output) == ["5", "13"], (
        f"expected one stop per line, got {stop_lines(output)}\n{output}"
    )


def test_deleting_a_set_removes_it_from_every_listing():
    """A deleted set is gone from dispBreakpoints and from the active list.

    The set is deleted while it is active.  Clearing it from the line table
    but leaving its name active is the dangerous half-delete: the name then
    matches no line, so nothing is armed and all three breakpoints go quiet.

    Expect: lines 5, 9 and 13 still listed with an empty set column, no
            active set, and a run stopping on all three.
    Assert: listed_sets == {5: [], 9: [], 13: []}; active_sets == [[]];
            stop_lines == ["5", "9", "13"].
    """
    output = run_debugger(
        ["loadExe " + SETS_TARGET]
        + ["setBreakpoint %d" % n for n in (5, 9, 13)]
        + ["addLnToBrkpntSt S1 %d" % n for n in (5, 9, 13)]
        + ["addActiveBrkptSet S1", "dltBrkpnSt S1",
           "dispBreakpoints", "showActiveBrkptSets", "run"]
        + ["getCurrentLineNumber", "continue"] * 3
    )

    assert listed_sets(output) == {5: [], 9: [], 13: []}, (
        f"expected the three breakpoints kept and unnamed, "
        f"got {listed_sets(output)}\n{output}"
    )
    assert active_sets(output) == [[]], (
        f"expected no active set, got {active_sets(output)}\n{output}"
    )
    assert stop_lines(output) == ["5", "9", "13"], (
        f"expected stops on 5, 9 and 13, got {stop_lines(output)}\n{output}"
    )


def test_deactivating_one_of_two_sets_leaves_only_the_others_lines():
    """With S1 deactivated, only S2's lines fire.

    Both sets are active, then S1 is removed.  The lines S1 owned alone stop
    firing; line 9, which both sets claim, keeps firing because S2 still
    claims it, and it fires once rather than twice.

    Expect: S2 the only active set, stops on 9, 11 and 14.
    Assert: active_sets == [["S2"]]; stop_lines == ["9", "11", "14"].
    """
    output = run_debugger(
        ["loadExe " + SETS_TARGET]
        + ["setBreakpoint %d" % n for n in (5, 9, 11, 13, 14)]
        + ["addLnToBrkpntSt S1 %d" % n for n in (5, 9, 13)]
        + ["addLnToBrkpntSt S2 %d" % n for n in (9, 11, 14)]
        + ["addActiveBrkptSet S1", "addActiveBrkptSet S2",
           "remActiveBrkptSet S1", "showActiveBrkptSets", "run"]
        + ["getCurrentLineNumber", "continue"] * 3
    )

    assert active_sets(output) == [["S2"]], (
        f"expected S2 the only active set, got {active_sets(output)}\n{output}"
    )
    assert stop_lines(output) == ["9", "11", "14"], (
        f"expected stops on 9, 11 and 14, got {stop_lines(output)}\n{output}"
    )


def test_dispStNam_lists_each_set_with_its_lines():
    """dispStNam is a table: one row per set, its lines ascending.

    S1 owns 5 and 13, S2 owns 9 and 13 -- line 13 is in both, so it shows up
    in both rows.  The lines come out ascending whatever order they went in,
    which is why S1 is fed 13 before 5.

    Expect: a Set Name/Lines header, then two rows, S1 -> 5, 13 and
            S2 -> 9, 13.
    Assert: the header line is present; set_rows(output, "dispStNam") ==
            {"S1": [5, 13], "S2": [9, 13]}.
    """
    output = run_debugger(
        ["loadExe " + SETS_TARGET]
        + ["setBreakpoint %d" % n for n in (5, 9, 13)]
        + ["addLnToBrkpntSt S1 13", "addLnToBrkpntSt S1 5",
           "addLnToBrkpntSt S2 13", "addLnToBrkpntSt S2 9",
           "dispStNam"]
    )

    assert "Set Name\tLines" in output, (
        f"dispStNam printed no Set Name<TAB>Lines header\n{output}"
    )
    assert set_rows(output, "dispStNam") == {"S1": [5, 13], "S2": [9, 13]}, (
        f"expected S1 -> 5,13 and S2 -> 9,13, "
        f"got {set_rows(output, 'dispStNam')}\n{output}"
    )


def test_dispBreakpoints_rows_ascend_whatever_order_they_were_set_in():
    """The table is sorted by line number, not by when each breakpoint was made.

    The breakpoints go in as 14, 8, 17, 10 -- neither ascending nor its
    reverse -- so a debugger that prints them in creation order, or in
    whatever order its container happens to hold them, comes out in a
    different order from one that sorts.  Only the order is read here; what
    the rows carry is the business of the tests above.

    Expect: rows for 8, 10, 14, 17, in that order.
    Assert: listed_lines == [8, 10, 14, 17].
    """
    output = run_debugger(["loadExe " + SKIP_SETS_TARGET]
                          + ["setBreakpoint %d" % n for n in (14, 8, 17, 10)]
                          + ["dispBreakpoints"])

    assert listed_lines(output) == [8, 10, 14, 17], (
        f"expected the rows sorted by line number whatever order they were "
        f"set in, got {listed_lines(output)}\n{output}"
    )


def test_showActiveBrkptSets_lists_only_active_sets_with_their_lines():
    """showActiveBrkptSets shows the same rows, narrowed to the active ones.

    Both sets exist and dispStNam lists both, but only S2 was activated, so
    only S2's row appears here -- and it carries its lines, not just its name.

    Expect: one row, S2 -> 9, 13.
    Assert: set_rows == {"S2": [9, 13]}; active_sets == [["S2"]].
    """
    output = run_debugger(
        ["loadExe " + SETS_TARGET]
        + ["setBreakpoint %d" % n for n in (5, 9, 13)]
        + ["addLnToBrkpntSt S1 5", "addLnToBrkpntSt S1 13",
           "addLnToBrkpntSt S2 9", "addLnToBrkpntSt S2 13",
           "addActiveBrkptSet S2", "dispStNam", "showActiveBrkptSets"]
    )

    assert set_rows(output, "showActiveBrkptSets") == {"S2": [9, 13]}, (
        f"expected only S2 -> 9,13, "
        f"got {set_rows(output, 'showActiveBrkptSets')}\n{output}"
    )
    assert active_sets(output) == [["S2"]], (
        f"expected S2 the only active set, got {active_sets(output)}\n{output}"
    )


def test_the_two_set_listings_disagree_about_order_on_purpose():
    """dispStNam prints creation order; showActiveBrkptSets prints newest first.

    The sets are created S2, S1, S3 and activated S1, S3, S2, so neither
    listing can be alphabetical and neither can be read off the other.  Both
    are asserted from one transcript, which is the point: the debugger keeps
    two orderings at once rather than one shared list.

    Expect: dispStNam -> S2, S1, S3; showActiveBrkptSets -> S2, S3, S1.
    Assert: exactly those two sequences, and that the rows keep their lines.
    """
    output = run_debugger(
        ["loadExe " + SETS_TARGET]
        + ["setBreakpoint %d" % n for n in (5, 9, 13)]
        + ["addLnToBrkpntSt S2 9", "addLnToBrkpntSt S1 5",
           "addLnToBrkpntSt S3 13",
           "addActiveBrkptSet S1", "addActiveBrkptSet S3",
           "addActiveBrkptSet S2",
           "dispStNam", "showActiveBrkptSets"]
    )

    assert set_order(output, "dispStNam") == ["S2", "S1", "S3"], (
        f"dispStNam should list the sets in creation order S2, S1, S3, "
        f"got {set_order(output, 'dispStNam')}\n{output}"
    )
    assert set_order(output, "showActiveBrkptSets") == ["S2", "S3", "S1"], (
        f"showActiveBrkptSets should list the newest activation first, "
        f"S2, S3, S1, got {set_order(output, 'showActiveBrkptSets')}\n{output}"
    )
    assert set_rows(output, "showActiveBrkptSets") == {
        "S1": [5], "S2": [9], "S3": [13]}, (
        f"the active listing lost a set's lines, "
        f"got {set_rows(output, 'showActiveBrkptSets')}\n{output}"
    )


def test_deleting_every_set_keeps_its_breakpoints_and_re_arms_all_ten():
    """Deleting both sets leaves all ten breakpoints armed and firing.

    Deleting a set is not deleting its breakpoints: the lines stay in the
    table and lose only their membership.  Nor may the deleted names linger
    in the active list -- a name there matches no line, so nothing is armed
    and the final run would sail past all ten breakpoints to exit.

    Expect: phases of 10, 3 and 5 as before; then all ten lines still listed
            with an empty set column, no active set, and ten more stops.
    Assert: four runs, the last of all ten lines; listed_sets has 5..14 all
            empty; the last active_sets reading is [].
    """
    output = run_debugger(SETS_DELETED)
    runs = stops_per_run(output)
    ten = ["5", "6", "7", "8", "9", "10", "11", "12", "13", "14"]

    assert len(runs) == 4, f"expected four runs to exit, got {len(runs)}\n{output}"
    assert runs[3] == ten, (
        f"expected all ten to fire after the deletes, got {runs[3]}\n{output}"
    )

    surviving = listed_sets(output)
    assert sorted(surviving) == list(range(5, 15)), (
        f"deleting the sets must not delete their breakpoints; "
        f"dispBreakpoints listed {sorted(surviving)}\n{output}"
    )
    assert all(names == [] for names in surviving.values()), (
        f"expected no set names left on any line, got {surviving}\n{output}"
    )
    assert active_sets(output)[-1] == [], (
        f"expected no active set after deleting both, "
        f"got {active_sets(output)}\n{output}"
    )


def test_a_whole_for_loop_on_one_line_spends_a_skip_on_its_declaration():
    """Line 5 holds `int i,j=0;` and the whole for loop, so 5 skips stop at i = 4.

    The line owns six addresses: the j store, the i store, the jump, the body,
    the increment and the test.  Entering the line is an arrival in its own
    right and costs a skip while i is still garbage, and the body runs before
    the increment, so the arrival n laps in reads i = n - 1.  Five skips means
    the sixth arrival, which is four laps after the declaration.

    Expect: a stop on line 5 with i = 4, not 5 and not 6.
    Assert: lines == ["5"]; i == "4"; j == "4" as an independent witness.
    """
    output = run_debugger([
        "loadExe " + INLINE_FOR_TARGET,
        "setBreakpoint 5",
        "setSkipBreakpoint 5 5",
        "addWatchVar i",
        "addWatchVar j",
        "run",
        "getCurrentLineNumber",
        "watch i",
        "watch j",
    ])

    assert stop_lines(output) == ["5"], (
        f"expected the stop on line 5, got {stop_lines(output)}\n{output}"
    )
    assert watched_values(output, "i") == ["4"], (
        f"expected i = 4, got {watched_values(output, 'i')}\n{output}"
    )
    assert watched_values(output, "j") == ["4"], (
        f"expected j = 4, got {watched_values(output, 'j')}\n{output}"
    )


def test_the_declaration_arrival_shifts_every_later_stop_by_one():
    """Across skip counts the stop is uniformly one lap behind: i = skip - 1.

    If the declaration were free the nth skip would stop at i = n; the constant
    one-lap deficit is the declaration arrival being charged, and it is charged
    once rather than compounding.  Skip 0 is left out on purpose: it stops on
    the j store, before either variable is written, so its reading is garbage
    and asserting on it would be asserting on uninitialised memory.

    Expect: skips 1 through 6 stop at i = 0, 1, 2, 3, 4, 5.
    Assert: for each skip, lines == ["5"] and values == [str(skip - 1)].
    """
    for skips in range(1, 7):
        lines, values, output = skip_to_stop(INLINE_FOR_TARGET, 5, skips, var="i")

        assert lines == ["5"], (
            f"skip {skips}: expected the stop on line 5, got {lines}\n{output}"
        )
        assert values == [str(skips - 1)], (
            f"skip {skips}: expected i = {skips - 1}, got {values}\n{output}"
        )


def test_skip_counters_only_run_on_lines_the_active_sets_arm():
    """A skip counter is spent only while the active sets arm its line.

    Three counters sit on three lines with different set membership: one in
    neither set, one in S2 alone, one shared by both.  Narrowing the active
    sets narrows which counters are exercised at all -- an unarmed line is
    never arrived at, so its counter is not consumed -- and widening them
    brings the counters back.  Removing a counter from an unarmed line is
    legal but has no visible effect until something arms that line again,
    which is why phase 6 repeats phase 5 and phase 7 is where it shows.

    Expect: the seven stop lists tabulated in MIXED_PHASES.
    Assert: the membership and skip columns match the intended layout, there
            are seven runs, and each run's stops equal its phase's list.
    """
    output = run_debugger(MIXED_SKIPS_AND_SETS)

    assert listed_sets(output) == {8: [], 9: ["S1"], 10: [], 11: [],
                                   12: ["S2", "S1"], 13: [], 14: ["S1"],
                                   15: [], 16: ["S2"], 17: ["S2"]}, (
        f"set membership is not the intended layout, got {listed_sets(output)}\n{output}"
    )
    for lnno, want in ((10, "2"), (12, "2"), (16, "2"), (8, "0"), (17, "0")):
        assert listed_skips(output, lnno) == [want], (
            f"line {lnno}: expected skip {want}, "
            f"got {listed_skips(output, lnno)}\n{output}"
        )

    runs = stops_per_run(output)
    assert len(runs) == len(MIXED_PHASES), (
        f"expected {len(MIXED_PHASES)} runs to exit, got {len(runs)}\n{output}"
    )

    for phase, (command, want) in enumerate(MIXED_PHASES, 1):
        assert runs[phase - 1] == want, (
            f"phase {phase} ({command}): expected {want}, "
            f"got {runs[phase - 1]}\n{output}"
        )


def test_the_line_map_is_ordered_and_names_the_multi_address_lines():
    """The line map ascends, and four lines own more than one address.

    Everything else reads this table: dispAsmblyCode takes its range from the
    first and last entry, and the freshness rule that makes a skip count mean
    laps exists precisely because a line can own several addresses.  Line 30,
    the for header, owns four of them -- its initialiser, its body jump, its
    increment and its test.

    Expect: 29 code entries from 0x1139 (line 4) to 0x1206 (line 34), with or
            without the end-of-sequence row after them.
    Assert: addresses strictly ascend, and the lines owning more than one
            address are exactly 11, 17, 23 and 30.
    """
    output = run_debugger(["loadExe " + DEEP_TARGET, "dispLineMap"])
    listed = line_map(output)

    addrs = [a for a, _ in listed]
    assert all(b > a for a, b in zip(addrs, addrs[1:])), (
        f"addresses are not strictly ascending: {[hex(a) for a in addrs]}\n{output}"
    )

    # 0x1208 is the table's end-of-sequence row: one past main's last
    # instruction, in .fini, belonging to no source line.  Printing it and
    # leaving it out are both fair readings of the addresses each line
    # compiled to, so it is set aside and the code rows are what is checked.

    rows = [(a, n) for a, n in listed if a != 0x1208]

    assert len(rows) == 29, f"expected 29 map entries, got {len(rows)}\n{output}"
    assert rows[0] == (0x1139, 4), f"unexpected first entry {rows[0]}\n{output}"
    assert rows[-1] == (0x1206, 34), f"unexpected last entry {rows[-1]}\n{output}"

    owned = {}
    for addr, lnno in rows:
        owned.setdefault(lnno, []).append(addr)
    assert {n: len(a) for n, a in owned.items() if len(a) > 1} == {
        11: 2, 17: 2, 23: 2, 30: 4}, (
        f"unexpected multi-address lines in {owned}\n{output}"
    )
    assert min(owned) == 4 and max(owned) == 34, (
        f"map covers lines {min(owned)}..{max(owned)}, expected 4..34\n{output}"
    )


def test_the_function_table_brackets_each_declaration_and_matches_the_frames():
    """Every function's PC range starts after its declaration and is mapped.

    The table lists the five functions in reverse source order.  Two
    cross-checks keep it honest: each START PC is a line dispLineMap knows
    about, and the five names are exactly the five frames dispStackTrace
    reports from the bottom of the call chain.

    Expect: main 27/28/34, lvl1 21/22/28, lvl2 15/16/22, lvl3 9/10/16,
            lvl4 3/4/10.
    Assert: that table, decl < start <= end for each row, every start PC is
            in the line map, and the names match the deepest stack trace.
    """
    output = run_debugger(["loadExe " + DEEP_TARGET, "dispFnTable",
                           "dispLineMap", "setBreakpoint 5", "run",
                           "dispStackTrace"])
    table = fn_table(output)

    assert table == [("main", 27, 28, 34), ("lvl1", 21, 22, 28),
                     ("lvl2", 15, 16, 22), ("lvl3", 9, 10, 16),
                     ("lvl4", 3, 4, 10)], (
        f"unexpected function table {table}\n{output}"
    )

    mapped = {n for _, n in line_map(output)}
    for name, decl, start, end in table:
        assert decl < start <= end, (
            f"{name}: expected decl < start <= end, got {decl}/{start}/{end}\n{output}"
        )
        assert start in mapped, (
            f"{name}: start PC {start} is not a line the map knows\n{output}"
        )

    assert sorted(n for n, _, _, _ in table) == sorted(stack_frames(output)), (
        f"table names {[n for n, _, _, _ in table]} do not match the frames "
        f"{stack_frames(output)}\n{output}"
    )


def test_the_watch_list_grows_and_shrinks_by_name():
    """addWatchVar and remWatchVar edit the list watchVarList reads out.

    The list is asked for four times: empty before anything is added, then
    holding both names, then again from a stop inside lvl4 where r4 has a
    value and main's i does not, then holding only the name that was not
    removed.  An implementation that let remWatchVar clear the whole list,
    or that rebuilt it on every stop, misses the last reading.

    Expect: [], i+r4, i Undefined Symbol and r4 4, then r4 4 alone.
    Assert: the names in all four readings and the values in the last two.
    """
    output = run_debugger(["watchVarList",
                           "loadExe " + DEEP_TARGET,
                           "addWatchVar i", "addWatchVar r4", "watchVarList",
                           "setBreakpoint 6", "run", "getCurrentLineNumber",
                           "watchVarList",
                           "remWatchVar i", "watchVarList"])

    assert stop_lines(output) == ["6"], (
        f"expected the one stop in lvl4, got {stop_lines(output)}\n{output}"
    )

    readings = watch_lists(output)
    assert [sorted(n for n, _ in r) for r in readings] == [
        [], ["i", "r4"], ["i", "r4"], ["r4"]], (
        f"unexpected watch lists {readings}\n{output}"
    )
    assert sorted(readings[2]) == [("i", "Undefined Symbol"), ("r4", "4")], (
        f"unexpected values at the stop {readings[2]}\n{output}"
    )
    assert readings[3] == [("r4", "4")], (
        f"expected r4 alone still reading 4, got {readings[3]}\n{output}"
    )


def test_watch_tells_a_name_it_does_not_know_from_one_it_cannot_see():
    """watch has two refusals and they are not interchangeable.

    Stopped on line 6, inside lvl4: v4 is that frame's parameter and r4 its
    local, so both read out.  i is main's and is not visible from here, and
    zzz is not in the program at all -- the first is a symbol out of view,
    the second is not a symbol, and they are answered differently.  Before
    anything is loaded there are no symbols to be out of view, so zzz's
    answer is the one that applies.

    Expect: v4 3, r4 4, i Undefined Symbol twice, zzz not present three
            times.
    Assert: every reply, and that the two refusals never share a wording.
    """
    output = run_debugger(["watch zzz",
                           "loadExe " + DEEP_TARGET,
                           "watch i", "watch zzz",
                           "setBreakpoint 6", "run", "getCurrentLineNumber",
                           "watch v4", "watch r4", "watch i", "watch zzz"])

    assert stop_lines(output) == ["6"], (
        f"expected the one stop in lvl4, got {stop_lines(output)}\n{output}"
    )
    assert watch_replies(output, "v4") == ["3"], (
        f"expected lvl4's parameter to read 3, got "
        f"{watch_replies(output, 'v4')}\n{output}"
    )
    assert watch_replies(output, "r4") == ["4"], (
        f"expected lvl4's local to read 4, got "
        f"{watch_replies(output, 'r4')}\n{output}"
    )
    assert watch_replies(output, "i") == ["Undefined Symbol"] * 2, (
        f"expected main's i to be out of view both times, got "
        f"{watch_replies(output, 'i')}\n{output}"
    )
    assert watch_replies(output, "zzz") == ["Variable name is not present"] * 3, (
        f"expected zzz to be refused as absent every time, got "
        f"{watch_replies(output, 'zzz')}\n{output}"
    )


def test_the_symbol_table_puts_every_variable_in_the_right_frame_and_function():
    """Each variable lands in the function whose range contains its line.

    The offsets are frame-relative, converted from the CFA-relative form
    DWARF records, so at -O0 every parameter sits at -20 and every first
    local at -4 regardless of which function it belongs to.  Those repeated
    offsets are why the FUNCTION column has to be right for the table to be
    usable at all, and the cross-check against dispFnTable is what proves it.

    Expect: ten named variables, i and n in main and a v/r pair per level.
    Assert: that exact table, every declaration line inside its function's
            range, and the uniform -20 / -4 frame offsets.
    """
    output = run_debugger(["loadExe " + DEEP_TARGET, "dispFnTable",
                           "dispSymbolTable"])
    rows = symbol_table(output)

    assert rows == [
        ("i", 29, "Local", "-4", "int", 4, "main"),
        ("n", 30, "Local", "-8", "int", 4, "main"),
        ("v1", 21, "Local", "-20", "int", 4, "lvl1"),
        ("r1", 23, "Local", "-4", "int", 4, "lvl1"),
        ("v2", 15, "Local", "-20", "int", 4, "lvl2"),
        ("r2", 17, "Local", "-4", "int", 4, "lvl2"),
        ("v3", 9, "Local", "-20", "int", 4, "lvl3"),
        ("r3", 11, "Local", "-4", "int", 4, "lvl3"),
        ("v4", 3, "Local", "-20", "int", 4, "lvl4"),
        ("r4", 5, "Local", "-4", "int", 4, "lvl4"),
    ], f"unexpected symbol table {rows}\n{output}"

    ranges = {name: (decl, end) for name, decl, _, end in fn_table(output)}
    for name, decl, _, _, _, _, fn in rows:
        lo, hi = ranges[fn]
        assert lo <= decl <= hi, (
            f"{name} is declared on line {decl}, outside {fn}'s {lo}..{hi}\n{output}"
        )

    assert {loc for name, _, _, loc, _, _, _ in rows
            if name.startswith("v")} == {"-20"}, (
        f"parameters do not share one frame slot\n{output}"
    )
    assert {loc for name, _, _, loc, _, _, _ in rows
            if name.startswith("r")} == {"-4"}, (
        f"first locals do not share one frame slot\n{output}"
    )


def test_the_symbol_table_gives_globals_addresses_and_no_owning_function():
    """File-scope variables are Global, carry an address, and own no frame.

    counter and total live in the data segment, so the ADDR/OFFSET column has
    to switch representation mid-table: a 0x address for the two globals and a
    signed frame offset for the three locals.  The FUNCTION column is what
    separates them -- a global belongs to no frame, so it stays empty, while
    addup's two entries both name addup even though one is its parameter.

    Expect: counter and total Global at 0x4020 and 0x4018, then i, v and sum
            Local with frame offsets.
    Assert: that exact table, the globals ahead of every local, and each
            global a hex address with an empty FUNCTION column.
    """
    output = run_debugger(["loadExe " + GLOBAL_TARGET, "dispSymbolTable"])
    rows = symbol_table(output)

    assert rows == [
        ("counter", 2, "Global", "0x4020", "int", 4, ""),
        ("total", 3, "Global", "0x4018", "int", 4, ""),
        ("i", 13, "Local", "-4", "int", 4, "main"),
        ("v", 4, "Local", "-20", "int", 4, "addup"),
        ("sum", 6, "Local", "-4", "int", 4, "addup"),
    ], f"unexpected symbol table {rows}\n{output}"

    scopes = [scope for _, _, scope, _, _, _, _ in rows]
    assert "Global" not in scopes[scopes.index("Local"):], (
        f"the globals should all be listed before the locals, got {scopes}\n{output}"
    )

    for name, _, scope, loc, _, _, fn in rows:
        if scope != "Global":
            continue
        assert re.fullmatch(r"0x[0-9a-f]+", loc), (
            f"{name} is global, so ADDR/OFFSET should be a hex address, "
            f"got {loc!r}\n{output}"
        )
        assert fn == "", (
            f"{name} is global, so it owns no frame, but FUNCTION says {fn!r}\n{output}"
        )


def test_the_stack_trace_grows_one_frame_per_nested_call():
    """Each call pushes exactly one frame and keeps the ones below it.

    Breakpoints on all four bodies catch the chain on the way down, so the
    trace is read at depth 2, 3, 4 and 5 within one run.  Asking before the
    program starts has nothing to report.

    Expect: [], then lvl1..main, lvl2..main, lvl3..main, lvl4..main.
    Assert: those five readings, the four stops that produced them, and that
            each trace is the next one with its innermost frame removed.
    """
    output = run_debugger(
        ["loadExe " + DEEP_TARGET]
        + ["setBreakpoint %d" % n for n in (23, 17, 11, 5)]
        + ["dispStackTrace", "run"]
        + ["getCurrentLineNumber", "dispStackTrace", "continue"] * 4
    )

    assert stop_lines(output) == ["23", "17", "11", "5"], (
        f"expected one stop per level, got {stop_lines(output)}\n{output}"
    )

    traces = stack_traces(output)
    assert traces == [[],
                      ["lvl1", "main"],
                      ["lvl2", "lvl1", "main"],
                      ["lvl3", "lvl2", "lvl1", "main"],
                      ["lvl4", "lvl3", "lvl2", "lvl1", "main"]], (
        f"unexpected traces {traces}\n{output}"
    )
    assert "No stack trace available" in output, (
        f"expected no trace before the program starts\n{output}"
    )

    for shallow, deep in zip(traces[1:], traces[2:]):
        assert deep[1:] == shallow, (
            f"{deep} is not {shallow} with one more frame on top\n{output}"
        )


def test_the_register_dump_reports_the_stopped_instruction():
    """rip points at the address the line map gave for the stopped line.

    The target is position independent, so rip carries a load base that
    changes on every run and cannot be compared directly.  The base is page
    aligned, which leaves the low twelve bits of rip equal to the low twelve
    bits of the address dispLineMap recorded -- an equality that survives
    ASLR.  Registers cannot be read before the program starts.

    Expect: nine registers, ds and es zero, rip on line 5's address.
    Assert: the register list and its order, the two zeroed segment
            registers, and rip's page offset.
    """
    before = run_debugger(["loadExe " + DEEP_TARGET, "getRegStruct"])
    assert "Cannot retrieve register values" in before, (
        f"expected a refusal before the program starts\n{before}"
    )
    assert reg_struct(before) == [], f"expected no registers\n{before}"

    output = run_debugger(["loadExe " + DEEP_TARGET, "dispLineMap",
                           "setBreakpoint 5", "run", "getCurrentLineNumber",
                           "getRegStruct"])
    regs = reg_struct(output)

    assert [n for n, _ in regs] == ["rbp", "rax", "rbx", "rcx", "rdx",
                                    "rip", "ds", "es", "rsp"], (
        f"unexpected register list {[n for n, _ in regs]}\n{output}"
    )

    values = dict(regs)
    assert values["ds"] == "0x0" and values["es"] == "0x0", (
        f"expected zeroed segment registers, got ds={values['ds']} "
        f"es={values['es']}\n{output}"
    )

    rip = int(values["rip"], 16)
    want = next(a for a, n in line_map(output) if n == 5)
    assert rip > 0xfff, f"rip {values['rip']} looks unrelocated\n{output}"
    assert rip & 0xfff == want & 0xfff, (
        f"rip {values['rip']} is not on line 5's address {hex(want)}\n{output}"
    )


def test_the_disassembly_spans_exactly_the_mapped_addresses():
    """The disassembly covers the line map's range and every address in it.

    The bounds come from the first and last line-map entries, so the two
    listings must start and end together whichever rows dispLineMap chose to
    print, and no mapped address may be missing from the middle.  There are
    more instructions than mapped addresses because a source line compiles to
    several of them.

    The command takes no arguments; the range comes from the line map, not
    from anything the caller passes.

    Expect: dispAsmblyCode covers everything dispLineMap listed, 0x1139 up to
            its last entry.
    Assert: the shared endpoints, every mapped address present, and the
            instruction sitting on line 5's address.
    """
    output = run_debugger(["loadExe " + DEEP_TARGET, "dispLineMap",
                           "dispAsmblyCode"])
    mapped = [a for a, _ in line_map(output)]
    listed = disasm_addrs(output)

    assert listed, f"nothing was disassembled\n{output}"
    assert min(listed) == min(mapped) and max(listed) == max(mapped), (
        f"disassembly spans {hex(min(listed))}..{hex(max(listed))}, "
        f"line map {hex(min(mapped))}..{hex(max(mapped))}\n{output}"
    )
    assert set(mapped) <= listed, (
        f"mapped addresses missing from the disassembly: "
        f"{[hex(a) for a in mapped if a not in listed]}\n{output}"
    )
    assert len(listed) > len(mapped), (
        f"expected more instructions than mapped addresses, got "
        f"{len(listed)} and {len(mapped)}\n{output}"
    )

    at_line_5 = re.search(r"^ +1140:\t[0-9a-f ]+\t(.*)$", output, re.M)
    assert at_line_5, f"no instruction listed at line 5's address\n{output}"
    assert " ".join(at_line_5.group(1).split()) == "mov -0x14(%rbp),%eax", (
        f"unexpected instruction at 0x1140: {at_line_5.group(1)!r}\n{output}"
    )
