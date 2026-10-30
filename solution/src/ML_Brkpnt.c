#include "FnProtyp.h"
#include "ML_export.h"
#include <stdio.h> 
#include <stdlib.h>
#include <string.h>

ML_ActiveBreakpointSets * headActiveBreakpointSets = NULL;

static ValAtMCLine VAML[MEM_SZ];
static int VAMLCntr = 0;

static char BrkpnStName[MEM_SZ][MEM_SZ];
static ML_BrkpnLst BrkpnLst[MEM_SZ];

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

void ML_InitBrkpnLst()
{
	echo("ML_InitBrkpnLst");

	int i;

	for(i = 1; i < MEM_SZ; i++)
	{
		BrkpnLst[i].LinNum = 0;
		BrkpnLst[i].SkipCounter = 0;
		BrkpnLst[i].SkipConfig = 0;
		BrkpnLst[i].LastAddr = -1;
		BrkpnLst[i].ptrHead = NULL;
		
		strcpy(BrkpnStName[i], "\0");

		SizChck("ML_BrkpnStName[i]", strlen(BrkpnStName[i]));
	}
}

//Function to check the validity of the breakpoint

int ML_brkpntVldInvld(int Lnn)
{
	echo("ML_brkpntVldInvld");

	LineNumMap LnNmMp[MEM_SZ];	
	int LnNmMpCntr = 0;

	if (!CL_gvLineNumMapStrct(LnNmMp, &LnNmMpCntr))
		return 0;

	int i;
	for (i = 0; i < LnNmMpCntr; i++)
	{
		if(LnNmMp[i].LinNum == Lnn)
			return 1;
	}
		
	return 0;
}

int ML_isBrkpntSet(int Lnn)
{
	if(ML_brkpntVldInvld(Lnn))
	{
		return BrkpnLst[Lnn].LinNum;
	}
	return 0;
}
	
void ML_AddBrkptLnNum(int lnno)
{
	echo("ML_AddBrkptLnNum");

	int i;
	if(ML_brkpntVldInvld(lnno))
	{
		if(!BrkpnLst[lnno].LinNum)
		{
			BrkpnLst[lnno].LinNum = 1;
			BrkpnLst[lnno].SkipCounter = 0;
			BrkpnLst[lnno].SkipConfig = 0;
			BrkpnLst[lnno].LastAddr = -1;
			printf("Set breakpoint on line %d\n", lnno);
		}
		else
			printf("Breakpoint already added at this line\n");
	}
	else
		printf("Invalid line number %d\n", lnno);
}

void ML_RemBrkptLnNum(int lnno)
{
	echo("ML_RemBrkptLnNum");

	int i;
	if(ML_brkpntVldInvld(lnno))
	{
		if(!BrkpnLst[lnno].LinNum)
		{
			printf ("No breakpoint on this line number %d\n", lnno);
		}

		else
		{
			BrkpnLst[lnno].LinNum = 0;
			BrkpnLst[lnno].SkipCounter = 0;
			BrkpnLst[lnno].SkipConfig = 0;
			BrkpnLst[lnno].LastAddr = -1;
			BrkpnLst[lnno].ptrHead = NULL;
			printf ("Breakpoint removed from line number = %d\n", lnno);
		}
	}
	else
		printf("Invalid line number %d\n", lnno);
}

int ML_dispBreakpoints()
{
	int i, found = 0;

	for (i = 0; i < MEM_SZ; i++)
	{
		if (ML_brkpntVldInvld(i) && BrkpnLst[i].LinNum)
		{
			if (!found)
				printf("Line Number\tSkip Counter\tBreakpoint set\n");

			found = 1;

			printf ("%d\t%d\t", i, BrkpnLst[i].SkipCounter);
			
			ML_BrkpnLstStName * head = BrkpnLst[i].ptrHead;
			for(; head != NULL; head = head->next)
			{
				if (head->next != NULL)
					printf ("%s,", BrkpnStName[head->bstNameIndex]);
				else
					printf ("%s", BrkpnStName[head->bstNameIndex]);
			}

			printf("\n");
		}
	}

	return found;
}

//////////////////////// SKIP COUNTER //////////////////////////////

// 1 if the skip was recorded, 0 if it was refused.  Both outcomes used to
// be a bare printf, so no caller could tell them apart.  The messages end
// in a newline now; without one they ran into the next prompt.

