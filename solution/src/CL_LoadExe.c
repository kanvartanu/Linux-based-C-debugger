#include "FnProtyp.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

static char SrcFlPth[MEM_SZ];
static FILE *fd;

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

/* Copy a dwarfdump attribute value: skip the spaces that follow the
 * attribute name, then take the rest of the line minus its newline.
 * Column-independent, so a dwarfdump version change cannot shift it. */
static void CpyAttrVal(char Dst[], const char *Src)
{
	size_t n;

	while (*Src == ' ' || *Src == '\t')
		Src++;

	n = strlen(Src);

	while (n && (Src[n - 1] == '\n' || Src[n - 1] == '\r' || Src[n - 1] == ' '))
		n--;

	if (n > MEM_SZ - 1)
		n = MEM_SZ - 1;

	memcpy(Dst, Src, n);
	Dst[n] = '\0';
}

/* --- dwarfdump line helpers -------------------------------------------
 * dwarfdump indents by DWARF nesting depth, so every fixed column offset
 * below was only ever correct at one depth.  Locate fields by name.
 */

/* "< 2><0x0000008b>      DW_TAG_variable" -> 2;  -1 if not a DIE line. */
static int DieDepth(const char *Ln)
{
	int d;

	if (Ln[0] != '<')
		return -1;
	if (sscanf(Ln, "<%d>", &d) != 1)
		return -1;

	return d;
}

/* First char of the tag/attribute name: skip indentation and any
 * "< n><0x...>" DIE prefix. */
static const char *SkpIndnt(const char *Ln)
{
	if (*Ln == '<')
	{
		const char *p = strchr(Ln, '>');

		if (p && p[1] == '<')
			p = strchr(p + 1, '>');
		if (p)
			Ln = p + 1;
	}

	while (*Ln == ' ' || *Ln == '\t')
		Ln++;

	return Ln;
}

/* Non-zero when this line's tag/attribute name is exactly Nam. */
static int IsAttr(const char *Ln, const char *Nam)
{
	const char *p = SkpIndnt(Ln);
	size_t n = strlen(Nam);

	if (strncmp(p, Nam, n))
		return 0;

	return p[n] == ' ' || p[n] == '\t' || p[n] == '\n'
	    || p[n] == '\r' || p[n] == '\0';
}

/* Start of the value that follows the attribute name. */
static const char *AttrVal(const char *Ln)
{
	const char *p = SkpIndnt(Ln);

	while (*p && *p != ' ' && *p != '\t')
		p++;
	while (*p == ' ' || *p == '\t')
		p++;

	return p;
}

/* Copy this line's attribute value into Dst. */
static void CpyAttr(char Dst[], const char *Ln)
{
	CpyAttrVal(Dst, AttrVal(Ln));
}

/* DW_AT_high_pc prints either a plain address or
 * "<offset-from-lowpc> 51 <highpc: 0x0000115c>".  Yield the address. */
static void HighPC(char Dst[], const char *Ln)
{
	const char *p = strstr(Ln, "<highpc:");
	size_t n = 0;

	if (p)
		p += 8;
	else
		p = AttrVal(Ln);

	while (*p == ' ')
		p++;
	while (p[n] && p[n] != '>' && p[n] != ' '
	    && p[n] != '\n' && p[n] != '\r')
		n++;
	if (n > MEM_SZ - 1)
		n = MEM_SZ - 1;

	memcpy(Dst, p, n);
	Dst[n] = '\0';
}

/* DW_AT_decl_file names the path only on an index's first use, and prints
 * the bare index afterwards.  Learn the index that is our source file. */
static int SrcFlIdx = -1;

static int DeclFlIsSrc(const char *Ln)
{
	const char *p = AttrVal(Ln);
	const char *sp = strchr(p, '/');
	long idx = strtol(p, NULL, 0);

	if (sp)
	{
		char Pth[MEM_SZ];

		CpyAttrVal(Pth, sp);
		if (!strcmp(Pth, SrcFlPth))
		{
			SrcFlIdx = (int)idx;
			return 1;
		}

		return 0;
	}

	return SrcFlIdx == -1 || idx == SrcFlIdx;
}

