#include "FnProtyp.h"
#include "ML_export.h"

#include <stdio.h> 
#include <stdlib.h>
#include <string.h>

char ExePathGlob[MEM_SZ];

static Vrbls Var[MEM_SZ];
static int VarCntr;

static LineNumMap LnNmMp[MEM_SZ];
static int LnNmMpCntr;

static Fnctns Func[MEM_SZ];
static int FuncCntr;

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

static int err(char *Msg)
{
	#if errPrnt
		fprintf(stderr, "ERROR: %s\n", Msg);
	#endif

	return 0;
}

int ML_gvExePath(char ExePath[])
{
	echo("ML_gvExePath");

	strcpy(ExePath, ExePathGlob);

	SizChck("ML_ExePath5", strlen(ExePath));
	SizChck("ML_ExePathGlob", strlen(ExePathGlob));

	return 1;
}

//Function to get the source code path and Line mapping information from CL

int ML_setExePath(char ExePath[])
{	
	echo("ML_setExePath");

	char SrcFlPth[MEM_SZ];

	strcpy(ExePathGlob, ExePath);

	if (!CL_getExec(ExePath))
		return 0;

	if (!CL_gvSrcFlPth(SrcFlPth))
		return 0;

	SizChck("ML_ExePath5", strlen(ExePath));
	SizChck("ML_ExePathGlob", strlen(ExePathGlob));
	SizChck("ML_SrcFlPth5", strlen(SrcFlPth));

	return 1;
}

// Global / Local Variable Information

void ML_gvSymblTbl(char VarNam[][MEM_SZ], unsigned int VarDeclLine[], int VarScope[], long VarVMVal[], char VarType[][MEM_SZ], int VarTypeSz[], char VarFnNam[][MEM_SZ], int *VarCntrloc)
{
	echo("ML_gvSymblTbl");

	int i;
	for(i = 0; i < VarCntr; i++)
	{
		strcpy(VarNam[i], Var[i].VarNam);
		VarDeclLine[i] = Var[i].VarDeclLine;
		VarScope[i] = Var[i].VarScope;
		VarVMVal[i] = Var[i].VarVMVal;
		strcpy(VarType[i], Var[i].VarType);
		VarTypeSz[i] = Var[i].VarTypeSz;
		strcpy(VarFnNam[i], Var[i].VarFnNam);

		SizChck("ML_VarNam[i]", strlen(VarNam[i]));
		SizChck("ML_VarType[i]", strlen(VarType[i]));
		SizChck("ML_VarFnNam[i]", strlen(VarFnNam[i]));

		SizChck("ML_Var[i].VarNam", strlen(Var[i].VarNam));
		SizChck("ML_Var[i].VarType", strlen(Var[i].VarType));
		SizChck("ML_Var[i].VarFnNam", strlen(Var[i].VarFnNam));
	}

	*VarCntrloc = VarCntr;
}

int ML_initSymblTbl()
{
	echo("ML_initSymblTbl");

	if (!CL_gvVrblsStrct(Var, &VarCntr, Func, FuncCntr))
		return err("Cannot retrieve Symbol Table");

	return 1;
}

// Line Number Mappings

void ML_gvLinNumMap(char VrtlAddr[][MEM_SZ], int LinNum[], int *LnNmMpCntrloc)
{
	echo("ML_gvLinNumMap");

	int i;

	for (i = 0; i < LnNmMpCntr; i++)
	{
		strcpy(VrtlAddr[i], LnNmMp[i].VrtlAddr);
		LinNum[i] = LnNmMp[i].LinNum;

		SizChck("ML_VrtlAddr[i]", strlen(VrtlAddr[i]));
		SizChck("ML_LnNmMp[i].VrtlAddr", strlen(LnNmMp[i].VrtlAddr));
	}

	*LnNmMpCntrloc = LnNmMpCntr;
}

int ML_initLinNumMap()
{
	echo("ML_initLinNumMap");

	if (!CL_gvLineNumMapStrct(LnNmMp, &LnNmMpCntr))
		return err("Cannot retrieve line number mapping");

	return 1;
}

// Function Table

void ML_gvFuncTbl(unsigned int FnDeclLine[], char FnNam[][MEM_SZ], int FnStrtPC[], int FnEndPC[], int *FuncCntrloc)
{
	echo("ML_gvFuncTbl");

	int i;
	for (i = 0; i < FuncCntr; i++)
	{
		FnDeclLine[i] = Func[i].FnDeclLine;
		strcpy(FnNam[i], Func[i].FnNam);
		FnStrtPC[i] = Func[i].FnStrtPC;
		FnEndPC[i] = Func[i].FnEndPC;

		SizChck("ML_FnNam[i]", strlen(FnNam[i]));
		SizChck("ML_Func[i].FnNam", strlen(Func[i].FnNam));
	}

	*FuncCntrloc = FuncCntr;
}

int ML_initFuncTbl()
{
	echo("ML_initFuncTbl");

	if (CL_gvFnctnsStrct(Func, &FuncCntr, LnNmMp, LnNmMpCntr) == 0)
		return err("Cannot retrieve Function Table");

	return 1;
}