int ML_setSkipBreakpoint(int lnno, int skipcounter)
{
	echo("ML_setSkipBreakpoint");

	if (!ML_brkpntVldInvld(lnno))
	{
		printf("Invalid line number %d\n", lnno);
		return 0;
	}

	if (!BrkpnLst[lnno].LinNum)
	{
		printf("No breakpoint on this line number %d\n", lnno);
		return 0;
	}

	BrkpnLst[lnno].SkipCounter = skipcounter;
	BrkpnLst[lnno].SkipConfig = skipcounter;

	printf("Breakpoint will hit %d line after it has been encountered %d times\n", lnno, skipcounter);

	return 1;
}

int ML_remSkipBreakpoint(int lnno)
{
	echo("ML_remSkipBreakpoint");

	if(!ML_brkpntVldInvld(lnno))
	{
		printf("Invalid line number %d\n", lnno);
		return 0;
	}

	if(!BrkpnLst[lnno].LinNum)
	{
		printf ("No breakpoint on this line number %d\n", lnno);
		return 0;
	}

	BrkpnLst[lnno].SkipCounter = 0;
	BrkpnLst[lnno].SkipConfig = 0;
	printf ("Breakpoint will hit %d line everytime from now on\n", lnno);

	return 1;
}

//////////////////////////// BREAKPOINT SET ////////////////////////////////

int ML_CrtBrkpnStName(char *name)
{
	echo("ML_CrtBrkpnStName");

	int i;

	SizChck("ML_name", strlen(name));

	for(i = 1; i < MEM_SZ; i++)
		if(!strcmp(BrkpnStName[i], name))
			return 0;

	for (i = 1; strcmp(BrkpnStName[i], "\0"); i++);

	strcpy(BrkpnStName[i], name);

	SizChck("ML_BrkpnStName[i]", strlen(BrkpnStName[i]));

	return 1;
}

int ML_AddLnToBrkpnSt(char *name, int lnno)
{
	echo("ML_AddLnToBrkpnSt");

	SizChck("ML_name1", strlen(name));

	int StNmIndex = -1;
	int i;

	if(!ML_brkpntVldInvld(lnno))
	{
		printf ("Line %d is not valid\n", lnno);
		return 0;
	}

	if (!ML_isBrkpntSet(lnno))
	{
		printf ("Line %d is not set as breakpoint\n", lnno);
		return 0;
	}

	for(i = 1; i < MEM_SZ; i++)
	{
		if(!strcmp(BrkpnStName[i], name))
		{
			StNmIndex = i;
			break;
		}
	}

	if (StNmIndex == -1)
	{
		if (ML_CrtBrkpnStName(name))
		{
			printf ("Breakpoint set %s created successfully\n", name);

			for(i = 1; i < MEM_SZ; i++)
			{
				if(!strcmp(BrkpnStName[i], name))
				{
					StNmIndex = i;
					break;
				}
			}
		}
	}

	struct ML_BrkpnLstStName *head = BrkpnLst[lnno].ptrHead;
	struct ML_BrkpnLstStName *temp;
	for (temp = head; temp; temp = temp->next)
	{
		if (temp->bstNameIndex == StNmIndex)
		{
			printf ("Line %d is already part of the breakpoint set %s\n", lnno, name);
			return 0;
		}
	}

	struct ML_BrkpnLstStName *newTemp = (struct ML_BrkpnLstStName *)malloc(sizeof(struct ML_BrkpnLstStName));

	newTemp->bstNameIndex = StNmIndex;
	newTemp->next = head;
	BrkpnLst[lnno].ptrHead = newTemp;

	return 1;
}