/* Frame/address offset from the DW_OP_* continuation line that follows
 * DW_AT_location.  Returns 1 and sets *Val / *Scope, else 0. */
static int LocFrmOp(const char *Ln, long *Val, int *Scope)
{
	const char *p = strstr(Ln, "DW_OP_fbreg");

	if (p)
	{
		*Scope = 0;
		*Val = strtol(p + 11, NULL, 10) + 16;
		return 1;
	}

	p = strstr(Ln, "DW_OP_addr");
	if (p)
	{
		*Scope = 1;
		*Val = strtol(p + 10, NULL, 0);
		return 1;
	}

	return 0;
}

int CL_gvSrcFlPth(char SrcFlPth_loc[])
{
	echo("CL_gvSrcFlPth");

	const char *SecNam = ".debug_aranges\n";

	SizChck("CL_SecNam1", strlen(SecNam));

	char *LineRd = NULL;
	size_t len = 0;
	ssize_t NumDtRd;

	char strPath[MEM_SZ] = "";
	char strFile[MEM_SZ] = "";
	size_t NumBytes;

	// Open file to read/write Data

	if ((fd = fopen("UsrDwrfData.txt", "r+")) == NULL)
		return err("Cannot open file");

	if (fd == NULL)
		return err("Cannot access fd");

	// Read Data from Dwarf Data file

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
		if (!strcmp(LineRd, SecNam))
			break;

	SizChck("CL_LineRd1", len);

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
	{
		SizChck("CL_LineRd2", len);
	
		NumBytes = strlen(LineRd);

		if (NumBytes > 30 && strncmp(&LineRd[20], "DW_AT_name", 10) == 0)
		{
			CpyAttrVal(strFile, &LineRd[30]);

			SizChck("CL_strFile", strlen(strFile));
		}

		if (NumBytes > 34 && strncmp(&LineRd[20], "DW_AT_comp_dir", 14) == 0)
		{
			CpyAttrVal(strPath, &LineRd[34]);

			SizChck("CL_strPath", strlen(strPath));
		}
		
		if (LineRd[0] == '.')
			break;
	}

	snprintf(SrcFlPth_loc, MEM_SZ, "%s/%s", strPath, strFile);
	strcpy(SrcFlPth, SrcFlPth_loc);

	SizChck("CL_SrcFlPth", strlen(SrcFlPth));
	SizChck("CL_SrcFlPth_loc", strlen(SrcFlPth_loc));

	free(LineRd);

	return 1;
}

int CL_getExec(char ExecPath[])
{
	echo("CL_getExec");

	char Bffr[MEM_SZ];

	// Execute shell command

	snprintf(Bffr, MEM_SZ, "dwarfdump -a %s > UsrDwrfData.txt", ExecPath);

	SizChck("CL_Bffr", strlen(Bffr));

	if (system(Bffr) != 0)
		return err("Cannot execute the command");

	return 1;
}

int CL_gvLineNumMapStrct(LineNumMap lnm[], int *lnmCntloc)
{
	echo("CL_gvLineNumMapStrct");

	int lnmCnt;
	const char *SecNam = ".debug_line";

	SizChck("CL_SecNam2", strlen(SecNam));

	char *LineRd = NULL;
	size_t len = 0;
	ssize_t NumDtRd;

	char str[MEM_SZ];
	size_t NumBytes;

	lnmCnt = 0;

	// Open file to read/write Data

	if (fd == NULL)
		return err("Cannot access fd");

	if (fseek(fd, 0, 0) == -1)
		return 0;

	// Read Data from Dwarf Data file

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
	{
		SizChck("CL_LineRd3", len);

		if (!strncmp(&LineRd[0], SecNam, 11))
			break;
	}

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
	{
		SizChck("CL_LineRd4", len);

		if (LineRd[0] == '0' && LineRd[1] == 'x')
		{
			strncpy(lnm[lnmCnt].VrtlAddr, &LineRd[0], 10);
			sscanf(LineRd, "%*x%*s%d", &lnm[lnmCnt].LinNum);
			lnmCnt++;

			SizChck("CL_lnm[lnmCnt].VrtlAddr", strlen(lnm[lnmCnt].VrtlAddr));
		}

		else if (LineRd[0] == '.')
			break;
	}
	
	*lnmCntloc = lnmCnt;

	return 1;
}

