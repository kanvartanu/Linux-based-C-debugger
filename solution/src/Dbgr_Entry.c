#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>            /* strcasecmp */
#include <unistd.h>             /* isatty     */
#include <errno.h>

#include "ML_export.h"

#ifndef MEM_SZ
#define MEM_SZ 256
#endif
#ifndef chck
#define chck 0
#endif
#ifndef errPrnt
#define errPrnt 1
#endif

#define PROMPT   "(trnsdbg) "
#define MAX_ARGS 16

/* ---------------------------------------------------------------- tracing */

static void echo(const char *Msg)
{
#if chck
    printf("\t%s\n", Msg);
#else
    (void)Msg;
#endif
}

static int err(const char *Msg)
{
#if errPrnt
    fprintf(stderr, "ERROR: %s\n", Msg);
#else
    (void)Msg;
#endif

    return 0;
}

/* ---------------------------------------------------------------- parsing */

/* Split `line` in place into argv[]. A double-quoted run stays one token, so
 * `crtBrkpnSt "outer loop"` is one argument. Backslash escapes the next
 * character. Returns the count, -1 on an unterminated quote, -2 on overflow. */
static int tokenize(char *line, char *argv[], int max)
{
    int argc = 0;
    char *p = line;

    while (*p) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        if (argc == max) return -2;

        char *out = p;                  /* write cursor; unescaping shrinks */
        argv[argc++] = out;
        int quoted = 0;

        while (*p && (quoted || (*p != ' ' && *p != '\t'))) {
            if (*p == '"')  { quoted = !quoted; p++; continue; }
            if (*p == '\\' && p[1]) p++;
            *out++ = *p++;
        }
        if (quoted) return -1;
        if (*p) p++;                    /* step past the delimiter before we
                                           clobber it with the terminator */
        *out = '\0';
    }
    return argc;
}

/* strtol with every failure mode checked: empty, trailing junk, overflow. */
static int parse_long(const char *s, long *out)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 0);
    if (end == s || *end || errno == ERANGE) return 0;
    *out = v;
    return 1;
}

/* The JNI layer laundered every jint through a counting loop
 * (`for (i = 0; i < jniLinNum; i++) LinNum++;`). Off the JVM that was only
 * ever an identity copy, so the whole thing collapses to this check. */
static int arg_int(const char *s, int *out)
{
    long v;

    if (!parse_long(s, &v) || v < 0 || v > 1000000) {
        printf("Invalid number: %s\n", s);
        return 0;
    }
    *out = (int)v;
    return 1;
}

/* --------------------------------------------------------------- commands */

typedef struct {
    const char *name;
    int         min_args, max_args;     /* excluding the command word */
    int       (*fn)(int argc, char **argv);   /* 0 = continue, 1 = quit */
    const char *usage;
    const char *blurb;
} command;

static int cmd_help(int argc, char **argv);   /* defined after the table */

/* ---- init ------------------------------------------------------------- */

static int cmd_InitFn()
{
    echo("InitFn");

    if (!ML_initLinNumMap()) {
        err("Cannot get Line Number Mapping");
        return 0;
    }

    if (!ML_initFuncTbl()) {
        err("Cannot get Function Table");
        return 0;
    }

    if (!ML_initSymblTbl()) {
        err("Cannot get Symbol Table");
        return 0;
    }

    ML_InitBrkpnLst();

    puts("Initialised");
    return 0;
}

static int cmd_LoadExe(int argc, char **argv)
{
    (void)argc;
    echo("MLgetexepath");

    if (!ML_setExePath(argv[1])) {
        err("Cannot retrieve information from executable");
    }

    cmd_InitFn();

    return 0;
}

/* ---- watch list ------------------------------------------------------- */

static int cmd_addNwWtchVar(int argc, char **argv)
{
    (void)argc;
    echo("addNwWtchVar");

    ML_addWtchLst(argv[1]);
    return 0;
}

static int cmd_delWtchVar(int argc, char **argv)
{
    (void)argc;
    echo("delWtchVar");

    ML_delWtchLst(argv[1]);
    return 0;
}

static int cmd_watchVar(int argc, char **argv)
{
    (void)argc;
    echo("watchVar");

    static char WtchVal[MEM_SZ];

    WtchVal[0] = '\0';

    ML_watchVar(argv[1], WtchVal);

    if (WtchVal[0])
        printf("  %-20s %s\n", argv[1], WtchVal);

    return 0;
}