int ML_DelLnFrmBrkpnSt(char *name, int lnno)
{
	echo("ML_DelLnFrmBrkpnSt");

	SizChck("ML_name2", strlen(name));

	int StNmIndex = -1;
	int i;

	if (BrkpnLst[lnno].LinNum == 0)
	{
		printf ("Line number %d is not a breakpoint\n", lnno);
		return 0;
	}

	for(i = 1; i < MEM_SZ; i++)
	{
		if(!strcmp(BrkpnStName[i], name))
		{
			StNmIndex = i;
			break;
		}
	}

	if (StNmIndex == -1)
	{
		printf ("Breakpoint set %s doesnt exist\n", name);
		return 0;
	}

	struct ML_BrkpnLstStName *head = BrkpnLst[lnno].ptrHead;
	struct ML_BrkpnLstStName *prev = head;
	struct ML_BrkpnLstStName *temp;

	for(temp = head; temp; prev = temp, temp = temp->next)
	{
		if (temp->bstNameIndex == StNmIndex)
		{
			if (temp == head)
			{
				BrkpnLst[lnno].ptrHead = BrkpnLst[lnno].ptrHead->next;
				free(temp);
				
				return 1;
			}

			prev->next = temp->next;
			free(temp);

			return 1;
		}
	}

	printf ("Line number %d is not part of breakpoint set %s\n", lnno, name);
	return 0;
}

// Unlink one name from the active list and free its node; 0 if it was not
// active.  Deleting a set has to do this too: a set cleared from BrkpnStName
// but still named here matches no line, so ML_setBrkpts arms nothing and
// every breakpoint silently stops firing.
static int ML_dropActiveBrkptSet(const char *set_name)
{
	ML_ActiveBreakpointSets *prev = NULL;
	ML_ActiveBreakpointSets *temp = headActiveBreakpointSets;

	for (; temp; prev = temp, temp = temp->next)
	{
		if (strcmp(temp->name, set_name))
			continue;

		if (prev == NULL)
			headActiveBreakpointSets = temp->next;
		else
			prev->next = temp->next;

		free(temp->name);
		free(temp);

		return 1;
	}

	return 0;
}

int ML_DltBrkpnStName(char *name)
{
	echo("ML_DltBrkpnStName");

	SizChck("ML_name3", strlen(name));

	int i;
	int index;

	for(i = 1; i < MEM_SZ; i++)
	{
		if(!strcmp(BrkpnStName[i], name))
		{
			strcpy(BrkpnStName[i], "\0");

			SizChck("ML_BrkpnStName[i]2", strlen(BrkpnStName[i]));

			index = i;

			break;
		}
	}

	if (i == MEM_SZ)
		return 0;

	// The set is going away; it must not be left in the active list.
	ML_dropActiveBrkptSet(name);

	for(i = 1; i < MEM_SZ; i++)
	{
		if(BrkpnLst[i].LinNum == 1)
		{
			struct ML_BrkpnLstStName *head = BrkpnLst[i].ptrHead;
			struct ML_BrkpnLstStName *temp, *prev = head;

			for(temp = head; temp; prev = temp, temp = temp->next)
			{
				if (temp->bstNameIndex == index)
				{
					if (temp == head)
					{
						BrkpnLst[i].ptrHead = BrkpnLst[i].ptrHead->next;
						free(temp);
				
						break;
					}

					prev->next = temp->next;
					free(temp);

					break;
				}
			}
		}
	}

	return 1;
}

/* One row of "set name <tab> its lines, comma separated, ascending".
   BrkpnLst is indexed by line number, so walking it in order yields the
   lines in order.  Shared by dispStNam and showActiveBrkptSets so the two
   listings cannot drift apart. */
void ML_prntStLines(char *name)
{
	echo("ML_prntStLines");

	SizChck("ML_name", strlen(name));

	int i;
	int first = 1;

	printf("%s\t", name);

	for (i = 1; i < MEM_SZ; i++)
	{
		struct ML_BrkpnLstStName *temp = BrkpnLst[i].ptrHead;

		for (; temp; temp = temp->next)
		{
			if (strcmp(BrkpnStName[temp->bstNameIndex], name))
				continue;

			if (!first)
				putchar(',');

			printf("%d", i);
			first = 0;
			break;
		}
	}

	putchar('\n');
}

void ML_gvBrkpntStNam(char StNam[][MEM_SZ], int *BrkpnStNamCntrLoc)
{
	echo("ML_gvBrkpntStNam");

	int i;
	int BrkpnStNamCntr = 0;

	for (i = 1; i < MEM_SZ; i++)
	{
		SizChck("ML_BrkpnStName[i]", strlen(BrkpnStName[i]));

		if (strcmp(BrkpnStName[i], "\0"))
		{
			strcpy(StNam[BrkpnStNamCntr], BrkpnStName[i]);

			SizChck("ML_StNam[BrkpnStNamCntr]", strlen(StNam[BrkpnStNamCntr]));

			BrkpnStNamCntr++;
		}
	}

	*BrkpnStNamCntrLoc = BrkpnStNamCntr;
}

