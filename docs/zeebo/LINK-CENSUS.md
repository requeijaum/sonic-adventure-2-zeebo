# Censo de símbolos do residente (1ST_READ) para ARM

Gerado por `tools/zeebo/link_census.py` sobre os objetos de `arm_census.py` (`nm`, sem link). Fontes: os `.c` de
`config/1st_read/splits.txt` mais `ports/zeebo/src`.

849 fontes `.c` (783 com objeto, 109 sem: falham ou foram substituídas), 46 fontes que não são `.c` (`.src`).
**119 nomes sem definição.**

| grupo | nomes |
|---|---:|
| Ninja (asm de desenho/luz) | 89 |
| libgcc (soft-float) | 26 |
| jogo (asm .src e dados do tree) | 3 |
| linker script | 1 |

## Ninja (asm de desenho/luz)

`njCnkEasyMultiPolygon`, `njCnkEasyMultiPolygonClip`, `njCnkEasyMultiTexture`, `njCnkEasyMultiTextureClip`, `njCnkEasyMultiVertexVN`, `njCnkEasyMultiVertexVND8`, `njCnkEasyMultiVertexVND8DepthQueue`, `njCnkEasyMultiVertexVNDepthQueue`, `njCnkEasyMultiVertexVNNF`, `njCnkEasyMultiVertexVNNFDepthQueue`, `njCnkEasyPolygon`, `njCnkEasyPolygonClip`, `njCnkEasyTexture`, `njCnkEasyTextureClip`, `njCnkEasyVertexSHV`, `njCnkEasyVertexSHVN`, `njCnkEasyVertexV`, `njCnkEasyVertexV1`, `njCnkEasyVertexVD8`, `njCnkEasyVertexVI`, `njCnkEasyVertexVN`, `njCnkEasyVertexVN1`, `njCnkEasyVertexVND8`, `njCnkEasyVertexVNNF`, `njCnkEasyVertexVNX`, `njCnkEasyVertexVNX1`, `njCnkModVertex`, `njCnkModelClip`, `njCnkSetAmbient`, `njCnkSimpleMultiPolygon`, `njCnkSimpleMultiPolygonEnv`, `njCnkSimpleMultiTexture`, `njCnkSimpleMultiTextureEnv`, `njCnkSimpleMultiVertexVN`, `njCnkSimpleMultiVertexVND8`, `njCnkSimpleMultiVertexVND8DepthQueue`, `njCnkSimpleMultiVertexVNDepthQueue`, `njCnkSimpleMultiVertexVNNF`, `njCnkSimpleMultiVertexVNNFDepthQueue`, `njCnkSimplePolygon`, `njCnkSimplePolygonClip`, `njCnkSimplePolygonDb`, `njCnkSimplePolygonDbClip`, `njCnkSimplePolygonEnv`, `njCnkSimplePolygonEnvClip`, `njCnkSimplePolygonEnvDb`, `njCnkSimplePolygonEnvDbClip`, `njCnkSimpleTexture`, `njCnkSimpleTextureClip`, `njCnkSimpleTextureD8`, `njCnkSimpleTextureD8Env`, `njCnkSimpleTextureDb`, `njCnkSimpleTextureDbClip`, `njCnkSimpleTextureEnv`, `njCnkSimpleTextureEnvClip`, `njCnkSimpleTextureEnvDb`, `njCnkSimpleTextureEnvDbClip`, `njCnkSimpleVertexSHV`, `njCnkSimpleVertexSHVN`, `njCnkSimpleVertexV`, `njCnkSimpleVertexV1`, `njCnkSimpleVertexVD8`, `njCnkSimpleVertexVI`, `njCnkSimpleVertexVN`, `njCnkSimpleVertexVN1`, `njCnkSimpleVertexVND8`, `njCnkSimpleVertexVNI`, `njCnkSimpleVertexVNNF`, `njCnkSimpleVertexVNS4`, `njCnkSimpleVertexVNS5`, `njCnkSimpleVertexVNX`, `njCnkSimpleVertexVNX1`, `njCnkSimpleVertexVNXD8`, `njCnkSimpleVertexVS4`, `njCnkSimpleVertexVS5`, `njDCalcPoint3DP2`, `njDCalcPoint3DT2`, `njDirectDrawObject`, `njDirectEnvNearClipSub`, `njDirectNearClipSub`, `njDrawPolygon3DEx`, `njDrawPolygon3DExEnd`, `njDrawPolygon3DExSetData`, `njDrawPolygon3DExStart`, `njDrawSprite3D`, `njDrawTexture3DEx`, `njDrawTexture3DExEnd`, `njDrawTexture3DExSetData`, `njDrawTexture3DExStart`

## libgcc (soft-float)

`__aeabi_d2f`, `__aeabi_d2iz`, `__aeabi_dcmpeq`, `__aeabi_dcmplt`, `__aeabi_ddiv`, `__aeabi_dmul`, `__aeabi_dsub`, `__aeabi_f2d`, `__aeabi_f2iz`, `__aeabi_f2uiz`, `__aeabi_fadd`, `__aeabi_fcmpeq`, `__aeabi_fcmpge`, `__aeabi_fcmpgt`, `__aeabi_fcmple`, `__aeabi_fcmplt`, `__aeabi_fdiv`, `__aeabi_fmul`, `__aeabi_fsub`, `__aeabi_i2d`, `__aeabi_i2f`, `__aeabi_idiv`, `__aeabi_idivmod`, `__aeabi_ui2f`, `__aeabi_uidiv`, `__aeabi_uidivmod`

## jogo (asm .src e dados do tree)

`zeebo_file_close`, `zeebo_file_open`, `zeebo_file_read`

## linker script

`_BSG_END`
