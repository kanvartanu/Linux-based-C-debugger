#include "FnProtyp.h"
#include "ML_export.h"

#include <stdio.h> 
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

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

// Handle Input of Target Program

int ML_IPSend(char *Msg)
{
	echo("ML_IPSend");

	SizChck("ML_Msg", strlen(Msg));

	return CL_IPSend(Msg);
}

int ML_closePipe()
{
	echo("ML_closePipe");

	return CL_closePipe();
}

void ML_stpTrgt()
{
	echo("ML_stpTrgt");

	CL_stpTrgt();
}

// Breakpoint Line Number

int ML_gvBrkpntLine(int *LinNumloc)
{
	echo("ML_gvBrkpntLine");

	long VrtlAddr = -1;
	long PCRegs;

	int i, j;

	if (!CL_gvPCRegs(&PCRegs))
		return 0;

	char SVrtlAddr[MEM_SZ][MEM_SZ];
	int LinNum[MEM_SZ];
	int LnNmMpCntr;

	ML_gvLinNumMap(SVrtlAddr, LinNum, &LnNmMpCntr);

	for (i = 0; i < LnNmMpCntr; i++)
	{
		sscanf(SVrtlAddr[i], "%*d%*c%lx", &VrtlAddr);

		if (VrtlAddr == PCRegs)
		{
			*LinNumloc = LinNum[i];

			return 1;
		}
	}

	return 0;
}

// Get Register Values

int ML_gvRegsStrct(char RegsNam[][MEM_SZ], char RegsVal[][MEM_SZ], int *RSCntrloc)
{
	echo("ML_gvRegsStrct");

	RegsStrct RS[10];
	int RSCntr = *RSCntrloc;

	if (!CL_gvRegsStrct(RS, &RSCntr))
		return 0;

	int i;
	for (i = 0; i < 10; i++)
	{
		strcpy(RegsNam[i], RS[i].RegsNam);
		strcpy(RegsVal[i], RS[i].RegsVal);

		SizChck("ML_RegsNam[i]", strlen(RegsNam[i]));
		SizChck("ML_RegsVal[i]", strlen(RegsVal[i]));

		SizChck("ML_RS[i].RegsNam", strlen(RS[i].RegsNam));
		SizChck("ML_RS[i].RegsVal", strlen(RS[i].RegsVal));
	}

	*RSCntrloc = RSCntr;
	return 1;
}

// Stack Trace

int ML_gvStckTrc(char StckTrc[MEM_SZ][MEM_SZ], int *StckTrcCntrloc)
{
	echo("ML_gvStckTrc");

	int StckTrcCntr = 0;

	char LVrtlAddr[MEM_SZ][MEM_SZ];
	int LLinNum[MEM_SZ];
	int LLnNmMpCntr;

	char FuncNm[MEM_SZ][MEM_SZ];
	unsigned int FnDeclLin[MEM_SZ];
	int FnStrtPC[MEM_SZ];
	int FnEndPC[MEM_SZ];
	int FuncCntr = 0; 

	ML_gvLinNumMap(LVrtlAddr, LLinNum, &LLnNmMpCntr);

	ML_gvFuncTbl(FnDeclLin, FuncNm, FnStrtPC, FnEndPC, &FuncCntr);

	// Get the present active function

	long VrtlAddr;
	int LinNum;
	int i;

	if (!ML_gvBrkpntLine(&LinNum))
		return 0;

	for (i = 0; i < FuncCntr; i++)
	{
		if ((FnStrtPC[i] <= LinNum && FnEndPC[i] >= LinNum) || (FnDeclLin[i] == LinNum))
		{
			strcpy(StckTrc[StckTrcCntr], FuncNm[i]);

			SizChck("ML_StckTrc[StckTrcCntr]", strlen(StckTrc[StckTrcCntr]));
			SizChck("ML_FuncNm[i].FnNam", strlen(FuncNm[i]));

			StckTrcCntr++;

			break;
		}
	}

	// Get the subsequent activation recordrs

	long RtrnAddr;
	long BPRegs;

	if (!CL_gvBPRegs(&BPRegs))
		return 0;

	long CallAddr;
	long BestAddr;
	long LoAddr = -1;
	long HiAddr = -1;
	int Found;

	// The span the line table covers.  A return address outside it belongs to
	// code we have no line numbers for -- the C runtime that called main --
	// and that is where the trace ends.

	for (i = 0; i < LLnNmMpCntr; i++)
	{
		sscanf(LVrtlAddr[i], "%*d%*c%lx", &VrtlAddr);

		if (LoAddr < 0 || VrtlAddr < LoAddr)
			LoAddr = VrtlAddr;

		if (VrtlAddr > HiAddr)
			HiAddr = VrtlAddr;
	}

	while (StckTrcCntr < MEM_SZ)
	{
		if (!CL_getBPVMAddr(&BPRegs,&RtrnAddr))
			break;

		if (BPRegs == 0)
			break;

		// RtrnAddr is where the callee comes back to, one instruction past
		// the call.  The frame belongs to the line the call itself is on, so
		// the lookup is for the byte before it.

		CallAddr = RtrnAddr - 1;

		if (CallAddr < LoAddr || CallAddr > HiAddr)
			break;

		// The line owning CallAddr is the one with the highest address not
		// above it; an exact hit is just that search's best case.

		BestAddr = -1;
		Found = 0;

		for (i = 0; i < LLnNmMpCntr; i++)
		{
			sscanf(LVrtlAddr[i], "%*d%*c%lx", &VrtlAddr);

			SizChck("ML_LnNmMp[i].VrtlAddr", strlen(LVrtlAddr[i]));

			if (VrtlAddr <= CallAddr && VrtlAddr > BestAddr)
			{
				BestAddr = VrtlAddr;
				LinNum = LLinNum[i];
				Found = 1;
			}
		}

		if (!Found)
			break;

		Found = 0;

		for (i = 0; i < FuncCntr; i++)
		{
			if ((FnStrtPC[i] <= LinNum && FnEndPC[i] >= LinNum) || (FnDeclLin[i] == LinNum))
			{
				strcpy(StckTrc[StckTrcCntr], FuncNm[i]);

				SizChck("ML_StckTrc[StckTrcCntr]", strlen(StckTrc[StckTrcCntr]));
				SizChck("ML_FuncNm[i].FnNam", strlen(FuncNm[i]));

				StckTrcCntr++;
				Found = 1;

				break;
			}
		}

		if (!Found)
			break;
	}

	*StckTrcCntrloc = StckTrcCntr;

	return StckTrcCntr > 0;
}

int ML_gvAssemCode(char MCCode[][MEM_SZ], int *MCCodeCntrLoc)
{
	echo("ML_gvAssemCode");

	int MCCodeCntr = *MCCodeCntrLoc;

	char VrtlAddr[MEM_SZ][MEM_SZ];
	int LinNum[MEM_SZ];
	int LnNmMpCntr = 0;

	ML_gvLinNumMap(VrtlAddr, LinNum, &LnNmMpCntr);

	if (LnNmMpCntr != 0)
	{
		unsigned int StrtVrtlAddr;
		unsigned int EndVrtlAddr;

		sscanf(VrtlAddr[0], "%x", &StrtVrtlAddr);
		sscanf(VrtlAddr[LnNmMpCntr - 1], "%x", &EndVrtlAddr);

		if (!CL_gvAssemCode(MCCode, &MCCodeCntr, ExePathGlob, StrtVrtlAddr, EndVrtlAddr))
			return 0;

		*MCCodeCntrLoc = MCCodeCntr;

		return 1;
	}

	return 0;
}