void ML_Dspl(int LinNum[], char LinNumNam[][MEM_SZ], int *BrkpnStCntrLoc)
{
	echo("ML_Dspl");

	int index;
	int i;
	int j;
	int flag = 0;

	int BrkpnStCntr = 0;

	char StNam[MEM_SZ];

	for (i = 1; i < MEM_SZ; i++)
	{
		SizChck("ML_BrkpnStName[i]4", strlen(BrkpnStName[i]));

		if (strcmp(BrkpnStName[i], "\0"))
		{
			for (j = 1; j < MEM_SZ; j++)
			{
				if (BrkpnLst[j].LinNum != 0)
				{
					struct ML_BrkpnLstStName *temp = BrkpnLst[j].ptrHead;

					while(temp != NULL)
					{
						if(temp->bstNameIndex == i)
						{
							strcpy(LinNumNam[BrkpnStCntr], BrkpnStName[i]);
							LinNum[BrkpnStCntr] = j;

							BrkpnStCntr++;

							flag = 1;

							break;
						}

						temp = temp->next;	
					}
				}
			}

			if (flag == 0)
			{
				strcpy(LinNumNam[BrkpnStCntr], BrkpnStName[i]);

				SizChck("ML_LinNumNam[BrkpnStCntr]", strlen(LinNumNam[BrkpnStCntr]));

				LinNum[BrkpnStCntr] = -1;

				BrkpnStCntr++;
			}

			else
				flag = 0;
		}
	}

	*BrkpnStCntrLoc = BrkpnStCntr;
}

int ML_vrfyBrkpnSt(char *name)
{
	echo("ML_vrfyBrkpnSt");

	SizChck("ML_name", strlen(name));

	int i;

	for(i = 1; i < MEM_SZ; i++)
	{
		SizChck("ML_BrkpnStName[i]", strlen(BrkpnStName[i]));

		if(!strcmp(BrkpnStName[i], name))
			return 1;
	}		
		
	return 0;
}

// Arm one address: remember the byte the INT3 displaces there, then write
// it.  A source line owns several addresses and two of them can sit inside
// the same eight-byte word, so each byte is saved and restored on its own --
// the word is never written back wholesale.  An address already in VAML is
// left alone; arming it twice would record 0xCC as its own original byte.

static int ML_armAddr(long VrtlAddr)
{
	int i;

	for (i = 0; i < VAMLCntr; i++)
		if (VAML[i].VMAddr == VrtlAddr)
			return 1;

	if (VAMLCntr >= MEM_SZ)
	{
		printf("ERROR: Too many breakpoint addresses to mark\n");
		return 0;
	}

	VAML[VAMLCntr].VMAddr = VrtlAddr;

	if (!CL_gvMCCode(&VAML[VAMLCntr].MCCode, VrtlAddr))
		return 0;

	if (!CL_mrkCode(0xCC, VrtlAddr))
		return 0;

	VAMLCntr++;

	return 1;
}

int mrkDebugInstrSt(char *name)
{
	int j, index;

	long VrtlAddr;

	int LinNum[MEM_SZ];
	char LinNumNam[MEM_SZ][MEM_SZ];
	int BrkpnStCntr;

	// Check if any breakpoint in a set is present

	ML_Dspl(LinNum, LinNumNam, &BrkpnStCntr);

	int flag1 = 0;
	int i;

	for(i = 0; i < BrkpnStCntr; i++)
	{	
		if(!strcmp(LinNumNam[i], name) && LinNum[i] != -1)
		{
			flag1 = 1;
			break;
		}
	}

	// Nothing to mark is not a failure, and it is not this function's job
	// to start the target -- every caller of ML_setBrkpts runs it itself.
	// Running here did it a second time, and that second run failed.

	if(flag1 == 0)
		return 1;

	// Retrieve Line Number Mapping

	char SVrtlAddr[MEM_SZ][MEM_SZ];
	int SLinNum[MEM_SZ];
	int LnNmMpCntr;

	ML_gvLinNumMap(SVrtlAddr, SLinNum, &LnNmMpCntr);

	//Checking for the breakpoints of the breakpoint set

	for(i = 1; i < MEM_SZ; i++)
	{
		if(BrkpnLst[i].LinNum == 1)
		{
			struct ML_BrkpnLstStName *temp = BrkpnLst[i].ptrHead;

			while(temp != NULL)
			{
				index = temp->bstNameIndex;

				SizChck("ML_BrkpnStName[index]", strlen(BrkpnStName[index]));

				if (strcmp(BrkpnStName[index], name) == 0)
				{
					// Prepare VMBrkptList

					for (j = 0; j < LnNmMpCntr; j++)
					{
						if (i == SLinNum[j])
						{
							// Get VM Address in hexadecimal  form

							sscanf(SVrtlAddr[j], "%*d%*c%lx", &VrtlAddr);

							// Preparing Machine Code table and Marking Breakpoint

							if (!ML_armAddr(VrtlAddr))
								return 0;
						}
					}

					break;
				}
				temp = temp->next;
			}				
		}
	}

	return 1;
}	

