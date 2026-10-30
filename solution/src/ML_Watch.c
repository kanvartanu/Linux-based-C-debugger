#include "FnProtyp.h"
#include "ML_export.h"

#include <stdio.h> 
#include <stdlib.h>
#include <string.h>

static char Wtch[MEM_SZ][MEM_SZ];
static int WtchCntr = 0;

static void echo(char *Msg)
{
	#if chck
		printf("\t%s\n", Msg);
	#endif
}

static void SizChck(char *Msg, int len)
{
	#if siz
		printf("%s = %d\n", Msg, len);

		if (len > 128)
			printf("\t\t\t\t\t\tSomehing wrong above\n");
	#endif
}

// Render a word read out of the target as the variable's declared type

static void fmtVal(char *VarType, long VarVal, char *Out)
{
	echo("fmtVal");

	if (!strcmp(VarType, "char"))
	{
		char c = *((char *)&VarVal);
		sprintf(Out, "%c", c);
	}

	else if (!strcmp(VarType, "long int"))
	{
		long int li = *((long int *)&VarVal);
		sprintf(Out, "%ld", li);
	}

	else if (!strcmp(VarType, "int"))
	{
		int i;
		memcpy(&i, &VarVal, sizeof(i));
		sprintf(Out, "%d", i);
	}

	else if (!strcmp(VarType, "float"))
	{
		float f;
		memcpy(&f, &VarVal, sizeof(f));
		sprintf(Out, "%f", f);
	}

	else if (!strcmp(VarType, "unsigned int") || !strcmp(VarType, "unsigned"))
	{
		unsigned int ui;
		memcpy(&ui, &VarVal, sizeof(ui));
		sprintf(Out, "%u", ui);
	}

	else if (!strcmp(VarType, "signed int") || !strcmp(VarType, "signed"))
	{
		signed int si;
		memcpy(&si, &VarVal, sizeof(si));
		sprintf(Out, "%d", si);
	}

	else if (!strcmp(VarType, "long"))
	{
		sprintf(Out, "%ld", VarVal);
	}

	else if (!strcmp(VarType, "double"))
	{
		double d;
		memcpy(&d, &VarVal, sizeof(d));
		sprintf(Out, "%lf", d);
	}

	else
	{
		sprintf(Out, "%ld", VarVal);
	}

	SizChck("ML_fmtVal", strlen(Out));
}

// The function whose body encloses the line the target is stopped on.  Left
// empty when the target is not stopped on a line the table knows, which is
// what makes every local out of scope.

static int curFn(char *FnNamOut)
{
	echo("curFn");

	unsigned int FnDeclLine[MEM_SZ];
	char FnNam[MEM_SZ][MEM_SZ];
	int FnStrtPC[MEM_SZ];
	int FnEndPC[MEM_SZ];
	int FuncCntr = 0;

	int BrkLineNum;
	int i;

	FnNamOut[0] = '\0';

	if (!ML_gvBrkpntLine(&BrkLineNum))
		return 0;

	ML_gvFuncTbl(FnDeclLine, FnNam, FnStrtPC, FnEndPC, &FuncCntr);

	for (i = 0; i < FuncCntr; i++)
	{
		if (((FnStrtPC[i] - 1) <= BrkLineNum) && ((FnEndPC[i] - 2) >= BrkLineNum))
		{
			strcpy(FnNamOut, FnNam[i]);

			SizChck("ML_FnNamOut", strlen(FnNamOut));
			SizChck("ML_FnNam[i]", strlen(FnNam[i]));
		}
	}

	return 1;
}

// Add variable to watch list

void ML_addWtchLst(char Var[])
{
	echo("ML_addWtchLst");

	strcpy(Wtch[WtchCntr], Var);

	SizChck("ML_Var", strlen(Var));
	SizChck("ML_Wtch[WtchCntr]", strlen(Wtch[WtchCntr]));

	WtchCntr++;
}

// Delete Variable from Watch List

void ML_delWtchLst(char Var[])
{	
	echo("ML_delWtchLst");

	SizChck("ML_Var", strlen(Var));

	int i;
	int j;

	for(i = 0; i < WtchCntr; i++)
	{
		SizChck("ML_Wtch[i]", strlen(Wtch[i]));

		if(!strcmp(Wtch[i], Var))
		{
			for (j = i; j < (WtchCntr - 1); j++)
				strcpy(Wtch[j], Wtch[j + 1]);

			WtchCntr--;

			break;
		}
	}		
}

// Display Watch List

void ML_gvWtchList(char WtchVarNam[][MEM_SZ], char WtchVarVal[][MEM_SZ], int *WtchVarCntrloc)
{
	echo("ML_gvWtchList");

	int i;

	for (i = 0; i < WtchCntr; i++)
	{
		strcpy(WtchVarNam[i], Wtch[i]);
		strcpy(WtchVarVal[i], "Undefined Symbol");

		SizChck("ML_WtchVarNam[i]", strlen(WtchVarNam[i]));
		SizChck("ML_Wtch[i]", strlen(Wtch[i]));
		SizChck("ML_WtchVarVal[i]", strlen(WtchVarVal[i]));
	}

	*WtchVarCntrloc = WtchCntr;
}

// Watch a variable
//
// The name is resolved against the target's own symbol table in the context
// the target is stopped in -- a local of the function that owns the current
// line, or a global -- so any variable in scope can be watched whether or not
// it is on the watch list.