static int cmd_mkWatch(int argc, char **argv)
{
    (void)argc; (void)argv;
    echo("mkWatch");

    /* static, not automatic: two MEM_SZ x MEM_SZ char arrays are far too big
     * for a stack frame once MEM_SZ grows. Same for every table below. */
    static char Wtch[MEM_SZ][MEM_SZ];
    static char WtchVal[MEM_SZ][MEM_SZ];
    int WtchCntr = 0;
    int i;

    ML_mkWatch(Wtch, WtchVal, &WtchCntr);

    if (!WtchCntr)
        puts("  (no watch variables)");

    for (i = 0; i < WtchCntr; i++)
        printf("  %-24s %s\n", Wtch[i], WtchVal[i]);

    return 0;
}

/* ---- tables ----------------------------------------------------------- */

static int cmd_getLnMp(int argc, char **argv)
{
    (void)argc; (void)argv;
    echo("getLnMp");

    static char gVrtlAddr[MEM_SZ][MEM_SZ];
    static int  gLinNum[MEM_SZ];
    int LnNmMpCntr = 0;
    int i;

    ML_gvLinNumMap(gVrtlAddr, gLinNum, &LnNmMpCntr);

    printf("  %-20s %s\n", "ADDRESS", "LINE");
    for (i = 0; i < LnNmMpCntr; i++)
        printf("  %-20s %d\n", gVrtlAddr[i], gLinNum[i]);

    return 0;
}

static int cmd_getFncNm(int argc, char **argv)
{
    (void)argc; (void)argv;
    echo("getFncNm");

    static char         FnNam[MEM_SZ][MEM_SZ];
    static unsigned int FnDeclLine[MEM_SZ];
    static int          FnStrtPC[MEM_SZ];
    static int          FnEndPC[MEM_SZ];
    int FuncCntr = 0;
    int i;

    ML_gvFuncTbl(FnDeclLine, FnNam, FnStrtPC, FnEndPC, &FuncCntr);

    printf("  %-24s %-8s %-12s %s\n", "FUNCTION", "DECL", "START PC", "END PC");
    for (i = 0; i < FuncCntr; i++)
        printf("  %-24s %-8u %-12d %d\n",
               FnNam[i], FnDeclLine[i], FnStrtPC[i], FnEndPC[i]);

    return 0;
}

static int cmd_getSymblTbl(int argc, char **argv)
{
    (void)argc; (void)argv;
    echo("getSymblTbl");

    static char         VarNam[MEM_SZ][MEM_SZ];
    static unsigned int VarDeclLine[MEM_SZ];
    static int          VarScope[MEM_SZ];
    static long         VarVMVal[MEM_SZ];
    static char         VarType[MEM_SZ][MEM_SZ];
    static int          VarTypeSz[MEM_SZ];
    static char         VarFnNam[MEM_SZ][MEM_SZ];
    int VarCntr = 0;
    int i;

    ML_gvSymblTbl(VarNam, VarDeclLine, VarScope, VarVMVal,
                  VarType, VarTypeSz, VarFnNam, &VarCntr);

    printf("  %-20s %-6s %-8s %-18s %-12s %-5s %s\n",
           "NAME", "DECL", "SCOPE", "ADDR/OFFSET", "TYPE", "SIZE", "FUNCTION");

    for (i = 0; i < VarCntr; i++) {
        char loc[MEM_SZ];

        /* Globals carry an absolute virtual address, locals a frame offset —
         * the JNI layer made the same split before handing it to Java. */
        if (VarScope[i] == 1)
            sprintf(loc, "0x%lx", VarVMVal[i]);
        else
            sprintf(loc, "%ld", VarVMVal[i]);

        printf("  %-20s %-6u %-8s %-18s %-12s %-5d %s\n",
               VarNam[i], VarDeclLine[i],
               VarScope[i] == 1 ? "Global" : "Local",
               loc, VarType[i], VarTypeSz[i], VarFnNam[i]);
    }

    return 0;
}

static int cmd_gvStckTrc(int argc, char **argv)
{
    (void)argc; (void)argv;
    echo("gvStckTrc");

    static char StckTrc[MEM_SZ][MEM_SZ];
    int StckTrcCntr = 0;
    int i;

    if (!ML_gvStckTrc(StckTrc, &StckTrcCntr)) {
        puts("No stack trace available");
        return 0;
    }

    for (i = 0; i < StckTrcCntr; i++)
        printf("  #%-3d %s\n", i, StckTrc[i]);

    return 0;
}