int mrkDebugInstr()
{
	int j;

	long VrtlAddr;
	int index;

	int i, m;
	int flag = 0;

	// Check if any breakpoints have been marked

	for(m = 1; m < MEM_SZ; m++)
	{	
		if(BrkpnLst[m].LinNum == 1)
		{
			flag = 1;
			break;
		}
	}

	// Nothing to mark is not a failure, and it is not this function's job
	// to start the target -- every caller of ML_setBrkpts runs it itself.
	// Running here did it a second time, and that second run failed.

	if(flag == 0)
		return 1;

	// Get Line Number Mappings

	char SVrtlAddr[MEM_SZ][MEM_SZ];
	int SLinNum[MEM_SZ];
	int LnNmMpCntr;

	ML_gvLinNumMap(SVrtlAddr, SLinNum, &LnNmMpCntr);

	// Mark breakpoints in User Program

	for (j = 1; j < MEM_SZ; j++)
	{
		if(BrkpnLst[j].LinNum == 1)
		{
			index = j;
			for (i = 0; i < LnNmMpCntr; i++)
			{
				if (index == SLinNum[i])
				{
					// Get VM Address in hexadecimal  form

					sscanf(SVrtlAddr[i], "%*d%*c%lx", &VrtlAddr);

					SizChck("ML_LnNmMp[i].VrtlAddr3", strlen(SVrtlAddr[i]));

					// Preparing Machine Code table and Marking Breakpoint

					if (!ML_armAddr(VrtlAddr))
						return 0;
				}					
			}
		}
	}

	return 1;
}

// Restart the Target Program

static int ML_getTrgtRspns(void);

#define STEP_MAX 10000

// VAML[i].MCCode holds the byte each breakpoint displaced, so writing it
// back is what takes the breakpoint out.

static int ML_clrBrkpts(void)
{
	int i;

	echo("ML_clrBrkpts");

	for (i = 0; i < VAMLCntr; i++)
		if (!CL_mrkCode(VAML[i].MCCode, VAML[i].VMAddr))
			return 0;

	return 1;
}

// Only valid with the breakpoints lifted: these re-read the original bytes
// from the target, and would save 0xCC as the original otherwise.

static int ML_setBrkpts(void)
{
	echo("ML_setBrkpts");

	// One re-arm cycle, one list.  Clearing here rather than inside the
	// marking functions is what lets several breakpoint sets accumulate:
	// resetting per set left the earlier sets' 0xCC bytes in the target
	// with no saved original byte to put back.

	VAMLCntr = 0;

	if (headActiveBreakpointSets != NULL)
	{
		ML_ActiveBreakpointSets * temp = headActiveBreakpointSets;

		for (; temp; temp = temp->next)
			if (!mrkDebugInstrSt(temp->name))
				return 0;

		return 1;
	}

	return mrkDebugInstr();
}

// The INT3 leaves rip one byte past the breakpoint.  Rewind it once, here,
// so that from this point on rip always names the next instruction to
// execute and every line lookup downstream is a plain comparison.

static int ML_nrmlzPC(void)
{
	long PCRegs;
	int i;

	echo("ML_nrmlzPC");

	if (!CL_gvPCRegs(&PCRegs))
		return 0;

	for (i = 0; i < VAMLCntr; i++)
		if (VAML[i].VMAddr == (PCRegs - 1))
			return CL_rwndPC();

	return 1;
}