void ML_watchVar(char Var[], char WtchVal[])
{
	echo("ML_watchVar");

	char VarNam[MEM_SZ][MEM_SZ];
	unsigned int VarDeclLine[MEM_SZ];
	int VarScope[MEM_SZ];
	long VarVMVal[MEM_SZ];
	char VarType[MEM_SZ][MEM_SZ];
	int VarTypeSz[MEM_SZ];
	char VarFnNam[MEM_SZ][MEM_SZ];
	int VarCntr = 0;

	char CurFnNam[MEM_SZ];
	long BPRegs;
	long VarVal;
	int Known = 0;
	int i;

	SizChck("ML_Var", strlen(Var));

	ML_gvSymblTbl(VarNam, VarDeclLine, VarScope, VarVMVal, VarType, VarTypeSz, VarFnNam, &VarCntr);

	// A name the debug info describes nowhere is not a variable at all, which
	// is a different answer from one that is simply not readable from here.

	for (i = 0; i < VarCntr; i++)
	{
		if (!strcmp(VarNam[i], Var))
		{
			Known = 1;
			break;
		}
	}

	if (!Known)
	{
		printf("Variable name is not present\n");

		return;
	}

	strcpy(WtchVal, "Undefined Symbol");

	// Locals live at an offset from the frame pointer, so nothing is readable
	// until the target is stopped and the frame is known.

	if (!CL_gvBPRegs(&BPRegs))
		return;

	curFn(CurFnNam);

	for (i = 0; i < VarCntr; i++)
	{
		if (strcmp(VarNam[i], Var))
			continue;

		// Globals are visible everywhere; a local only from inside the
		// function that declares it.

		if (VarScope[i] != 1 && strcmp(VarFnNam[i], CurFnNam))
			continue;

		if (VarScope[i] == 0)
		{
			if (!CL_gvVarVal(BPRegs + VarVMVal[i], &VarVal))
				return;
		}

		else if (!CL_gvVarVal(VarVMVal[i], &VarVal))
			return;

		fmtVal(VarType[i], VarVal, WtchVal);

		return;
	}
}

// Get Variable values of variables from watch list
int ML_mkWatch(char WtchVarNam[][MEM_SZ], char WtchVarVal[][MEM_SZ], int *WLSCntrloc)
{
	echo("ML_mkWatch");

	WatchlstStrct WLS[MEM_SZ];
	int WLSCntr;

	// Get BP regs from CL

	long BPRegs;
	if (!CL_gvBPRegs(&BPRegs))
	{
		int WLSCntr;

		ML_gvWtchList(WtchVarNam, WtchVarVal, &WLSCntr);

		*WLSCntrloc = WLSCntr;

		return -1;
	}

	// Find the function the target is stopped in

	char VarFnNam[MEM_SZ];

	if (!curFn(VarFnNam))
		return 0;

	// Accessing values of elements of watch list

	int i;
	int j;
	int flag = 0;

	WLSCntr = 0;

	long VarVal;

	char VarNam[MEM_SZ][MEM_SZ];
	unsigned int VarDeclLine[MEM_SZ];
	int VarScope[MEM_SZ];
	long VarVMVal[MEM_SZ];
	char VarType[MEM_SZ][MEM_SZ];
	int VarTypeSz[MEM_SZ];
	char SVarFnNam[MEM_SZ][MEM_SZ];
	int VarCntr;

	ML_gvSymblTbl(VarNam, VarDeclLine, VarScope, VarVMVal, VarType, VarTypeSz, SVarFnNam, &VarCntr);

	for (i = 0; i < WtchCntr; i++)
	{
		for (j = 0; j < VarCntr; j++)
		{
			if (!strcmp(VarNam[j], Wtch[i]) && (!strcmp(SVarFnNam[j], VarFnNam) || (VarScope[j] == 1)))
			{
				strcpy(WLS[WLSCntr].WtchVarNam, VarNam[j]);

				SizChck("ML_WLS[WLSCntr].WtchVarNam", strlen(WLS[WLSCntr].WtchVarNam));
				SizChck("ML_VarNam", strlen(VarNam[j]));

				// Scope

				int Got = 0;

				if (VarScope[j] == 0)
					Got = CL_gvVarVal(BPRegs + VarVMVal[j], &VarVal);

				else if (VarScope[j] == 1)
					Got = CL_gvVarVal(VarVMVal[j], &VarVal);

				// A name whose value cannot be read costs that one row its
				// value, not the whole list: the rest are still reported.

				if (Got)
					fmtVal(VarType[j], VarVal, WLS[WLSCntr].WtchVarVal);

				else
					strcpy(WLS[WLSCntr].WtchVarVal, "Undefined Symbol");

				WLSCntr++;

				flag = 1;

				break;
			}
		}

		if (flag == 0)
		{
			strcpy(WLS[WLSCntr].WtchVarNam, Wtch[i]);
			strcpy(WLS[WLSCntr].WtchVarVal, "Undefined Symbol");
			WLSCntr++;
		}

		if (flag == 1)
			flag = 0;
	}

	for (i = 0; i < WLSCntr; i++)
	{
		strcpy(WtchVarNam[i], WLS[i].WtchVarNam);
		strcpy(WtchVarVal[i], WLS[i].WtchVarVal);
	}

	*WLSCntrloc = WLSCntr;

	return 1;
}