void getLineNum(char VrtlAddr[], int *LinNumloc, LineNumMap lnm[], int lnmCnt)
{	
	echo("getLineNum");

	int LinNum = -1;
	int i;

	for (i = 0; i < lnmCnt; i++)
	{
		SizChck("CL_lnm[i].VrtlAddr", strlen(lnm[i].VrtlAddr));
		SizChck("CL_VrtlAddr", strlen(VrtlAddr));

		if (!strcmp(VrtlAddr, lnm[i].VrtlAddr))
		{
			LinNum = lnm[i].LinNum;
			break;
		}
	}
	
	*LinNumloc = LinNum;
}

int CL_gvFnctnsStrct(Fnctns Func[], int *FuncCntrloc, LineNumMap lnm[], int lnmCnt)
{
	echo("CL_gvFnctnsStrct");

	int FuncCntr;
	const char *SecNam = ".debug_info";

	SizChck("CL_SecNam3", strlen(SecNam));

	char *LineRd = NULL;
	size_t len = 0;
	ssize_t NumDtRd;

	char str[MEM_SZ];
	size_t NumBytes;

	long LnPos = 0;

	FuncCntr = 0;

	// Open file to read/write Data

	if (fd == NULL)
		return err("Cannot access fd");

	if (fseek(fd, 0, 0) == -1)
		return 0;

	// Read Data from Dwarf Data file

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
	{
		SizChck("CL_LineRd5", len);

		if (!strncmp(&LineRd[0], SecNam, 11))
			break;
	}

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
	{
		SizChck("CL_LineRd6", len);

		if (IsAttr(LineRd, "DW_TAG_subprogram"))
		{
			for (;;)
			{
				LnPos = ftell(fd);
				getline(&LineRd, &len, fd);

				SizChck("CL_LineRd7", len);

								if (IsAttr(LineRd, "DW_AT_name"))
				{
					CpyAttr(Func[FuncCntr].FnNam, LineRd);

					SizChck("CL_Func[FuncCntr].FnNam", strlen(Func[FuncCntr].FnNam));
				}

								else if (IsAttr(LineRd, "DW_AT_decl_file"))
				{
					if (!DeclFlIsSrc(LineRd))
					{
						FuncCntr--;
						break;
					}
				}

								else if (IsAttr(LineRd, "DW_AT_decl_line"))
				{
					CpyAttr(str, LineRd);

					SizChck("CL_str2", strlen(str));

					sscanf(str, "%x", &Func[FuncCntr].FnDeclLine);
				}

								else if (IsAttr(LineRd, "DW_AT_low_pc"))
				{
					char StrtPC[MEM_SZ];
					int LinNum;

					CpyAttr(StrtPC, LineRd);

					getLineNum(StrtPC, &LinNum, lnm, lnmCnt);

					Func[FuncCntr].FnStrtPC = LinNum;
				}

								else if (IsAttr(LineRd, "DW_AT_high_pc"))
				{
					char EndPC[MEM_SZ];
					int LinNum;

					HighPC(EndPC, LineRd);

					SizChck("CL_EndPC", strlen(EndPC));

					getLineNum(EndPC, &LinNum, lnm, lnmCnt);

					Func[FuncCntr].FnEndPC = LinNum;
				}

				else if (LineRd[0] == '<')
				{
					fseek(fd, LnPos, SEEK_SET);
					break;
				}
			}

			FuncCntr++;
		}

		else if (LineRd[0] == '.')
			break;
	}

	*FuncCntrloc = FuncCntr;

	return 1;
}