// Each run starts from the skip counts the user last set.  SkipCounter is
// consumed as the run proceeds; SkipConfig is what it comes back to.  The
// per-line arrival tracking is dropped too, so a new run does not inherit
// an address from the previous one.  Breakpoints themselves are untouched.

static void ML_rldSkipCntrs(void)
{
	int i;

	for (i = 1; i < MEM_SZ; i++)
	{
		BrkpnLst[i].SkipCounter = BrkpnLst[i].SkipConfig;
		BrkpnLst[i].LastAddr = -1;
	}
}

static int ML_trgtExited(void)
{
	echo("ML_trgtExited");

	printf("Program exited\n");

	ML_rldSkipCntrs();

	ML_stpTrgt();
	ML_closePipe();

	return 1;
}

int ML_strtTrgt(char *ExecPath)
{
	echo("ML_strtTrgt");

	SizChck("ML_ExecPath", strlen(ExecPath));

	ML_rldSkipCntrs();

	// Start the target program

	if (!CL_crtChld(ExecPath))
		return 0;

	if (!ML_setBrkpts())
		return 0;

	// Allow user to run

	if (!CL_runTrgt())
		return 0;

	return ML_getTrgtRspns();
}

static int ML_rsmTrgt()
{
	int rc;

	echo("ML_rsmTrgt");

	// Step off the current instruction with the breakpoints lifted, so a
	// breakpoint we are parked on does not trap again straight away, then
	// put them back and let the target run.  Works from any stop, not just
	// from a breakpoint.

	if (!ML_clrBrkpts())
		return 0;

	rc = CL_stepInstr();

	if (rc == 2)
		return 2;				// Target ran to completion

	if (rc != 1)
		return 0;

	if (!ML_setBrkpts())
		return 0;

	return CL_runTrgt();
}

int ML_contRun()
{
	int rc;

	echo("ML_contRun");

	rc = ML_rsmTrgt();

	if (!rc)
		return 0;

	if (rc == 2)
		return ML_trgtExited();

	return ML_getTrgtRspns();
}

int ML_step()
{
	int StrtLn = -1;
	int CurLn  = -1;
	int Steps  = 0;
	int rc;

	echo("ML_step");

	// Remember the line we are leaving.  -1 means the PC is somewhere the
	// line table does not describe, and then any known line will do.

	ML_gvBrkpntLine(&StrtLn);

	if (!ML_clrBrkpts())
		return 0;

	// Step machine instructions until the source line changes.  One source
	// line is usually several instructions, and one line can own several
	// disjoint address ranges, so this is the only reliable test.

	for (;;)
	{
		rc = CL_stepInstr();

		if (rc == 2)
			return ML_trgtExited();

		if (rc != 1)
			return 0;

		if (ML_gvBrkpntLine(&CurLn) && CurLn != StrtLn)
			break;

		// Code with no line info -- a library call -- would step forever

		if (++Steps >= STEP_MAX)
		{
			CurLn = -1;
			break;
		}
	}

	if (!ML_setBrkpts())
		return 0;

	// A step that LEAVES a breakpointed line executes that line, so it
	// uses up one of the line's skips.  StrtLn is the line we were parked
	// on when the step was issued.

	if (StrtLn > 0 && StrtLn < MEM_SZ
	    && BrkpnLst[StrtLn].LinNum == 1
	    && BrkpnLst[StrtLn].SkipCounter > 0)
		--BrkpnLst[StrtLn].SkipCounter;

	if (CurLn == -1)
		printf("Stepped %d instructions without reaching a new line\n", STEP_MAX);
	else
		printf("Stepped to line %d\n", CurLn);

	return 1;
} 

