# Censo de símbolos do residente (1ST_READ) para ARM

Gerado por `tools/zeebo/link_census.py` sobre os objetos de `arm_census.py` (`nm`, sem link). Fontes: os `.c` de
`config/1st_read/splits.txt` mais `ports/zeebo/src`.

849 fontes `.c` (770 com objeto, 93 sem: falham ou foram substituídas), 46 fontes que não são `.c` (`.src`).
**261 nomes sem definição.**

| grupo | nomes |
|---|---:|
| Ninja (asm de desenho/luz) | 92 |
| jogo (asm .src e dados do tree) | 60 |
| SDK sistema/som/video | 52 |
| libgcc (soft-float) | 26 |
| linker script | 22 |
| libc/libm | 5 |
| Kamui | 4 |

## Ninja (asm de desenho/luz)

`njCalcLine3D`, `njCalcLine3DClip`, `njCalcPoint3DLine`, `njCnkEasyMultiPolygon`, `njCnkEasyMultiPolygonClip`, `njCnkEasyMultiTexture`, `njCnkEasyMultiTextureClip`, `njCnkEasyMultiVertexVN`, `njCnkEasyMultiVertexVND8`, `njCnkEasyMultiVertexVND8DepthQueue`, `njCnkEasyMultiVertexVNDepthQueue`, `njCnkEasyMultiVertexVNNF`, `njCnkEasyMultiVertexVNNFDepthQueue`, `njCnkEasyPolygon`, `njCnkEasyPolygonClip`, `njCnkEasyTexture`, `njCnkEasyTextureClip`, `njCnkEasyVertexSHV`, `njCnkEasyVertexSHVN`, `njCnkEasyVertexV`, `njCnkEasyVertexV1`, `njCnkEasyVertexVD8`, `njCnkEasyVertexVI`, `njCnkEasyVertexVN`, `njCnkEasyVertexVN1`, `njCnkEasyVertexVND8`, `njCnkEasyVertexVNNF`, `njCnkEasyVertexVNX`, `njCnkEasyVertexVNX1`, `njCnkModVertex`, `njCnkModelClip`, `njCnkSetAmbient`, `njCnkSimpleMultiPolygon`, `njCnkSimpleMultiPolygonEnv`, `njCnkSimpleMultiTexture`, `njCnkSimpleMultiTextureEnv`, `njCnkSimpleMultiVertexVN`, `njCnkSimpleMultiVertexVND8`, `njCnkSimpleMultiVertexVND8DepthQueue`, `njCnkSimpleMultiVertexVNDepthQueue`, `njCnkSimpleMultiVertexVNNF`, `njCnkSimpleMultiVertexVNNFDepthQueue`, `njCnkSimplePolygon`, `njCnkSimplePolygonClip`, `njCnkSimplePolygonDb`, `njCnkSimplePolygonDbClip`, `njCnkSimplePolygonEnv`, `njCnkSimplePolygonEnvClip`, `njCnkSimplePolygonEnvDb`, `njCnkSimplePolygonEnvDbClip`, `njCnkSimpleTexture`, `njCnkSimpleTextureClip`, `njCnkSimpleTextureD8`, `njCnkSimpleTextureD8Env`, `njCnkSimpleTextureDb`, `njCnkSimpleTextureDbClip`, `njCnkSimpleTextureEnv`, `njCnkSimpleTextureEnvClip`, `njCnkSimpleTextureEnvDb`, `njCnkSimpleTextureEnvDbClip`, `njCnkSimpleVertexSHV`, `njCnkSimpleVertexSHVN`, `njCnkSimpleVertexV`, `njCnkSimpleVertexV1`, `njCnkSimpleVertexVD8`, `njCnkSimpleVertexVI`, `njCnkSimpleVertexVN`, `njCnkSimpleVertexVN1`, `njCnkSimpleVertexVND8`, `njCnkSimpleVertexVNI`, `njCnkSimpleVertexVNNF`, `njCnkSimpleVertexVNS4`, `njCnkSimpleVertexVNS5`, `njCnkSimpleVertexVNX`, `njCnkSimpleVertexVNX1`, `njCnkSimpleVertexVNXD8`, `njCnkSimpleVertexVS4`, `njCnkSimpleVertexVS5`, `njDCalcPoint3DP2`, `njDCalcPoint3DT2`, `njDirectDrawObject`, `njDrawPolygon3DEx`, `njDrawPolygon3DExEnd`, `njDrawPolygon3DExSetData`, `njDrawPolygon3DExStart`, `njDrawSprite3D`, `njDrawTexture3DEx`, `njDrawTexture3DExEnd`, `njDrawTexture3DExSetData`, `njDrawTexture3DExStart`, `njMemCopy32`, `njTexMemCopy`

## jogo (asm .src e dados do tree)

