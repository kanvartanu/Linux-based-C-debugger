#ifndef FNPROTYP_H
#define FNPROTYP_H

#define MEM_SZ 128
#define chck 0
#define siz 0
#define errPrnt 1

#include <unistd.h>

extern char ExePathGlob[MEM_SZ];


typedef struct
{
	char VrtlAddr[MEM_SZ];			// Virtual Address of Machine Code
	int LinNum;				// Line number of source code
}LineNumMap;

typedef struct ML_ActiveBreakpointSets
{
	char * name;
	struct ML_ActiveBreakpointSets * next;
} ML_ActiveBreakpointSets;

extern ML_ActiveBreakpointSets * headActiveBreakpointSets;

typedef struct ML_BrkpnLstStName
{
	int bstNameIndex;
	struct ML_BrkpnLstStName *next;
} ML_BrkpnLstStName;

typedef struct
{
	int LinNum;		// This is the bool to tell if this line is selected for breakpoint or not
	int SkipCounter;	// By default this value is 0 (meaning never skip), if used by setSkipBreakpoint then this value shows number of times to skip the breakpoint.
	int SkipConfig;		// The skip count as last set by setSkipBreakpoint.  SkipCounter is the live countdown and gets consumed; this is what it reloads from at the start of each run, so every run skips the same number of times.
	long LastAddr;		// Previous trap address on this line, -1 if not reached yet.  A line owns several addresses; an arrival only counts when the address stops advancing.
	struct ML_BrkpnLstStName *ptrHead;
}ML_BrkpnLst;			// The index is the line number of this array

typedef struct
{
	char WtchVarNam[MEM_SZ];		// The watchlist variable
	char WtchVarVal[MEM_SZ];		// Variable value
}WatchlstStrct;

typedef struct
{
	unsigned int FnDeclLine;		// Function Declaration Line
	char FnNam[MEM_SZ];			// Function Name
	int FnStrtPC;				// Function start line number in source code
	int FnEndPC;				// Function end line number in soirce code
}Fnctns;

typedef struct
{
	unsigned int VarDeclLine;		// Variable Declaration Line
	char VarNam[MEM_SZ];			// Variable Name
	int VarScope;				// Local - 0 or Global - 1
	long int VarVMVal;			// If VM & local = Value is with respect to BP
						// If VM & global = Value is in heap
	char VarType[MEM_SZ];			// Variable Data Type
	int VarTypeSz;				// Data Type size
	char VarFnNam[MEM_SZ];			// Function Name containing the variable
}Vrbls;

typedef struct
{
	long VMAddr;
	long MCCode;
}ValAtMCLine;

typedef struct
{
	char RegsNam[MEM_SZ];
	char RegsVal[MEM_SZ];
}RegsStrct;

int CL_gvVrblsStrct(Vrbls Var[], int *VarCntr12, Fnctns Func[], int FuncCntr);
int CL_gvFnctnsStrct(Fnctns Func[], int *FuncCntrloc, LineNumMap lnm[], int lnmCnt);
int CL_gvLineNumMapStrct(LineNumMap lnm[], int *lnmCntloc);
int CL_getExec(char ExecPath[]);
int CL_gvSrcFlPth(char SrcFlPth_loc[]);
int CL_delFile();

int CL_IPSend(char *Msg);
int CL_OPRecv(char *Msg);
int CL_mkPipe();
int CL_crtChld(char *ExecPath);
int CL_gvMCCode(long *MCCodeloc, long VMAddr);
void CL_stpTrgt();
int CL_runTrgt();
int CL_waitTrgtRspns();
int CL_stepInstr();
int CL_rwndPC();
int CL_closePipe();
int CL_mrkCode(long Code, long VMAddr);
int CL_gvPCRegs(long *PCRegsloc);
int CL_gvBPRegs(long *BPRegsloc);
int CL_gvRegsStrct(RegsStrct RS[], int *RSCntrloc);
int CL_getBPVMAddr(long *BPRegsloc, long *RtrnAddrloc);
int CL_gvVarVal(long BPRegs, long *VarValloc);
int CL_gvAssemCode(char MCCode[][MEM_SZ], int *MCCodeCntrLoc, char *ExecPath, unsigned StrtVrtlAddr, unsigned EndVrtlAddr);

#endif /* FNPROTYP_H */
