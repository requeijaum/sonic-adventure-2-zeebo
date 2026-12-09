# Censo de símbolos do residente (1ST_READ) para ARM

Gerado por `tools/zeebo/link_census.py` sobre os objetos de `arm_census.py` (`nm`, sem link). Fontes: os `.c` de
`config/1st_read/splits.txt` mais `ports/zeebo/src`.

849 fontes `.c` (894 com objeto, 109 sem: falham ou foram substituídas), 46 fontes que não são `.c` (`.src`).
**37 nomes sem definição.**

| grupo | nomes |
|---|---:|
| libgcc (soft-float) | 26 |
| Ninja (asm de desenho/luz) | 8 |
| jogo (asm .src e dados do tree) | 3 |

## libgcc (soft-float)

`__aeabi_d2f`, `__aeabi_d2iz`, `__aeabi_dcmpeq`, `__aeabi_dcmplt`, `__aeabi_ddiv`, `__aeabi_dmul`, `__aeabi_dsub`, `__aeabi_f2d`, `__aeabi_f2iz`, `__aeabi_f2uiz`, `__aeabi_fadd`, `__aeabi_fcmpeq`, `__aeabi_fcmpge`, `__aeabi_fcmpgt`, `__aeabi_fcmple`, `__aeabi_fcmplt`, `__aeabi_fdiv`, `__aeabi_fmul`, `__aeabi_fsub`, `__aeabi_i2d`, `__aeabi_i2f`, `__aeabi_idiv`, `__aeabi_idivmod`, `__aeabi_ui2f`, `__aeabi_uidiv`, `__aeabi_uidivmod`

## Ninja (asm de desenho/luz)

`njCnkEasyMultiVertexVNDepthQueue`, `njCnkSetAmbient`, `njDCalcPoint3DP2`, `njDCalcPoint3DT2`, `njDirectDrawObject`, `njDirectEnvNearClipSub`, `njDirectNearClipSub`, `njDrawSprite3D`

## jogo (asm .src e dados do tree)

`zeebo_file_close`, `zeebo_file_open`, `zeebo_file_read`