static int cmd_getAssemCode(int argc, char **argv)
{
    (void)argc;
    echo("getAssemCode");

    static char AssemCode[MEM_SZ][MEM_SZ];
    int AssemCodeCntr = 0;
    int i;

    if (!ML_gvAssemCode(AssemCode, &AssemCodeCntr)) {
        err("Cannot disassemble executable");
        return 0;
    }

    for (i = 0; i < AssemCodeCntr; i++)
        printf("  %s\n", AssemCode[i]);

    return 0;
}

static int cmd_getRegsStrct(int argc, char **argv)
{
    (void)argc; (void)argv;
    echo("getRegsStrct");

    static char RegsNam[MEM_SZ][MEM_SZ];
    static char RegsVal[MEM_SZ][MEM_SZ];
    int RSCntr = 0;
    int i;

    if (!ML_gvRegsStrct(RegsNam, RegsVal, &RSCntr)) {
        err("Cannot retrieve register values");
        return 0;
    }

    for (i = 0; i < RSCntr; i++)
        printf("  %-8s %s\n", RegsNam[i], RegsVal[i]);

    return 0;
}

/* ---- breakpoint sets -------------------------------------------------- */

static int cmd_dltBrkpnSt(int argc, char **argv)
{
    (void)argc;
    echo("dltBrkpnSt");

    if (!ML_DltBrkpnStName(argv[1])) {
        printf("Cannot delete breakpoint set: %s\n", argv[1]);
        return 0;
    }

    printf("Deleted breakpoint set %s\n", argv[1]);
    return 0;
}

static int cmd_dispStNam(int argc, char **argv)
{
    (void)argc; (void)argv;
    echo("dispStNam");

    static char StNam[MEM_SZ][MEM_SZ];
    int BrkpntStNamCntr = 0;
    int i;

    ML_gvBrkpntStNam(StNam, &BrkpntStNamCntr);

    if (!BrkpntStNamCntr)
        puts("  (no breakpoint sets)");
    else
        puts("Set Name\tLines");

    for (i = 0; i < BrkpntStNamCntr; i++)
        ML_prntStLines(StNam[i]);

    return 0;
}

static int cmd_addLnToBrkpntSt(int argc, char **argv)
{
    (void)argc;
    echo("addLnToBrkpntSt");

    int LinNum;

    if (!arg_int(argv[2], &LinNum))
        return 0;

    if (!ML_AddLnToBrkpnSt(argv[1], LinNum)) {
        return 0;
    }

    printf("Added line %d to set %s\n", LinNum, argv[1]);
    return 0;
}

static int cmd_delLnFrmBrkpntSt(int argc, char **argv)
{
    (void)argc;
    echo("delLnFrmBrkpntSt");

    int LinNum;

    if (!arg_int(argv[2], &LinNum))
        return 0;

    if (!ML_DelLnFrmBrkpnSt(argv[1], LinNum)) {
        return 0;
    }

    printf("Removed line %d from set %s\n", LinNum, argv[1]);
    return 0;
}

/* ---- breakpoints ------------------------------------------------------ */

static int cmd_setBreakpoint(int argc, char **argv)
{
    (void)argc;
    echo("setBreakpoint");

    int LinNum;

    if (!arg_int(argv[1], &LinNum))
        return 0;

    ML_AddBrkptLnNum(LinNum);
    return 0;
}

static int cmd_remBreakpoint(int argc, char **argv)
{
    (void)argc;
    echo("remBreakpoint");

    int LinNum;

    if (!arg_int(argv[1], &LinNum))
        return 0;

    ML_RemBrkptLnNum(LinNum);
    return 0;
}

static int cmd_dispBreakpoints(int argc, char **argv)
{
    (void)argc; (void)argv;
    echo("dispBreakpoints");

    if (!ML_dispBreakpoints()) {
        err("No Breakpoints in the code");
        return 0;
    }
    return 0;
}

static int cmd_getCurLnNum(int argc, char **argv)
{
    (void)argc; (void)argv;
    echo("getCurLnNum");

    int LinNum;

    if (!ML_gvBrkpntLine(&LinNum)) {
        puts("Program is not stopped at a known line");
        return 0;
    }

    printf("Current line number: %d\n", LinNum);

    return 0;
}

/* ---- Skip breakpoint ---------------------------------------------------------- */

