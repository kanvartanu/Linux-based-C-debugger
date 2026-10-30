#include "FnProtyp.h"

#include <errno.h>
#include <stdio.h>
#include <sys/types.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>
#include <sys/ptrace.h>
#include <sys/user.h>
#include <string.h>
#include <sys/time.h>

static pid_t pid;						// pid - Process ID
	
static int pin[2];						// pin - Child Read Pipe
static int pout[2];						// pout - Child Write Pipe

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

static void child(char *ExecPath, int pin[], int pout[])
{
	if (dup2(pin[0], 0) != 0)
	{
		err("dup2(pipe[in], stdin)");
		exit(1);
	}

	if (dup2(pout[1], 1) != 1)
	{
		err("dup2(pipe[out], stdout)");
		exit(1);
	}

	if (close(pin[0]) == -1)
		err("Cannot close pin[0]");
	if (close(pin[1]) == -1)
		err("Cannot close pin[1]");
	if (close(pout[0]) == -1)
		err("Cannot close pout[0]");
	if (close(pout[1]) == -1)
		err("Cannot close pout[1]");

	if (ptrace(PTRACE_TRACEME, 0, NULL, NULL) < 0)
	{
		err("Error in using TRCAEME");
		exit(1);
	}

	char *const args[] = { ExecPath, NULL };

	execve(ExecPath, args, NULL);

	err("Child process end");

	exit(1);
}

int CL_IPSend(char *Msg)
{
	echo("CL_IPSend");

	int n;
	fd_set WrtFd;
	struct timeval TV;

	FD_ZERO(&WrtFd);
	FD_SET(pin[1], &WrtFd);

	TV.tv_sec = 0;
	TV.tv_usec = 0;
	
	if (select(pin[1] + 1, NULL, &WrtFd, NULL, &TV) <= 0)
		return 0;

	n = strlen(Msg);

	SizChck("CL_Msg", strlen(Msg));

	return (write(pin[1], Msg, n) == n);
}

int CL_OPRecv(char *Msg)
{
	echo("CL_OPRecv");

	int n;
	fd_set RdFd;
	struct timeval TV;

	FD_ZERO(&RdFd);
	FD_SET(pout[0], &RdFd);

	TV.tv_sec = 0;
	TV.tv_usec = 0;

	if (select(pout[0] + 1, &RdFd, NULL, NULL, &TV) <= 0)
		return 0;

	n = read(pout[0], Msg, MEM_SZ);
	if (n < 0)
		return 0;

	Msg[n] = 0;

	SizChck("CL_Msg", strlen(Msg));

	return 1;
}

/* --- Load base --------------------------------------------------------
 *
 * Addresses in the debug info are offsets from the start of the program
 * image.  A non-PIE (ET_EXEC) is always mapped at the address it was
 * linked for, so those offsets are already real addresses and the base
 * is zero.  A PIE (ET_DYN, the gcc default) is linked at 0 and the
 * kernel maps it wherever it likes, so the run-time base has to be
 * added to every debug-info address before it names real memory, and
 * subtracted from every register value before it can be compared
 * against the debug info.
 */

static long LoadBase;

// Is the target a PIE?  1 for ET_DYN, 0 for ET_EXEC, -1 on error

static int IsPIE(char *ExecPath)
{
	unsigned char EHdr[18];
	FILE *fd;
	size_t n;

	if ((fd = fopen(ExecPath, "rb")) == NULL)
		return -1;

	n = fread(EHdr, 1, sizeof(EHdr), fd);

	fclose(fd);

	if (n != sizeof(EHdr))
		return -1;

	if (EHdr[0] != 0x7f || EHdr[1] != 'E' || EHdr[2] != 'L' || EHdr[3] != 'F')
		return -1;

	return (EHdr[16] | (EHdr[17] << 8)) == 3;		// e_type == ET_DYN
}

// Read the base the child was actually mapped at.  Must be called while
// the child is stopped at its exec trap, before it runs any code.