int fndType(char HexType[], char TypeName[], int *TypeSzloc, FILE *fd)
{
	echo("fndType");

	int TypeSz = 0;
	const char *SecNam = ".debug_info";

	SizChck("CL_SecNam4", strlen(SecNam));

	char *LineRd = NULL;
	size_t len = 0;
	ssize_t NumDtRd;

	char str[MEM_SZ];
	size_t NumBytes;

	if (fd == NULL)
		return err("Cannot access fd");

	if (fseek(fd, 0, 0) == -1)
		return 0;

	// Read Data from Dwarf Data file

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
	{
		SizChck("CL_LineRd8", len);

		if (!strncmp(&LineRd[0], SecNam, 11))
			break;
	}

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
	{
		SizChck("CL_LineRd9", len);

		if (!strncmp(&LineRd[4], HexType, 12))
		{
			for (;;)
			{
				getline(&LineRd, &len, fd);
			
				SizChck("CL_LineRd10", len);

				if (strlen(LineRd) == 1)
					break;

								if (IsAttr(LineRd, "DW_AT_byte_size"))
					sscanf(AttrVal(LineRd), "%x", &TypeSz);

				else if (IsAttr(LineRd, "DW_AT_name"))
				{
					CpyAttr(TypeName, LineRd);

					SizChck("CL_TypeName", strlen(TypeName));
				}

				else if (LineRd[0] == '<')
					break;
			}
		}
	}	
	
	*TypeSzloc = TypeSz;

	return 1;
}

void fndFnScope(unsigned int VarDeclLine, Fnctns Func[], int FuncCntr, char VarFnNam[])
{
	echo("fndFnScope");

	int i;

	for (i = 0; i < FuncCntr; i++)
	{
		if ((VarDeclLine >= (Func[i].FnStrtPC - 1) && VarDeclLine <= (Func[i].FnEndPC - 2)) || VarDeclLine == Func[i].FnDeclLine)
		{
			strcpy(VarFnNam, Func[i].FnNam);

			SizChck("CL_VarFnNam", strlen(VarFnNam));
			SizChck("CL_Func[i].FnNam", strlen(Func[i].FnNam));

			break;
		}
	}
}