static int cmd_setSkipBreakpoint(int argc, char **argv)
{
	(void)argc;
	echo("setSkipBreakpoint");

	int LinNum, skipCntr;
    	if (!arg_int(argv[1], &LinNum))
        	return 0;
	if (!arg_int(argv[2], &skipCntr))
        	return 0;

	// The return value of a cmd_ is "quit the REPL", so the outcome of the
	// request has to be reported here.  One fixed line for any refusal,
	// whatever the reason printed above it was.

	if (!ML_setSkipBreakpoint(LinNum, skipCntr))
		printf("setSkipBreakpoint failed\n");

	return 0;
}

static int cmd_remSkipBreakpoint(int argc, char **argv)
{
	(void)argc;
	echo("remSkipBreakpoint");

	int LinNum;
    	if (!arg_int(argv[1], &LinNum))
        	return 0;

	ML_remSkipBreakpoint(LinNum);
	return 0;
}


/* ---- running ---------------------------------------------------------- */

static int cmd_strtRun(int argc, char **argv)
{
    echo("strtRun");

    char ExecPath[MEM_SZ];

    ML_gvExePath(ExecPath);

    if (!ML_strtTrgt(ExecPath))
        err("Internal Error has occurred");

    return 0;
}

static int cmd_step(int argc, char **argv)
{
    echo("strtRun");
    (void)argc;
    (void)argv;

    ML_step();

    return 0;
}

static int cmd_contProg(int argc, char **argv)
{
    echo("contProg");
    if (!ML_contRun())
        err("User program is not able to continue");
    return 0;
}

/*------------ activate deactivate breakpoints and sets ------------------ */
static int cmd_addActvBrkptSet(int argc, char **argv)
{
	(void)argc;

	ML_addActvBrkptSet(argv[1]);

	return 0;
}

static int cmd_remActiveBrkptSet(int argc, char **argv)
{
	(void)argc;

	ML_remActiveBrkptSet(argv[1]);

	return 0;
}

static int cmd_showActvBrkptSets(int argc, char **argv)
{
	(void)argc, (void)argv;
	ML_showActvBrkptSets();
	return 0;
}

static int cmd_remAllActiveBrkptSet(int argc, char **argv)
{
	(void)argc, (void)argv;
	ML_remAllActiveBrekptSets();
	return 0;
}


/* ---- session ---------------------------------------------------------- */

static int cmd_quit(int argc, char **argv)
{
    (void)argc; (void)argv;
    return 1;
}

static const command commands[] = {
  { "help",        0, 1, cmd_help,        "help [command]",            "list commands"            },
  { "loadExe",1, 1, cmd_LoadExe,"loadExe <exe>",        "loadExe and initialize system"    },
  { "dispAsmblyCode",0, 0, cmd_getAssemCode,"dispAsmblyCode",        "Display Assembly code from Exe"    },

  { "addWatchVar",1, 1, cmd_addNwWtchVar,"addWatchVar <var>",        "add a watch variable to a list to observe"     },
  { "remWatchVar",  1, 1, cmd_delWtchVar,  "remWatchVar <var>",          "drop a watch variable fromt he list to observe"    },
  { "watch",     1, 1, cmd_watchVar,     "watch <var>",                   "watch the value of a variable at this moment"  },
  { "watchVarList",     0, 0, cmd_mkWatch,     "watchVarList",                   "watch the values of all the variables in the list at this moment"  },

  { "dispLineMap",     0, 0, cmd_getLnMp,     "dispLineMap",                   "Display line number mapping"          },
  { "dispFnTable",    0, 0, cmd_getFncNm,    "dispFnTable",                  "display function table"           },
  { "dispSymbolTable", 0, 0, cmd_getSymblTbl, "dispSymbolTable",               "display symbol table"             },
  { "dispStackTrace",   0, 0, cmd_gvStckTrc,   "dispStackTrace",                 "display stack trace"              },
  { "getRegStruct",0, 0, cmd_getRegsStrct,"getRegStruct",              "register values"          },

  { "setBreakpoint",1, 1, cmd_setBreakpoint,"setBreakpoint <line number>", "set breakpoint"},
  { "remBreakpoint",1, 1, cmd_remBreakpoint,"remBreakpoint <line number>", "remove breakpoint"},
  { "dispBreakpoints",0,0, cmd_dispBreakpoints,"dispBreakpoints", "display details of all the breakpoints"},

  { "getCurrentLineNumber", 0, 0, cmd_getCurLnNum, "getCurrentLineNumber", "get the current line number where the program has stopped" },

  { "setSkipBreakpoint", 2, 2, cmd_setSkipBreakpoint, "setSkipBreakpoint <line number> <number of times skip>", "sets the number of times the breakpoint on this line needs to be skipped" },
  { "remSkipBreakpoint", 1, 1, cmd_remSkipBreakpoint, "remSkipBreakpoint <line number>", "removes the line number from skipping breakpoint. The breakpoint remains intact" },

  { "dltBrkpnSt",  1, 1, cmd_dltBrkpnSt,  "dltBrkpnSt <name>",         "delete a breakpoint set"  },
  { "dispStNam",   0, 0, cmd_dispStNam,   "dispStNam",                 "list set names"           },
  { "addLnToBrkpntSt",  2, 2, cmd_addLnToBrkpntSt,
                        "addLnToBrkpntSt <set> <line>",                "add a line to a set"      },
  { "delLnFrmBrkpntSt", 2, 2, cmd_delLnFrmBrkpntSt,
                        "delLnFrmBrkpntSt <set> <line>",               "drop a line from a set"   },

  { "addActiveBrkptSet", 1, 1, cmd_addActvBrkptSet, "addActiveBreakpointSet <set name>", "This will be added to active set names and only active set names will be executed if active set names are not empty"},
  { "remActiveBrkptSet", 1, 1, cmd_remActiveBrkptSet, "remActiveBreakpointSet <set name>", "This will remove this set name from the active breakpoint set names list"},
  { "showActiveBrkptSets", 0, 0, cmd_showActvBrkptSets, "showActiveBreakpointSets", "Show all the breakpoint sets which are in active list"},
  { "remAllActiveBrkptSets", 0, 0, cmd_remAllActiveBrkptSet, "remAllActiveBrkptSets", "Remove all active breakpoint sets so the active breakpoint sets is now empty"},

  { "run",     0, 0, cmd_strtRun,     "run",       "start the target"         },
  { "continue",    0, 0, cmd_contProg,    "continue",      "continue the target"      },
  { "step", 0, 0, cmd_step, "step", "step through 1 line in the program"},

  { "quit",        0, 0, cmd_quit,        "quit",                      "exit the debugger"        },
};
static const size_t ncommands = sizeof commands / sizeof commands[0];

