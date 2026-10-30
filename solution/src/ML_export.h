#ifndef ML_EXPORT_H
#define ML_EXPORT_H

#define MEM_SZ 128
#define chck 0
#define siz 0
#define errPrnt 1

void ML_InitBrkpnLst();
int ML_brkpntVldInvld(int Lnn);
int ML_isBrkpntSet(int Lnn);
void ML_AddBrkptLnNum(int lnno);
void ML_RemBrkptLnNum(int lnno);
int ML_dispBreakpoints();
int ML_setSkipBreakpoint(int lnno, int skipcounter);
int ML_remSkipBreakpoint(int lnno);
int ML_CrtBrkpnStName(char *name);
int ML_AddLnToBrkpnSt(char *name, int lnno);
int ML_DelLnFrmBrkpnSt(char *name, int lnno);
int ML_DltBrkpnStName(char *name);
void ML_Dspl(int LinNum[], char LinNumNam[][MEM_SZ], int *BrkpnStCntrLoc);
int ML_vrfyBrkpnSt(char *name);
int ML_strtTrgt(char *ExecPath);
int ML_contRun();
int ML_step();
int ML_programStopdOnBrkpt();
int mrkDebugInstr();
int mrkDebugInstrSt(char *name);
void ML_addActvBrkptSet(char *set_name);
void ML_remActiveBrkptSet(char *set_name);
void ML_showActvBrkptSets();
void ML_remAllActiveBrekptSets();

int ML_closePipe();
void ML_gvBrkpntStNam(char StNam[][MEM_SZ], int *BrkpnStNamCntrLoc);
void ML_prntStLines(char *name);
int ML_gvExePath(char ExePath[]);
int ML_setExePath(char ExePath[]);
void ML_gvSymblTbl(char VarNam[][MEM_SZ], unsigned int VarDeclLine[], int VarScope[], long VarVMVal[], char VarType[][MEM_SZ], int VarTypeSz[], char VarFnNam[][MEM_SZ], int *VarCntrloc);
int ML_initSymblTbl();
void ML_gvLinNumMap(char VrtlAddr[][MEM_SZ], int LinNum[], int *LnNmMpCntrloc);
int ML_initLinNumMap();
void ML_gvFuncTbl(unsigned int FnDeclLine[], char FnNam[][MEM_SZ], int FnStrtPC[], int FnEndPC[], int *FuncCntrloc);
int ML_initFuncTbl();
int ML_IPSend(char *Msg);

void ML_stpTrgt();
int ML_gvBrkpntLine(int *LinNumloc);
int ML_gvRegsStrct(char RegsNam[][MEM_SZ], char RegsVal[][MEM_SZ], int *RSCntrloc);
int ML_gvStckTrc(char StckTrc[MEM_SZ][MEM_SZ], int *StckTrcCntrloc);
int ML_gvAssemCode(char MCCode[][MEM_SZ], int *MCCodeCntrLoc);

void ML_addWtchLst(char Var[]);
void ML_delWtchLst(char Var[]);
void ML_watchVar(char Var[], char WtchVal[]);
void ML_gvWtchList(char WtchVarNam[][MEM_SZ], char WtchVarVal[][MEM_SZ], int *WtchVarCntrloc);
int ML_mkWatch(char WtchVarNam[][MEM_SZ], char WtchVarVal[][MEM_SZ], int *WLSCntrloc);

#endif /* ML_EXPORT_H */