static int CL_gvLoadBase(char *ExecPath)
{
	char MapsPth[MEM_SZ];
	char *RlPth;
	char *LineRd = NULL;
	size_t len = 0;
	FILE *fd;
	int Pie;

	LoadBase = 0;

	if ((Pie = IsPIE(ExecPath)) == -1)
		return err("Cannot read the ELF header of the target");

	if (!Pie)
		return 1;					// Linked where it loads

	if ((RlPth = realpath(ExecPath, NULL)) == NULL)
		return err("Cannot resolve the target path");

	snprintf(MapsPth, MEM_SZ, "/proc/%d/maps", pid);

	if ((fd = fopen(MapsPth, "r")) == NULL)
	{
		free(RlPth);
		return err("Cannot open the memory map of the target");
	}

	while (getline(&LineRd, &len, fd) != -1)
	{
		char *Pth = strchr(LineRd, '/');

		if (Pth == NULL)
			continue;

		Pth[strcspn(Pth, "\n")] = 0;

		if (!strcmp(Pth, RlPth))
		{
			LoadBase = (long)strtoul(LineRd, NULL, 16);
			break;
		}
	}

	free(LineRd);
	free(RlPth);
	fclose(fd);

	if (!LoadBase)
		return err("Cannot find the target in its own memory map");

	return 1;
}

int CL_crtChld(char *ExecPath)
{
	echo("CL_crtChld");

	SizChck("CL_ExecPath", strlen(ExecPath));

	int status;

	if (pipe(pin) == -1)
		return err("Pipe couldn't be created");

	if (pipe(pout) == -1)
		return err("Pipe couldn't be created");

	pid = fork();

	if (pid == -1)
	{
		pid = 0;
		return err("Failed to Create a Child Process");
	}

	if (pid == 0)						// Child
		child(ExecPath, pin, pout);

	if (wait(&status) == -1)
		return err("No signal received");

	if (!CL_gvLoadBase(ExecPath))
		return 0;

	if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
		return err("Failed to ignore pipe signal");

	return 1;
}

// PEEKTEXT reads eight bytes, but a breakpoint only displaces one, and the
// other seven may already carry another breakpoint's 0xCC.  Hand back just
// the byte that lives at VMAddr.

int CL_gvMCCode(long *MCCodeloc, long VMAddr)
{
	echo("CL_gvMCCode");

	long MCCode;
	errno = 0;
	if ((MCCode = ptrace(PTRACE_PEEKTEXT, pid, (void *)(VMAddr + LoadBase), NULL)) == -1)
	{
		if (errno)
			return err("Cannot get data at the VM Address specified");
	}
	*MCCodeloc = MCCode & 0xFF;

	return 1;
}

void CL_stpTrgt()
{
	echo("CL_stpTrgt");

	if (pid)
	{
		kill(pid, SIGKILL);
		pid = 0;
	}
}

int CL_runTrgt()
{
	echo("CL_runTrgt");

	if (ptrace(PTRACE_CONT, pid, 0, NULL) == -1)
		return err("Not able to notify child process to continue");

	return 1;
}

int CL_stepInstr()
{
	echo("CL_stepInstr");

	int status = 0;

	if (ptrace(PTRACE_SINGLESTEP, pid, NULL, NULL) == -1)
		return err("Cannot singlestep the target");

	if (waitpid(pid, &status, 0) == -1)
		return err("Lost contact with the target");

	if (WIFEXITED(status) || WIFSIGNALED(status))
		return 2;				// Target is gone

	return 1;
}

int CL_rwndPC()
{
	echo("CL_rwndPC");

	struct user_regs_struct regs;

	if (ptrace(PTRACE_GETREGS, pid, NULL, &regs) == -1)
		return 0;

	regs.rip = regs.rip - 1;

	if (ptrace(PTRACE_SETREGS, pid, NULL, &regs) == -1)
		return 0;

	return 1;
}

int CL_waitTrgtRspns()
{
	echo("CL_waitTrgtRspns");

	int status = 0;

	for (;;)
	{
		if (waitpid(pid, &status, 0) == -1)
			return err("Lost contact with the target");

		if (WIFEXITED(status) || WIFSIGNALED(status))
			return 2;

		if (!WIFSTOPPED(status))
			return 0;

		if (WSTOPSIG(status) == SIGTRAP)
			return 1;

		// Some other signal: hand it to the target and keep waiting

		if (ptrace(PTRACE_CONT, pid, 0, (void *)(long)WSTOPSIG(status)) == -1)
			return err("Not able to notify child process to continue");
	}
}