int ML_programStopdOnBrkpt()		// Check if counter is on on this line then decrease counter and continue running the program
{
	long PCRegs;
	int i;
	int rc;

	// Check counter on this line
	if (!CL_gvPCRegs(&PCRegs))
		return 0;

	char SVrtlAddr[MEM_SZ][MEM_SZ];
	int SLinNum[MEM_SZ];
	int LnNmMpCntr;
	int linNum = -1;
	long VrtlAddr = -1;

	ML_gvLinNumMap(SVrtlAddr, SLinNum, &LnNmMpCntr);

	for (i = 0; i < LnNmMpCntr; i++)
	{
		sscanf(SVrtlAddr[i], "%*d%*c%lx", &VrtlAddr);

		if (VrtlAddr == PCRegs)
		{
			linNum = SLinNum[i];
			break;
		}
	}

	if (linNum == -1)
	{
		printf("Line doesnt exist in code\n");
		return 0;
	}

	if (BrkpnLst[linNum].LinNum == 1)
	{
		// A for/while header, a switch, or a statement split over two
		// physical lines owns several addresses, hit one after another as
		// the line is evaluated.  Only the first of that run is an arrival.

		long Prev = BrkpnLst[linNum].LastAddr;
		int Fresh = (Prev < 0) || (PCRegs <= Prev);

		BrkpnLst[linNum].LastAddr = PCRegs;

		if (!Fresh)
		{
			rc = ML_rsmTrgt();

			if (!rc)
				return 0;

			return rc == 2 ? 3 : 2;
		}

		if (BrkpnLst[linNum].SkipCounter > 0)
		{
			--BrkpnLst[linNum].SkipCounter;

			// If counter is > 0, decrement and resume.  Returning 2
			// tells the wait loop the target is running again and it
			// has to keep waiting for the next stop; 3 means it ran to
			// completion while we stepped off the trap.

			rc = ML_rsmTrgt();

			if (!rc)
				return 0;

			return rc == 2 ? 3 : 2;
		}
	}

	return 1;
}

static int ML_getTrgtRspns(void)
{
	for (;;)
	{
		int resp = CL_waitTrgtRspns();
		int stopd;

		if (resp == 2)
			return ML_trgtExited();

		if (resp != 1)
			return 0;

		// Put rip back onto the breakpoint before anything looks at it.

		if (!ML_nrmlzPC())
			return 0;

		// Stopped at a trap.  If this breakpoint is still being
		// skipped the target was resumed, so wait for the next stop.

		stopd = ML_programStopdOnBrkpt();

		if (stopd == 3)
			return ML_trgtExited();

		if (stopd != 2)
			return stopd;
	}
}

////////////////////////// Activate deactivate breakpoints and sets //////////////////////////

void ML_addActvBrkptSet(char * set_name)
{
	// check if brekpoint set exists
	if (!ML_vrfyBrkpnSt(set_name))
	{
		printf("Breakpoint set %s doesnt exist\n", set_name);
		return;
	}

	// check if already active
	ML_ActiveBreakpointSets * temp = headActiveBreakpointSets;
	for (; temp; temp = temp->next)
	{
		if (!strcmp(temp->name, set_name))
		{
			printf ("Breakpoint set %s is already active\n", set_name);
			return;
		}
	}

	// activate the breakpoint set
	temp = (struct ML_ActiveBreakpointSets *)malloc(sizeof(struct ML_ActiveBreakpointSets));
	temp->name = malloc(strlen(set_name) + 1);
	strcpy(temp->name, set_name);
	temp->next = headActiveBreakpointSets;
	headActiveBreakpointSets = temp;
}

void ML_remActiveBrkptSet(char * set_name)
{
	// check if brekpoint set exists
	if (!ML_vrfyBrkpnSt(set_name))
	{
		printf("Breakpoint set %s doesnt exist\n", set_name);
		return;
	}

	// check if already inactive
	if (!ML_dropActiveBrkptSet(set_name))
		printf ("Breakpoint set %s already inactive\n", set_name);
}

void ML_showActvBrkptSets()
{
	if (headActiveBreakpointSets == NULL)
	{
		printf ("No breakpoint set is active\n");
		return;
	}

	ML_ActiveBreakpointSets * temp = headActiveBreakpointSets;
	for (; temp; temp = temp->next)
	{
		ML_prntStLines(temp->name);
	}
}

void ML_remAllActiveBrekptSets()
{
	ML_ActiveBreakpointSets * temp = headActiveBreakpointSets;
	for (; temp;)
	{
		printf ("Removing %s\n", temp->name);
		ML_ActiveBreakpointSets * t = temp->next;
		free(temp->name);
		free(temp);
		temp = t;
	}

	headActiveBreakpointSets = NULL;
}