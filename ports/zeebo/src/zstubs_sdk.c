/* Zero stubs for SDK calls the resident does not carry (the SH-4's Sofdec decoder, its 64-bit helpers, the interrupt mask):
 * the movie player (EVENT) calls them, and no movie plays on the Zeebo yet. */
long long MPV_Create(void) { return 0; }
long long MPV_DecodeFrm(void) { return 0; }
long long MPV_DecodePicAtr(void) { return 0; }
long long MPV_Destroy(void) { return 0; }
long long MPV_Finish(void) { return 0; }
long long MPV_GetBitRate(void) { return 0; }
long long MPV_GetDctCnt(void) { return 0; }
long long MPV_GetLinkFlg(void) { return 0; }
long long MPV_GetPicAtr(void) { return 0; }
long long MPV_Init(void) { return 0; }
long long MPV_SetCond(void) { return 0; }
long long MPV_SetErrFunc(void) { return 0; }
long long MPV_SkipFrm(void) { return 0; }
long long mwPlySh4CpyMem(void) { return 0; }
long long mwYuvCombLct(void) { return 0; }
long long UTY_Div64u(void) { return 0; }
long long UTY_Dmuls(void) { return 0; }
long long UTY_Dmulu(void) { return 0; }
void syIntEnableInt(unsigned level) { (void)level; }