static const command *lookup(const char *name)
{
    size_t i;

    for (i = 0; i < ncommands; i++)
        if (strcasecmp(name, commands[i].name) == 0)
            return &commands[i];

    return NULL;
}

static int cmd_help(int argc, char **argv)
{
    size_t i;

    if (argc == 2) {
        const command *c = lookup(argv[1]);

        if (!c) {
            printf("Unknown command: %s\n", argv[1]);
            return 0;
        }
        printf("%-44s %s\n", c->usage, c->blurb);
        return 0;
    }

    for (i = 0; i < ncommands; i++)
        printf("  %-44s %s\n", commands[i].usage, commands[i].blurb);

    return 0;
}

/* ------------------------------------------------------------------- loop */

int main(void)
{
    /* Line-buffer stdout: under a pipe it would otherwise be block buffered
     * and our output would interleave wrongly with the target's. */
    setvbuf(stdout, NULL, _IOLBF, 0);

    char  *line = NULL;
    size_t cap  = 0;
    int    interactive = isatty(STDIN_FILENO);
    int    quit = 0;

    while (!quit) {
        if (interactive) fputs(PROMPT, stdout);

        ssize_t n = getline(&line, &cap, stdin);
        if (n < 0) {                        /* Ctrl-D or read error */
            if (interactive) putchar('\n');
            break;
        }
        if (n > 0 && line[n - 1] == '\n') line[--n] = '\0';

        /* Echo when driven from a pipe or script, so transcripts read back. */
        if (!interactive) printf(PROMPT "%s\n", line);

        char *s = line;
        while (*s == ' ' || *s == '\t') s++;
        if (!*s || *s == '#') continue;     /* blank line or comment */

        char *argv[MAX_ARGS];
        int   argc = tokenize(s, argv, MAX_ARGS);
        if (argc == -1) { puts("Unterminated quote");  continue; }
        if (argc == -2) { puts("Too many arguments");  continue; }
        if (argc ==  0) continue;

        const command *c = lookup(argv[0]);
        if (!c) {
            printf("Unknown command: %s (try `help`)\n", argv[0]);
            continue;
        }
        if (argc - 1 < c->min_args || argc - 1 > c->max_args) {
            printf("Usage: %s\n", c->usage);
            continue;
        }
        quit = c->fn(argc, argv);
    }

    free(line);
    ML_closePipe();
    return 0;
}