int CL_closePipe()
{
	echo("CL_closePipe");

	if (close(pin[0]) == -1)
		return 0;

	if (close(pin[1]) == -1)
		return 0;

	if (close(pout[0]) == -1)
		return 0;

	if (close(pout[1]) == -1)
		return 0;

	return 1;
}

// POKEDATA writes eight bytes, so putting a saved word back would also undo
// any breakpoint sitting in the following seven -- lines inside a loop
// routinely land that close together.  Read what is live, change only the
// byte at VMAddr, and leave the rest of the word exactly as it was.

int CL_mrkCode(long Code, long VMAddr)
{
	echo("CL_mrkCode");

	long Live;

	errno = 0;
	Live = ptrace(PTRACE_PEEKTEXT, pid, (void *)(VMAddr + LoadBase), NULL);

	if (Live == -1 && errno)
		return err("Cannot get data at the VM Address specified");

	Live = (Live & ~0xFFL) | (Code & 0xFF);

	if (ptrace(PTRACE_POKEDATA, pid, (void *)(VMAddr + LoadBase), (void *)Live) == -1)
		return err("Cannot put breakpoint at the line");

	return 1;
}

int CL_gvPCRegs(long *PCRegsloc)
{
	echo("CL_gvPCRegs");

	long PCRegs;
	struct user_regs_struct regs;

	if (ptrace (PTRACE_GETREGS, pid, NULL, &regs) == -1)
		return 0;

	PCRegs = regs.rip - LoadBase;

	*PCRegsloc = PCRegs;
	return 1;
}

int CL_gvBPRegs(long *BPRegsloc)
{
	echo("CL_gvBPRegs");

	struct user_regs_struct regs;
	long BPRegs;

	if (ptrace(PTRACE_GETREGS, pid, NULL, &regs) == -1)
		return 0;

	BPRegs = regs.rbp;

	*BPRegsloc = BPRegs;

	return 1;
}

int CL_gvRegsStrct(RegsStrct RS[], int *RSCntrloc)
{
	echo("CL_gvRegsStrct");

	int RSCntr = *RSCntrloc;
	RSCntr = 0;

	struct user_regs_struct regs;

	if (ptrace(PTRACE_GETREGS, pid, NULL, &regs) == -1)
		return 0;

	strcpy(RS[RSCntr].RegsNam, "rbp");
	sprintf(RS[RSCntr].RegsVal, "0x%llx", regs.rbp);

	SizChck("CL_RS[RSCntr].RegsNam", strlen(RS[RSCntr].RegsNam));

	RSCntr++;

	strcpy(RS[RSCntr].RegsNam, "rax");
	sprintf(RS[RSCntr].RegsVal, "0x%llx", regs.rax);

	SizChck("CL_RS[RSCntr].RegsNam", strlen(RS[RSCntr].RegsNam));

	RSCntr++;

	strcpy(RS[RSCntr].RegsNam, "rbx");
	sprintf(RS[RSCntr].RegsVal, "0x%llx", regs.rbx);

	SizChck("CL_RS[RSCntr].RegsNam", strlen(RS[RSCntr].RegsNam));

	RSCntr++;

	strcpy(RS[RSCntr].RegsNam, "rcx");
	sprintf(RS[RSCntr].RegsVal, "0x%llx", regs.rcx);

	SizChck("CL_RS[RSCntr].RegsNam", strlen(RS[RSCntr].RegsNam));

	RSCntr++;

	strcpy(RS[RSCntr].RegsNam, "rdx");
	sprintf(RS[RSCntr].RegsVal, "0x%llx", regs.rdx);

	SizChck("CL_RS[RSCntr].RegsNam", strlen(RS[RSCntr].RegsNam));

	RSCntr++;

	strcpy(RS[RSCntr].RegsNam, "rip");
	sprintf(RS[RSCntr].RegsVal, "0x%llx", regs.rip);

	SizChck("CL_RS[RSCntr].RegsNam", strlen(RS[RSCntr].RegsNam));

	RSCntr++;

	strcpy(RS[RSCntr].RegsNam, "ds");
	sprintf(RS[RSCntr].RegsVal, "0x%llx", regs.ds);

	SizChck("CL_RS[RSCntr].RegsNam", strlen(RS[RSCntr].RegsNam));

	RSCntr++;

	strcpy(RS[RSCntr].RegsNam, "es");
	sprintf(RS[RSCntr].RegsVal, "0x%llx", regs.es);

	SizChck("CL_RS[RSCntr].RegsNam", strlen(RS[RSCntr].RegsNam));

	RSCntr++;

	strcpy(RS[RSCntr].RegsNam, "rsp");
	sprintf(RS[RSCntr].RegsVal, "0x%llx", regs.rsp);

	SizChck("CL_RS[RSCntr].RegsNam", strlen(RS[RSCntr].RegsNam));

	RSCntr++;

	*RSCntrloc = RSCntr;
	return 1;
}