int CL_gvVrblsStrct(Vrbls Var[], int *VarCntr12, Fnctns Func[], int FuncCntr)
{
	echo("CL_gvVrblsStrct");

	int VarCntr;
	const char *SecNam = ".debug_info";

	SizChck("CL_SecNam5", strlen(SecNam));

	char *LineRd = NULL;
	size_t len = 0;
	ssize_t NumDtRd = 0;

	char str[MEM_SZ];
	size_t NumBytes;

	long LnPos = 0;

	VarCntr = 0;

	// Open file to read/write Data

	if (fd == NULL)
		return err("Cannot access fd");

	if (fseek(fd, 0, 0) == -1)
		return 0;

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
	{
		SizChck("CL_LineRd11", len);

		if (!strncmp(&LineRd[0], SecNam, 11))
			break;
	}

	while ((NumDtRd = getline(&LineRd, &len, fd)) != EOF)
	{
// Read Data from Dwarf Data file - LOCAL VARIBALES / FORMAL PARAMETERS

		SizChck("CL_LineRd12", len);

		if (DieDepth(LineRd) >= 2
		 && (IsAttr(LineRd, "DW_TAG_variable")
		  || IsAttr(LineRd, "DW_TAG_formal_parameter")))
		{
			Var[VarCntr].VarNam[0] = '\0';

			for (;;)
			{
				LnPos = ftell(fd);
				NumDtRd = getline(&LineRd, &len, fd);

				SizChck("CL_LineRd13", len);

								if (IsAttr(LineRd, "DW_AT_name"))
				{
					CpyAttr(Var[VarCntr].VarNam, LineRd);

					SizChck("CL_Var[VarCntr].VarNam1", strlen(Var[VarCntr].VarNam));
				}

								else if (IsAttr(LineRd, "DW_AT_decl_file"))
				{
					if (!DeclFlIsSrc(LineRd))
					{
						VarCntr--;
						break;
					}
				}

								else if (IsAttr(LineRd, "DW_AT_decl_line"))
				{
					CpyAttr(str, LineRd);

					SizChck("CL_str4", strlen(str));

					sscanf(str, "%x", &Var[VarCntr].VarDeclLine);

					fndFnScope(Var[VarCntr].VarDeclLine, Func, FuncCntr, Var[VarCntr].VarFnNam);
				}

								else if (IsAttr(LineRd, "DW_AT_location"))
				{
					/* The offset lives on the DW_OP_* line that
					 * follows, not in the attribute value. */
					long OpPos = ftell(fd);

					Var[VarCntr].VarScope = 0;
					Var[VarCntr].VarVMVal = 0;

					if (getline(&LineRd, &len, fd) != EOF)
					{
						if (!LocFrmOp(LineRd,
						              &Var[VarCntr].VarVMVal,
						              &Var[VarCntr].VarScope))
							fseek(fd, OpPos, SEEK_SET);
					}
				}

								else if (IsAttr(LineRd, "DW_AT_type"))
				{
					long FlPos = 0;

					CpyAttr(str, LineRd);

					SizChck("CL_str6", strlen(str));

					FlPos = ftell(fd);
					if (fndType(str, Var[VarCntr].VarType, &Var[VarCntr].VarTypeSz, fd) == 0)
						err("Cannot get Variable Type and Varibale Size");

					fseek(fd, FlPos, SEEK_SET);
				}

				else if (LineRd[0] == '<')
				{
					fseek(fd, LnPos, SEEK_SET);
					break;
				}
			}

			/* A prototype's parameters (printf's, say) are nameless
			 * and carry no DW_AT_decl_file for the source filter to
			 * reject, so drop them here instead. */
			if (Var[VarCntr].VarNam[0] == '\0')
				continue;

			VarCntr++;
		}

// Read Data from Dwarf Data file - GLOBAL VARIABLES
		
		else if (DieDepth(LineRd) == 1 && IsAttr(LineRd, "DW_TAG_variable"))
		{
			for (;;)
			{
				LnPos = ftell(fd);
				NumDtRd = getline(&LineRd, &len, fd);

				SizChck("CL_LineRd14", len);
		
				if (strlen(LineRd) == 1)
					break;

								else if (IsAttr(LineRd, "DW_AT_name"))
				{
					CpyAttr(Var[VarCntr].VarNam, LineRd);

					SizChck("CL_Var[VarCntr].VarNam2", strlen(Var[VarCntr].VarNam));
				}

								else if (IsAttr(LineRd, "DW_AT_decl_file"))
				{
					if (!DeclFlIsSrc(LineRd))
					{
						VarCntr--;
						break;
					}
				}

								else if (IsAttr(LineRd, "DW_AT_decl_line"))
				{
					CpyAttr(str, LineRd);

					SizChck("CL_str8", strlen(str));

					sscanf(str, "%x", &Var[VarCntr].VarDeclLine);
				}

								else if (IsAttr(LineRd, "DW_AT_location"))
				{
					long OpPos = ftell(fd);

					Var[VarCntr].VarScope = 1;
					Var[VarCntr].VarVMVal = 0;

					if (getline(&LineRd, &len, fd) != EOF)
					{
						if (!LocFrmOp(LineRd,
						              &Var[VarCntr].VarVMVal,
						              &Var[VarCntr].VarScope))
							fseek(fd, OpPos, SEEK_SET);
					}
				}

								else if (IsAttr(LineRd, "DW_AT_type"))
				{
					long FlPos = 0;

					CpyAttr(str, LineRd);

					SizChck("CL_str10", strlen(str));

					FlPos = ftell(fd);
					if (fndType(str, Var[VarCntr].VarType, &Var[VarCntr].VarTypeSz, fd) == 0)
						err("Cannot get Variable Type and Varibale Size");

					fseek(fd, FlPos, SEEK_SET);
				}

				else if (LineRd[0] == '<')
				{
					fseek(fd, LnPos, SEEK_SET);
					break;
				}
			}

			VarCntr++;
		}
			
		else if (LineRd[0] == '.' && !strcmp(LineRd, SecNam))
			break;
	}

	*VarCntr12 = VarCntr;

	return 1;
}
