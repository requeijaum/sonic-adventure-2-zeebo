# Backlog de assembly SH-4 para o ARM (Zeebo)

Gerado por `tools/zeebo/arm_census.py` (caminho `DREAMCAST`+`ZEEBO`, cabeçalhos-sombra em `ports/zeebo/include`) e por
uma leitura dos `#pragma inline_asm` dos arquivos que não compilam. No build de Dreamcast o GNU as monta esses corpos
para SH-4; no ARM cada um precisa de um corpo em C. Os `.src` (assembler separado) não entram nesta lista.

**97 arquivos falham; 89 corpos `inline_asm` com 6792 linhas de assembly** (a soma das linhas entre as chaves de cada corpo).
Os demais arquivos que falham (sem corpo `inline_asm` reconhecido) usam `#pragma asm` ou outra forma e estão marcados `-`.

| arquivo | corpos | linhas de asm | corpos |
|---|---:|---:|---|
| `sdk/ninja/njLtSrcs3.c` | 9 | 737 | specular_power, njChunkDirectLight, njChunkPointLight, njChunkSpotLight ... |
| `sdk/shinobi/syCache.c` | 16 | 453 | pref_lines, enter_p2, ocbi_lines, ocbi_low_entries ... |
| `sdk/ninja/njCnkEasyMultiVertexVNNFDepthQueue.c` | 1 | 259 | njCnkEasyMultiVertexVNNFDepthQueue |
| `sdk/ninja/njCnkEasyMultiVertexVNNF.c` | 1 | 233 | njCnkEasyMultiVertexVNNF |
| `sdk/ninja/njDrawPolygon3.c` | 2 | 233 | njDrawPolygon3DEx, njDrawPolygon3DExSetData |
| `sdk/ninja/njDrawTexture3.c` | 2 | 227 | njDrawTexture3DEx, njDrawTexture3DExSetData |
| `sdk/ninja/njCnkEasyMultiVertexVND8DepthQueue.c` | 1 | 215 | njCnkEasyMultiVertexVND8DepthQueue |
| `sdk/ninja/njCnkSimpleMultiVertexVND8.c` | 1 | 201 | njCnkSimpleMultiVertexVND8 |
| `sdk/ninja/njCnkEasyMultiVertexVND8.c` | 1 | 187 | njCnkEasyMultiVertexVND8 |
| `sdk/ninja/njCnkEasyMultiVertexVNDepthQueue.c` | 1 | 181 | njCnkEasyMultiVertexVNDepthQueue |
| `sdk/ninja/njDetMatrix.c` | 1 | 173 | njDetMatrix |
| `sdk/ninja/njCnkSimpleMultiVertexVN.c` | 1 | 166 | njCnkSimpleMultiVertexVN |
| `sdk/ninja/njCnkSimpleVertexVNNF.c` | 1 | 164 | njCnkSimpleVertexVNNF |
| `sdk/ninja/njCnkEasyMultiVertexVN.c` | 1 | 152 | njCnkEasyMultiVertexVN |
| `sdk/sofdec/adx_fcch.c` | 6 | 142 | enter_p2, ocbi_lines, ocbi_low_entries, ocbi_high_entries ... |
| `sdk/ninja/njCnkEasyVertexVNNF.c` | 1 | 136 | njCnkEasyVertexVNNF |
| `sdk/ninja/njCnkEasyVertexVNX1.c` | 1 | 130 | njCnkEasyVertexVNX1 |
| `sdk/ninja/njCnkEasyVertexVNX.c` | 1 | 129 | njCnkEasyVertexVNX |
| `sdk/ninja/njCnkSimpleVertexVNS4.c` | 1 | 127 | njCnkSimpleVertexVNS4 |
| `sdk/ninja/njPtclSprite.c` | 1 | 126 | njPtclDrawSprite |
| `sdk/ninja/njCnkSimpleVertexVNX1.c` | 1 | 115 | njCnkSimpleVertexVNX1 |
| `sdk/ninja/njCnkSimpleVertexVNXD8.c` | 1 | 115 | njCnkSimpleVertexVNXD8 |
| `sdk/ninja/njCnkSimpleVertexVNX.c` | 1 | 114 | njCnkSimpleVertexVNX |
| `sdk/ninja/njCnkSimpleVertexVNS5.c` | 1 | 110 | njCnkSimpleVertexVNS5 |
| `sdk/ninja/njCnkSimpleVertexVS4.c` | 1 | 100 | njCnkSimpleVertexVS4 |
| `sdk/ninja/njCnkEasyVertexVN.c` | 1 | 98 | njCnkEasyVertexVN |
| `sdk/ninja/njCnkEasyVertexVN1.c` | 1 | 98 | njCnkEasyVertexVN1 |
| `sdk/ninja/njCnkEasyVertexSHVN.c` | 1 | 95 | njCnkEasyVertexSHVN |
| `sdk/ninja/njCnkSimpleVertexVNI.c` | 1 | 92 | njCnkSimpleVertexVNI |
| `sdk/ninja/njCnkModelClip.c` | 1 | 86 | clip_sphere |
| `sdk/ninja/njCnkSimpleVertexVN1.c` | 1 | 83 | njCnkSimpleVertexVN1 |
| `sdk/ninja/njCnkSimpleVertexVS5.c` | 1 | 81 | njCnkSimpleVertexVS5 |
| `sdk/ninja/njCnkSimpleVertexSHVN.c` | 1 | 80 | njCnkSimpleVertexSHVN |
| `sdk/ninja/njCnkSimpleVertexVN.c` | 1 | 80 | njCnkSimpleVertexVN |
| `sdk/ninja/njRollCameraInterest.c` | 1 | 78 | njRollCameraInterest |
| `sdk/ninja/njCnkSimpleVertexVND8.c` | 1 | 74 | njCnkSimpleVertexVND8 |
| `sdk/ninja/njCnkSimpleVertexVI.c` | 1 | 72 | njCnkSimpleVertexVI |
| `sdk/ninja/njProjectScreen.c` | 1 | 71 | njProjectScreen |
| `sdk/ninja/njCnkEasyVertexVI.c` | 1 | 69 | njCnkEasyVertexVI |
| `sdk/ninja/njCnkModVertex.c` | 1 | 64 | njCnkModVertex |
| `sdk/ninja/njCnkEasyVertexV1.c` | 1 | 60 | njCnkEasyVertexV1 |
| `sdk/ninja/njCnkEasyVertexVND8.c` | 1 | 60 | njCnkEasyVertexVND8 |
| `sdk/ninja/njCnkEasyVertexSHV.c` | 1 | 59 | njCnkEasyVertexSHV |
| `sdk/ninja/njCnkEasyVertexV.c` | 1 | 59 | njCnkEasyVertexV |
| `sdk/ninja/njCnkEasyVertexVD8.c` | 1 | 59 | njCnkEasyVertexVD8 |
| `sdk/ninja/njCnkSimpleVertexV1.c` | 1 | 54 | njCnkSimpleVertexV1 |
| `sdk/ninja/njCnkSimpleVertexVD8.c` | 1 | 54 | njCnkSimpleVertexVD8 |
| `sdk/ninja/njCnkSimpleVertexSHV.c` | 1 | 53 | njCnkSimpleVertexSHV |
| `sdk/ninja/njCnkSimpleVertexV.c` | 1 | 53 | njCnkSimpleVertexV |
| `sdk/ninja/njClipZ.c` | 1 | 38 | njClipZ |
| `sdk/shinobi/syIntCtrl.c` | 3 | 33 | purge_lines, unblock_exceptions, syIntEnableInt |
| `sdk/ninja/njRoundOff.c` | 1 | 15 | njRoundOff |
| `sdk/ninja/njRoundUp.c` | 1 | 15 | njRoundUp |
| `sdk/ninja/njSetPerspective.c` | 1 | 15 | njSetPerspective |
| `src/collision/polygon.c` | 1 | 12 | polygon_distance2_fipr |
| `sdk/ninja/njFraction.c` | 1 | 5 | njFraction |
| `sdk/ninja/njSetCameraAngle.c` | 1 | 2 | njSetCameraAngle |
| `modules/shared/vertex_colors.c` | 0 | 0 | - |
| `sdk/ninja/njCnkEasyMultiPolygon.c` | 0 | 0 | - |
| `sdk/ninja/njCnkEasyMultiPolygonClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkEasyMultiTexture.c` | 0 | 0 | - |
| `sdk/ninja/njCnkEasyMultiTextureClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkEasyPolygon.c` | 0 | 0 | - |
| `sdk/ninja/njCnkEasyPolygonClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkEasyTexture.c` | 0 | 0 | - |
| `sdk/ninja/njCnkEasyTextureClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiPolygon.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiPolygonEnv.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiTexture.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiTextureEnv.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiVertexVND8DepthQueue.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiVertexVNDepthQueue.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiVertexVNNF.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiVertexVNNFDepthQueue.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygon.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonDb.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonDbClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonEnv.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonEnvClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonEnvDb.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonEnvDbClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTexture.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureD8.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureD8Env.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureDb.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureDbClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureEnv.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureEnvClip.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureEnvDb.c` | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureEnvDbClip.c` | 0 | 0 | - |
| `sdk/ninja/njDCalcPoint3D2.c` | 0 | 0 | - |
| `sdk/ninja/njDirectClipLit.c` | 0 | 0 | - |
| `sdk/ninja/njDrawPolygon3D.c` | 0 | 0 | - |
| `src/system/cache.c` | 0 | 0 | - |
| `src/system/vector.c` | 0 | 0 | - |

Por diretório: sdk/ninja 90, sdk/shinobi 2, src/system 2, modules/shared 1, sdk/sofdec 1, src/collision 1

Já existem helpers C em `ninja_zam.h`/`mathf.h` para 2 desses corpos (`njRoundUp`, `njRoundOff`): ali o arquivo só precisa deixar de definir o corpo asm.