int CL_getBPVMAddr(long *BPRegsloc, long *RtrnAddrloc)
{	
	echo("CL_getBPVMAddr");

	long BPRegs = *BPRegsloc;
	long RtrnAddr;

	errno = 0;
	if((RtrnAddr = ptrace(PTRACE_PEEKDATA, pid, (void *) (BPRegs + 8), NULL)) == -1)
	{
		if (errno != 0)
			return err("Cannot retrieve information from memory");
	}

	errno = 0;
	if ((BPRegs = ptrace(PTRACE_PEEKDATA, pid, (void *) BPRegs, NULL)) == -1)
	{
		if (errno != 0)
			return err("Cannot retrieve information from memory");
	}

	RtrnAddr -= LoadBase;


	*BPRegsloc = BPRegs;
	*RtrnAddrloc = RtrnAddr;

	return 1;
}

int CL_gvVarVal(long BPRegs, long *VarValloc)
{
	echo("CL_gvVarVal");

	long VarVal = *VarValloc;
	errno = 0;

	if ((VarVal = ptrace(PTRACE_PEEKDATA, pid, (void *) BPRegs, NULL)) == -1)
	{
		if (errno != 0)
			return err("Not able to retrieve the variable value");
	}

	*VarValloc = VarVal;

	return 1;
}

int CL_gvAssemCode(char MCCode[][MEM_SZ], int *MCCodeCntrLoc, char *ExecPath, unsigned StrtVrtlAddr, unsigned EndVrtlAddr)
{
	echo("CL_gvAssemCode");

	int MCCodeCntr = *MCCodeCntrLoc;
	MCCodeCntr = 0;
	
	static FILE *fd;

	char Bffr[MEM_SZ];

	// Execute shell command

	sprintf(Bffr, "objdump -d %s > MCCode.txt", ExecPath);
	if (system(Bffr))
		return 0;

	SizChck("CL_Bffr1", strlen(Bffr));

	// Open file to read/write Data

	char *FlLin = NULL;
	size_t FlLinSz = MEM_SZ;
	char VrtlAddrChar[MEM_SZ] = "";
	int NumBytes = 6;
	unsigned VrtlAddrint;

	if ((fd = fopen("MCCode.txt", "r+")) == NULL)
		return 0;

	while(getline(&FlLin, &FlLinSz, fd) != EOF)
	{
		SizChck("CL_FlLin", FlLinSz);

		strncpy(VrtlAddrChar, &FlLin[2], NumBytes);
		VrtlAddrChar[NumBytes] = '\0';

		SizChck("CL_VrtlAddrChar", strlen(VrtlAddrChar));

		sscanf(VrtlAddrChar, "%x", &VrtlAddrint);

		if (VrtlAddrint >= StrtVrtlAddr && VrtlAddrint <= EndVrtlAddr)
		{
			strcpy(MCCode[MCCodeCntr], FlLin);

			SizChck("CL_MCCode[MCCodeCntr]", strlen(MCCode[MCCodeCntr]));

			MCCodeCntr++;
		}
	}

	*MCCodeCntrLoc = MCCodeCntr;

	return 1;
}