`_mp_SemaphoreAddress`, `collision_mesh_alloc`, `collision_mesh_clear_buckets`, `collision_mesh_free`, `collision_mesh_list`, `collision_mesh_pool_init`, `collision_mesh_take_buckets`, `mesh_point_distance2`, `mpeg_matrix`, `mpeg_window_0`, `mpeg_window_1`, `mpeg_window_10`, `mpeg_window_11`, `mpeg_window_12`, `mpeg_window_13`, `mpeg_window_14`, `mpeg_window_15`, `mpeg_window_2`, `mpeg_window_3`, `mpeg_window_4`, `mpeg_window_5`, `mpeg_window_6`, `mpeg_window_7`, `mpeg_window_8`, `mpeg_window_9`, `polygon_alloc`, `polygon_find_floor`, `polygon_find_heights`, `polygon_normal`, `polygon_pool_init`, `present_step`, `prs_decompress`, `prs_decompress_checked`, `prs_decompress_in_place`, `readout_task_time`, `readout_timing`, `rom_system_reload`, `shz_mat4x4_inverse_sw`, `shz_xmtrx_load_apply_store_4x4_sw`, `shz_xmtrx_state_`, `texture_discard_pvm`, `texture_forget_all_pvms`, `texture_load_pvm_buffer`, `texture_load_pvm_memory`, `texture_pvm_count`, `texture_release_owned`, `vector_length2`, `vmsfs_getword_big`, `vmsfs_getword_little`, `vmsfs_memcpyl`, `vmsfs_setword_big`, `vmsfs_setword_little`, `wide_draw_sprite_2d`, `wide_project_screen`, `zam_vec3_place_y`, `zam_vec3_turn_y`, `zam_vec3_turn_yxz`, `zam_vec3_turn_z`, `zam_vec3_turn_zxy`, `zam_xmtrx_transform_points`

## SDK sistema/som/video

`ADXF_Ocbi`, `DCTAFZ_DenseCbp`, `DCTAFZ_SparseDc`, `MPVABDEC_EraseBlock6`, `MPVABDEC_IntraBlock`, `MPVABDEC_NintraBlock`, `MPVACMC_BiMakeMbTaSub`, `MPVACMC_OneMakeMbTaSub`, `MPVACMC_OutputIntra6blk`, `MPVACMC_OutputMbRfb`, `MPVACMC_PpicSkipBlk`, `MPVAMC_OneRef1`, `MPVAMC_OneRef1Byte`, `MPVAMC_OneRef1Long`, `MPVAMC_OneRef1Word`, `MPVAMC_OneRef4`, `MPVAMC_OneRefH2`, `MPVAMC_OneRefV2`, `MPVASEC_CheckSectionSeq`, `UTY_PopFr`, `UTY_PushFr`, `gdGdcCheckDmaTrans`, `gdGdcExecServer`, `gdGdcG1DmaEnd`, `gdGdcGetCmdStat`, `gdGdcGetDrvStat`, `gdGdcInitSystem`, `gdGdcReadAbort`, `gdGdcReqCmd`, `gdGdcReqDmaTrans`, `gdGdcReset`, `kbCfgGetId`, `kbCfgIni`, `pdVmsLcdBltAsm`, `pdVmsLcdBltAsmFlipH`, `pdVmsLcdBltAsmFlipHV`, `pdVmsLcdBltAsmFlipV`, `syBtFlDeleteSct`, `syBtFlGetInfo`, `syBtFlRead`, `syBtFlWrite`, `syCacheICI_P2_`, `syCacheInit_P2_`, `syCacheOCBI`, `syCacheOCBP`, `syCacheOCWB`, `syCachePurgeAll`, `syFbrCreateFiberMain`, `syFbrDelayedSwitchToFiber`, `syFbrSwitchToFiber`, `syIntBrkRteRte`, `syIntInit`

## libgcc (soft-float)

`__aeabi_d2f`, `__aeabi_d2iz`, `__aeabi_dcmpeq`, `__aeabi_dcmplt`, `__aeabi_ddiv`, `__aeabi_dmul`, `__aeabi_dsub`, `__aeabi_f2d`, `__aeabi_f2iz`, `__aeabi_f2uiz`, `__aeabi_fadd`, `__aeabi_fcmpeq`, `__aeabi_fcmpge`, `__aeabi_fcmpgt`, `__aeabi_fcmple`, `__aeabi_fcmplt`, `__aeabi_fdiv`, `__aeabi_fmul`, `__aeabi_fsub`, `__aeabi_i2d`, `__aeabi_i2f`, `__aeabi_idiv`, `__aeabi_idivmod`, `__aeabi_ui2f`, `__aeabi_uidiv`, `__aeabi_uidivmod`

## linker script

`_BSG_BGN`, `_BSG_END`, `_B_BGN`, `_B_END`, `_DSGLH_BGN`, `_DSG_BGN`, `_DSG_END`, `_DSG_ROM`, `_D_BGN`, `_D_END`, `_D_ROM`, `_END_PSGSFD00`, `_POSTSG_BGN`, `_POSTSG_END`, `_POST_BGN`, `_POST_END`, `_PRESG_BGN`, `_PRESG_END`, `_PRE_BGN`, `_PRE_END`, `_SIZE_PSGSFD00`, `_START_PSGSFD00`

## libc/libm

`cosf`, `longjmp`, `setjmp`, `sinf`, `sqrtf`

## Kamui

`kmiExCallBackFunc`, `kmiMemCopy4`, `kmiMemCopy8`, `kmiPurgeCache`
