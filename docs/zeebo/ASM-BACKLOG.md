# Backlog de assembly SH-4 para o ARM (Zeebo)

Gerado por `tools/zeebo/asm_backlog.py` sobre um censo de `tools/zeebo/arm_census.py`. No build de Dreamcast o GNU as monta
os corpos `#pragma inline_asm` para SH-4; no ARM cada um precisa de um corpo em C (`ports/zeebo/src`, com o original
listado em `ports/zeebo/replaced.txt`). Os `.src` (assembler separado) não entram aqui.

**Já substituídos em C: 9 arquivos.** Ainda falham **88 arquivos, 79 corpos, 6368 linhas de asm.**

| tipo | arquivos | corpos | linhas de asm |
|---|---:|---:|---:|
| desenho/luz | 81 | 54 | 5740 |
| matematica/logica | 3 | 0 | 0 |
| sistema/Sofdec | 4 | 25 | 628 |

`desenho/luz` é o que a rota B do plano substitui (compilador de chunk para VBO), sem traduzir linha a linha.
`matematica/logica` é traduzido para C. `sistema/Sofdec` vira stub ou decodificador do host.

| arquivo | tipo | corpos | linhas | nomes |
|---|---|---:|---:|---|
| `sdk/ninja/njLtSrcs3.c` | desenho/luz | 9 | 737 | specular_power, njChunkDirectLight, njChunkPointLight, njChunkSpotLight ... |
| `sdk/ninja/njCnkEasyMultiVertexVNNFDepthQueue.c` | desenho/luz | 1 | 259 | njCnkEasyMultiVertexVNNFDepthQueue |
| `sdk/ninja/njCnkEasyMultiVertexVNNF.c` | desenho/luz | 1 | 233 | njCnkEasyMultiVertexVNNF |
| `sdk/ninja/njDrawPolygon3.c` | desenho/luz | 2 | 233 | njDrawPolygon3DEx, njDrawPolygon3DExSetData |
| `sdk/ninja/njDrawTexture3.c` | desenho/luz | 2 | 227 | njDrawTexture3DEx, njDrawTexture3DExSetData |
| `sdk/ninja/njCnkEasyMultiVertexVND8DepthQueue.c` | desenho/luz | 1 | 215 | njCnkEasyMultiVertexVND8DepthQueue |
| `sdk/ninja/njCnkSimpleMultiVertexVND8.c` | desenho/luz | 1 | 201 | njCnkSimpleMultiVertexVND8 |
| `sdk/ninja/njCnkEasyMultiVertexVND8.c` | desenho/luz | 1 | 187 | njCnkEasyMultiVertexVND8 |
| `sdk/ninja/njCnkEasyMultiVertexVNDepthQueue.c` | desenho/luz | 1 | 181 | njCnkEasyMultiVertexVNDepthQueue |
| `sdk/ninja/njCnkSimpleMultiVertexVN.c` | desenho/luz | 1 | 166 | njCnkSimpleMultiVertexVN |
| `sdk/ninja/njCnkSimpleVertexVNNF.c` | desenho/luz | 1 | 164 | njCnkSimpleVertexVNNF |
| `sdk/ninja/njCnkEasyMultiVertexVN.c` | desenho/luz | 1 | 152 | njCnkEasyMultiVertexVN |
| `sdk/ninja/njCnkEasyVertexVNNF.c` | desenho/luz | 1 | 136 | njCnkEasyVertexVNNF |
| `sdk/ninja/njCnkEasyVertexVNX1.c` | desenho/luz | 1 | 130 | njCnkEasyVertexVNX1 |
| `sdk/ninja/njCnkEasyVertexVNX.c` | desenho/luz | 1 | 129 | njCnkEasyVertexVNX |
| `sdk/ninja/njCnkSimpleVertexVNS4.c` | desenho/luz | 1 | 127 | njCnkSimpleVertexVNS4 |
| `sdk/ninja/njPtclSprite.c` | desenho/luz | 1 | 126 | njPtclDrawSprite |
| `sdk/ninja/njCnkSimpleVertexVNX1.c` | desenho/luz | 1 | 115 | njCnkSimpleVertexVNX1 |
| `sdk/ninja/njCnkSimpleVertexVNXD8.c` | desenho/luz | 1 | 115 | njCnkSimpleVertexVNXD8 |
| `sdk/ninja/njCnkSimpleVertexVNX.c` | desenho/luz | 1 | 114 | njCnkSimpleVertexVNX |
| `sdk/ninja/njCnkSimpleVertexVNS5.c` | desenho/luz | 1 | 110 | njCnkSimpleVertexVNS5 |
| `sdk/ninja/njCnkSimpleVertexVS4.c` | desenho/luz | 1 | 100 | njCnkSimpleVertexVS4 |
| `sdk/ninja/njCnkEasyVertexVN.c` | desenho/luz | 1 | 98 | njCnkEasyVertexVN |
| `sdk/ninja/njCnkEasyVertexVN1.c` | desenho/luz | 1 | 98 | njCnkEasyVertexVN1 |
| `sdk/ninja/njCnkEasyVertexSHVN.c` | desenho/luz | 1 | 95 | njCnkEasyVertexSHVN |
| `sdk/ninja/njCnkSimpleVertexVNI.c` | desenho/luz | 1 | 92 | njCnkSimpleVertexVNI |
| `sdk/ninja/njCnkModelClip.c` | desenho/luz | 1 | 86 | clip_sphere |
| `sdk/ninja/njCnkSimpleVertexVN1.c` | desenho/luz | 1 | 83 | njCnkSimpleVertexVN1 |
| `sdk/ninja/njCnkSimpleVertexVS5.c` | desenho/luz | 1 | 81 | njCnkSimpleVertexVS5 |
| `sdk/ninja/njCnkSimpleVertexSHVN.c` | desenho/luz | 1 | 80 | njCnkSimpleVertexSHVN |
| `sdk/ninja/njCnkSimpleVertexVN.c` | desenho/luz | 1 | 80 | njCnkSimpleVertexVN |
| `sdk/ninja/njCnkSimpleVertexVND8.c` | desenho/luz | 1 | 74 | njCnkSimpleVertexVND8 |
| `sdk/ninja/njCnkSimpleVertexVI.c` | desenho/luz | 1 | 72 | njCnkSimpleVertexVI |
| `sdk/ninja/njCnkEasyVertexVI.c` | desenho/luz | 1 | 69 | njCnkEasyVertexVI |
| `sdk/ninja/njCnkModVertex.c` | desenho/luz | 1 | 64 | njCnkModVertex |
| `sdk/ninja/njCnkEasyVertexV1.c` | desenho/luz | 1 | 60 | njCnkEasyVertexV1 |
| `sdk/ninja/njCnkEasyVertexVND8.c` | desenho/luz | 1 | 60 | njCnkEasyVertexVND8 |
| `sdk/ninja/njCnkEasyVertexSHV.c` | desenho/luz | 1 | 59 | njCnkEasyVertexSHV |
| `sdk/ninja/njCnkEasyVertexV.c` | desenho/luz | 1 | 59 | njCnkEasyVertexV |
| `sdk/ninja/njCnkEasyVertexVD8.c` | desenho/luz | 1 | 59 | njCnkEasyVertexVD8 |
| `sdk/ninja/njCnkSimpleVertexV1.c` | desenho/luz | 1 | 54 | njCnkSimpleVertexV1 |
| `sdk/ninja/njCnkSimpleVertexVD8.c` | desenho/luz | 1 | 54 | njCnkSimpleVertexVD8 |
| `sdk/ninja/njCnkSimpleVertexSHV.c` | desenho/luz | 1 | 53 | njCnkSimpleVertexSHV |
| `sdk/ninja/njCnkSimpleVertexV.c` | desenho/luz | 1 | 53 | njCnkSimpleVertexV |
| `sdk/ninja/njCnkEasyMultiPolygon.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkEasyMultiPolygonClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkEasyMultiTexture.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkEasyMultiTextureClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkEasyPolygon.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkEasyPolygonClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkEasyTexture.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkEasyTextureClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiPolygon.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiPolygonEnv.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiTexture.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiTextureEnv.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiVertexVND8DepthQueue.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiVertexVNDepthQueue.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiVertexVNNF.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleMultiVertexVNNFDepthQueue.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygon.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonDb.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonDbClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonEnv.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonEnvClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonEnvDb.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimplePolygonEnvDbClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTexture.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureD8.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureD8Env.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureDb.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureDbClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureEnv.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureEnvClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureEnvDb.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njCnkSimpleTextureEnvDbClip.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njDCalcPoint3D2.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njDirectClipLit.c` | desenho/luz | 0 | 0 | - |
| `sdk/ninja/njDrawPolygon3D.c` | desenho/luz | 0 | 0 | - |
| `modules/shared/vertex_colors.c` | matematica/logica | 0 | 0 | - |
| `sdk/ninja/kmcopy_kamui_lib.c` | matematica/logica | 0 | 0 | - |
| `src/system/cache.c` | matematica/logica | 0 | 0 | - |
| `sdk/shinobi/syCache.c` | sistema/Sofdec | 16 | 453 | pref_lines, enter_p2, ocbi_lines, ocbi_low_entries ... |
| `sdk/sofdec/adx_fcch.c` | sistema/Sofdec | 6 | 142 | enter_p2, ocbi_lines, ocbi_low_entries, ocbi_high_entries ... |
| `sdk/shinobi/syIntCtrl.c` | sistema/Sofdec | 3 | 33 | purge_lines, unblock_exceptions, syIntEnableInt |
| `sdk/sofdec/sh_dmul.c` | sistema/Sofdec | 0 | 0 | - |

Substituídos (`ports/zeebo/replaced.txt`): `njClipZ.c`, `njFraction.c`, `njSetCameraAngle.c`, `njSetPerspective.c`, `njRoundUp.c`, `njRoundOff.c`, `njDetMatrix.c`, `njRollCameraInterest.c`, `njProjectScreen.c`
