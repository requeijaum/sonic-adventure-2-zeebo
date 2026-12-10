# Como o port Zeebo mexe (ou não) na árvore do jogo

Regra: a árvore do jogo (`src/`, `modules/`, `sdk/`) fica como está, salvo uma guarda de uma linha
quando o assembly SH-4 vive no mesmo arquivo que milhares de linhas de C.

1. **Cabeçalhos-sombra** (`ports/zeebo/include`, na frente do `sdk/include`): `machine.h` e `zam.h`. Substituem as
   intrínsecas SH-4 sem tocar o original.
2. **Arquivo inteiro de asm** (só `#pragma inline_asm`/`asm`): o original sai do build (`ports/zeebo/replaced.txt`) e
   `ports/zeebo/src/<mesmo nome>.c` fornece o corpo em C.
3. **Asm dentro de um arquivo grande de C**: a guarda do bloco vira `#ifndef ZEEBO` (ou `&& !defined(ZEEBO)`), e o corpo
   em C vai para `ports/zeebo/src/<nome>_zeebo.c` (arquivo extra, o original continua no build).

Guardas na árvore (cada uma comenta o arquivo que tem o corpo):

| arquivo | o que sai sob `ZEEBO` | corpo |
|---|---|---|
| `src/system/vector.c` | `vector_dot_from`, `vector_distance` (`#pragma asm`) | `vector_zeebo.c` |
| `src/collision/polygon.c` | `polygon_distance2_fipr` (`#pragma inline_asm`) | `polygon_zeebo.c` |
| `modules/shared/vertex_colors.c` | `vlist_copy_shaded`, `vlist_shade`, `point_midpoint` (`#pragma asm`) | `vertex_colors_zeebo.c` |
| `src/system/cache.c` | `cache_empty` (operand-cache flush, a no-op here), `matrix_load_parent` | `cache_zeebo.c` |

Os corpos são lidos do assembly (cada comentário diz o que as instruções fazem). Não há SH-4 aqui para comparar a saída:
a soma dos produtos pode diferir nos últimos bits. A validação é rodar contra o Flycast (referência do port DC).

Testes: `ports/zeebo/tests/shade_test.py` confere `shade_word` (o sombreamento de cor de `vlist_shade`) contra um modelo literal das
instruções SH-4, em 200000 pares: 0 divergências. Os demais corpos não têm teste: só leitura do assembly.

Ficam de fora desta etapa, por serem camada de SDK (cache, interrupções, divisão de 64 bits do Sofdec) e não lógica de jogo:
`sdk/shinobi/syCache.c`, `syIntCtrl.c`, `sdk/sofdec/adx_fcch.c`, `sh_dmul.c`, `sdk/ninja/kmcopy_kamui_lib.c`. Vão para a camada de
shims do SDK (equivalente ao `zshinobi` do SA1), onde o BREW assume cache e interrupções.

## Arquivos `.src` (assembler SHC) e o engine do Dreamcast
Um `.src` nunca é montado no ARM: seus símbolos exportados precisam existir em C. `config/dreamcast.mk` já troca alguns por C do
`engine/dc` (`DC_REPLACED`: `njDirectPointLoops`, `njLine3DKernels`, `__strcmp`, `njTexMemCopy`) e adiciona outros (`DC_ADDED`); o que compila
para ARM está em `ports/zeebo/engine_dc.txt` (10 arquivos). O resto de `engine/dc` (port, pace, readout, wide, crash, xmtrx) é hardware SH-4,
o chord de 16:9 e a tela de falha: `ports/zeebo/src/port_zeebo.c` faz o papel deles.

| `.src` | corpo | verificação |
|---|---|---|
| `src/system/prs.src` | `ports/zeebo/src/prs_zeebo.c` (da especificação no topo do asm) | `ports/zeebo/tests/prs_test.c`: 67 arquivos PRS do disco (81.053.030 bytes) idênticos ao decodificador validador do próprio `engine/dc/prs_checked.c` e ao `prs.c` do port SA1, 0 divergências |

| `.src` | corpo | verificação |
|---|---|---|
| `sdk/runtime/setjmp.src`, `longjmp.src` | `ports/zeebo/src/setjmp_zeebo.S` (ARM: r4-r11, sp, lr; contrato de `setjmp.h`) | autoteste `jump` no zeebx |
| `sdk/shinobi/vmsasm.src` | `vmsasm_zeebo.c` (campos de 16 bits da VMU, cópia de longs) | autoteste `vms` no zeebx |
| `sdk/sofdec/sh_push.src` | `sh_push_zeebo.c` (sem registradores FPU a salvar: no-ops) | só leitura |
| `sdk/shinobi/kcfg.src` | `kcfg_zeebo.c`: o registro do boot ROM do Dreamcast (ID com soma, país, idioma, TV) fixo em EUA/inglês/NTSC, ID de placeholder | só leitura; o ID real do Zeebo vem depois |

## O oráculo SH-4 (`ports/zeebo/tests/sh4/`)
O assembly que o port traduz roda de verdade num SH-4: `qemu-system-sh4` (placa r2d, CPU sh7785, a única com FSRRA/FSCA) executa os objetos do
build de Dreamcast (`build/dc`, no Ryzen), e o mesmo caso roda no host (arredondando para zero, como o FPSCR do Dreamcast) contra o corpo em C do
Zeebo; `oracle.py CASO` compara os valores impressos. O qemu da distro erra FIPR e FTRV (soma `fr[m+i]*fr[n+i]` em vez de `fr[4m+i]*fr[4n+i]`,
FTRV sempre em FV0, e os dois ilegais com PR=0): `qemu-fipr.patch` conserta e `build_qemu.sh` compila esse qemu (10 min, o `oracle.py` o usa de
`~/projects/sa2-zeebo-stuff/qemu-src` no Ryzen). Resultado em 08/12/2026:

| caso | rotinas | valores | divergências |
|---|---|---:|---|
| `clipz` | `njClipZ` | 200 | 0, bit a bit |
| `dotfrom` | `vector_dot_from` (FIPR) | 300 | 0, bit a bit |
| `polygon` | `polygon_distance2_fipr` (FIPR) | 300 | 0, bit a bit |
| `projscreen` | `njProjectScreen`, caminho da matriz (FIPR) | 200 | 0, bit a bit |
| `vector` | `vector_distance` | 301 | 0 (maior diferença 1 ulp, da raiz quadrada) |
| `colors` | `vlist_shade`, `vlist_copy_shaded`, `point_midpoint` | 1350 | 0, bit a bit |
| `detmatrix` | `njDetMatrix` (caminho da matriz) | 101 | 0 até 256 ulps (maior 128: o corpo usa o determinante do SH4ZAM, a soma cancela e a ordem das parcelas muda os últimos dígitos) |
| `meshsearch` | `polygon_find_floor`, `polygon_find_heights` e seus testes (normal, nível, ângulos, os dois bugs do original) de `mesh.src` | 83.600 (400 malhas × 8 sondas) | 0, bit a bit (seed fixa; o commit roda 40 malhas, 8.360 valores). atan2/asin iguais nos dois lados, definidos no caso; o FSRRA do qemu é exato, o do SH-4 aproxima |
| `meshpool` | pools de polígonos e malhas, buckets por z, `polygon_alloc`, `take_buckets`, `collision_mesh_free`, `add_polygon` (de `mesh.src`) | 72 | 0 (o `prev` da primeira malha não se compara: o asm guarda o endereço negado da lista, o corpo Zeebo guarda nulo) |

Sem oráculo: o caminho de `njDetMatrix`/`njProjectScreen` com matriz nula (lê XMTRX), as rotinas de `mesh.src` que ainda não existem em C e tudo que o
qemu não modela (cache, store queue).

| `.src` | corpo | verificação |
|---|---|---|
| `src/collision/mesh.src` | `mesh_zeebo.c` (pools, buckets, distâncias, `matrix_calc_point`) e `mesh_search_zeebo.c` (buscas). Desvios: malha sem polígono retorna logo e um salto que passa do fim da lista encerra a busca (o original lê RAM baixa) | oráculo `meshpool`; as distâncias (`vector_length2`, `mesh_point_distance2(_across)`) usam FIPR e ainda não têm caso próprio |

| origem | corpo | verificação |
|---|---|---|
| `syCache*`, `kmiPurgeCache`, `ADXF_Ocbi`, `syIntInit`, `syIntBrkRteRte`, `kmiMemCopy4/8`, `kmiExCallBackFunc`, `present_step`, `readout_*`, `rom_system_reload`, `wide_*`, `zam_xmtrx_transform_points` | `ports/zeebo/src/sdk_shims_zeebo.c`: no-ops (cache, interrupções, readout) e cópias por `memcpy` | só compila para ARM; sem teste. `rom_system_reload` trava em laço: o applet deve fechar em vez disso. Ainda faltam os serviços com comportamento: GD-ROM (`gdGdc*`), flash (`syBtFl*`), fibers (`syFbr*`), Sofdec/MPVA, `pdVmsLcdBlt*`, `sinf/cosf/sqrtf` |

| origem | corpo | verificação |
|---|---|---|
| `sqrtf`, `sinf`, `cosf` (o BREW não tem libm; o back end de software do SH4ZAM os chama) | `ports/zeebo/src/libm_zeebo.c` | `ports/zeebo/tests/libm_test.c` contra a libm do host: sqrtf 1 ulp; sinf 2 ulps e cosf 1 ulp onde \|y\|>0,1, erro absoluto 9e-8, para \|x\| até 5190 |

| `.src` | corpo | verificação |
|---|---|---|
| `sdk/shinobi/sg_syf2.src` (fibers) | `fiber_zeebo.S` (troca cooperativa: r4-r12 e lr, 10 palavras) e `fiber_zeebo.c` (primeiro quadro, variantes, `isr_pc/isr_sr`). As trocas "adiadas" de interrupção são imediatas: o Zeebo não tem essa interrupção | autoteste `fibers` no zeebx: dois fibers em pilhas próprias alternam 3 vezes, locais preservados, e devolvem ao principal (`fibers=0`). `sg_syfb.c` da árvore linka sem mudança |

`replaced.txt` também deixa de fora `sdk/shinobi/strt2.c` (a partida do Dreamcast: limpa seções e configura o SH-4; no Zeebo a entrada é o applet) e `sdk/sofdec/mpv_lib.c` (decodificador MPEG do Sofdec: o vídeo do port o substitui). Sobra do linker script só `_BSG_END`, que `src/system/sbinit.c` usa para achar o fim da memória e pôr o heap nos últimos 4 MB: no Zeebo o heap vem do BREW, então `sbinit` precisa de um corpo próprio (pendência de projeto, não um símbolo a inventar).

| origem | corpo | verificação |
|---|---|---|
| `sdk/shinobi/gdfs*.c`, `gdctl.c`, `gdDec.c` (o GD-ROM e o driver `gdGdc*`) | `ports/zeebo/src/gdfs_zeebo.c`: o `gdFs` que o jogo chama (open, close, size, seek, tell, eof, read, reqrd32, stop, stat, chdir, init, erro) sobre `include/zeebo_file.h`, um arquivo por vez, como o `zgdfs.c` do SA1. A leitura completa dentro da chamada; bandeja nunca abre; TOC zerado; sem CD audio nem DMA | `tests/gdfs_test.c` no host (backend stdio): caixa e `;1`, leitura cortada nos setores que restam, zero após o fim, seek (OFS/SEEK), EOF, handle fechado, `chdir` com `..` e `/`: 0 falhas. O backend do BREW (IFileMgr) ainda não existe |

| origem | corpo | verificação |
|---|---|---|
| flash do boot ROM (`syBtFl*`), LCD da VMU (`pdVmsLcdBltAsm*`), semáforo do maple (`_mp_SemaphoreAddress`), filtro de áudio MPEG do Sofdec (`mpeg_synth_*`), `njMemCopy8/16/32` | `platform_stubs_zeebo.c` (o flash falha em toda chamada, o LCD e o semáforo não têm nada atrás, `mpeg_synth_create` devolve nulo, que `mpeg_audio.c` já trata) e `sdk_shims_zeebo.c` (`memcpy` por blocos) | só compila para ARM, sem teste |

`replaced.txt` deixa de fora os blocos do decodificador MPEG do Sofdec (`dct_fz`, `mpeg_synth`, `mpv_cdec`, `mpv_cmc`, `mpv_err`, `mpv_frm`, `mpv_get`, `mpv_mc`, `mpvadec`): sem cutscenes na primeira versão. Falta saber se o player de filmes que sobra (`mw*`) linka sem eles; o censo não mostra símbolos faltando, mas o player não foi exercitado.

| origem | corpo | verificação |
|---|---|---|
| backend de `zeebo_file.h` (o que o `gdfs_zeebo.c` lê) | `ports/zeebo/platform/zfile_zeebo.c`: BREW `IFileMgr`, arquivos soltos no armazenamento do app (nome do pacote, depois minúsculo). Sem ZPAK ainda: o SA1 empacota por causa do eNAND, o SA2 pode acrescentar isso atrás da mesma interface | autoteste `zfile` no zeebx: cria um arquivo de 64 bytes, abre pelo nome em maiúsculas, confere tamanho e 16 bytes lidos no deslocamento 20, e recusa um arquivo inexistente (`init=0 selftest=0`) |

| `src/system/sbinit.c` | guarda `ZEEBO` em `MEMORY_END`: o heap do `syMallocInit` é `zeebo_heap` (`src/heap_zeebo.c`, 4 MB no .bss, como a arena do SA1), não o fim da memória principal do DC. Tira o último símbolo do linker script (`_BSG_END`) | só compila para ARM |

| origem | corpo | verificação |
|---|---|---|
| contexto EGL/GLES 1.x do BREW | `ports/zeebo/platform/zeebo_egl.[ch]`, do `brew_egl` do SA1 (mesmo autor) com nomes `zeebo_egl_*`; `zfile_read` (arquivo pequeno inteiro) em `zfile_zeebo.c`; os objetos `EGL_1x`/`GLES_1x`/`GLES_ext` do SDK entram no applet | zeebx: `gl=1 size=640x480`, 600 quadros; `--dump-gl` mostra o fundo azul, um triângulo Gouraud girando (vértices R/G/B interpolados) e um quad xadrez texturizado (`glTexParameterx`: o GLES 1.1 não tem a versão `i`). 0 VFP. É a base do sink de vértices da rota B |

| origem | corpo | verificação |
|---|---|---|
| `sdk/ninja/njCnkSimpleVertex{V,V1,SHV}.c` (kernels de vértice do desenhista simples, FTRV) | `ports/zeebo/src/njCnkVertex_zeebo.c`: um laço em C sobre `shz_xmtrx_transform_vec4`, na ordem das contas do asm, que escreve as entradas de 32 bytes do `NJS_CNK_SIMPLE_BUF` | oráculo SH-4 (`cases/cnkvertexv.c`, QEMU corrigido): 2484 valores, 0 diferenças, bit a bit (36 rodadas, com vértices atrás do olho). **SHV:** o asm lê 4 floats com `FMOV DRn`; na ordem natural (1ª palavra da memória em FRn, a do `shz_xmtrx_load_4x4`) o vetor é (v0, v1, v2, v3). O QEMU original punha a 1ª palavra em FR(n+1) (vetor (v1, v0, v3, v2)); `qemu-sh4.patch` agora troca isso nos FMOV de memória, e o caso passa com o corpo gerado `gen/njCnkSimpleVertexSHV.c`. Não conferi num SH-4 real |

## Os corpos de asm do Ninja, traduzidos por máquina (`tools/zeebo/asm2c.py`)

Em vez de traduzir à mão cerca de 5700 linhas de asm SH-4 dos desenhistas Chunk e das luzes, `tools/zeebo/asm2c.py` lê cada
`#pragma inline_asm` de `sdk/ninja/*.c` e escreve em `ports/zeebo/src/gen/` uma cópia do arquivo em que o corpo é C: os
registradores do SH-4 viram variáveis locais (`_zr`, os dois bancos de float `_zf0`/`_zf1`, `_zfpul`, `_zT`), o controle de
fluxo vira `goto`, o slot de atraso roda antes do desvio, FSCHG/FRCHG são seguidos em tempo de tradução, `FMOV` com SZ=1 move
pares (primeira palavra da memória em FR(n+1), como em little-endian), e XMTRX é o banco de trás, copiado do XMTRX global do
SH4ZAM na entrada e de volta na saída. `ports/zeebo/include/zasm.h` dá o resto (`modff`, `FSCA`, `FTRC` saturando, `JSR`).
A lista das fontes cobertas fica em `ports/zeebo/replaced_gen.txt` (o censo a lê junto com `replaced.txt`).

Resultado: 110 arquivos traduzidos por inteiro (mais 8 com corpo à mão em `ports/zeebo/src`, que ficam); o censo de ARM
passou de 88 para 12 falhas e o link do residente de 115 para 37 símbolos faltando (26 libgcc, 3 do serviço de arquivos, 8
corpos que a ferramenta ainda não faz: `njCnkEasyMultiVertexVNDepthQueue` (slot de atraso com rótulo), `njDCalcPoint3DT2`,
`project_textured`, `specular_power` (BRAF), `njDirectClipLit`).

**Verificação, e o que não há:** o oráculo SH-4 roda o código C gerado contra o asm real no QEMU corrigido: `njCnkSimpleVertex{V,V1,SHV}`
(2484 valores), `njProjectScreen` (200) e `njDetMatrix` (101): 0 diferenças, bit a bit (o gerado ficou mais perto do SH-4 que o
corpo à mão do `njDetMatrix`, que dava até 128 ulps). Os outros ~100 arquivos compilam para ARM mas **não têm caso de oráculo de função**; o que há é o oráculo de instrução abaixo. Os valores de float seguem o arredondamento do ARM soft-float (para o
mais próximo), não o do SH-4 (para zero). Nada rodou no zeebx ainda.

**Oráculo de instrução** (`tools/zeebo/gen_insn_oracle.py` escreve `tests/sh4/cases/insn.c`): 97 testes, cada um uma instrução ou
sequência curta (inteiras, memória com `@Rn+`/`@-Rn`/`@(R0,Rn)`, flutuantes, FIPR, FTRV, FSCA, FSRRA, FMAC, FLOAT/FTRC, pares
com SZ=1 incluindo XD, FRCHG), executada de 24 estados aleatórios como assembly SH-4 em linha no QEMU e como o C que `asm2c.py`
escreve para as mesmas linhas no host, comparando r0-r13, os dois bancos de float, FPUL, MACL, T e a memória: **8569 valores, 0
diferenças**; tudo bit a bit exceto FDIV/FSQRT/FSRRA (até 2 ulps: o SH-4 arredonda para zero) e FSCA (até 16 ulps, perto dos
zeros; o FSCA real tem erro próprio). Limites: nada de desvios, JSR nem literais (esses só passam nos kernels inteiros); os
acessos de 64 bits foram testados alinhados em 8 (o QEMU recusa o desalinhamento; os kernels do jogo podem usar alinhamento de
4, **não coberto**); sem acessos de 16 bits além de `MOV.W @Rn+`.

O QEMU 10.2.1 precisou de mais três correções para esse oráculo (`tests/sh4/qemu-sh4.patch`, que `build_qemu.sh` aplica e que
substitui o `qemu-fipr.patch`): `FSCA` não existia (ilegal), `ROTR`/`ROTL` zeravam T em vez de pôr o bit que sai, e
`FSRRA` caía em instrução ilegal.

**Atualização (asm2c, todos os `#pragma inline_asm` de `sdk/ninja`):** a ferramenta agora trata slot de atraso com rótulo (o slot
roda no caminho do desvio e de novo onde o rótulo é alcançado), tabela de saltos `MOVA/MOV.W/BRAF` (vira um `switch`),
`JMP @Rn` como chamada de cauda, dados sem rótulo (enchimento) e corpos que terminam sem RTS (o SHC os põe em linha e acrescenta
o retorno). Corpos no `#else` de um `#ifdef NONMATCHING` são código morto no build do port (a versão em C vale) e não são
gerados. Resultado: 81 arquivos gerados em `src/gen` (mais 8 com corpo à mão); o censo de ARM tem 7 falhas (`engine/dc/crash.c`,
`engine/dc/xmtrx.c`, `kmcopy_kamui_lib.c`, quatro arquivos de SDK de cache/interrupção/Sofdec), nenhuma de desenho. Faltam no link 6
símbolos do Ninja que não são `#pragma inline_asm` e sim arquivos `.src` em assembler (`njDirectDraw*.src`, `njSprite.src`,
`njDirectPointLoops.src`, `njLine3DKernels.src`, `njMem.src`, `njTexMemCopy.src`, `kmasm_kamui_lib.src`).

**Módulos `.src` (assembler) do Ninja:** `asm2c.py` agora também lê `sdk/ninja/*.src` (`njDirectDraw`, `njDirectDrawClip`,
`njDirectPointLoops`, `njLine3DKernels`, `njSprite`): `.EQU` substituídos, rótulos locais `?x` com o escopo entre dois rótulos
globais (o mesmo nome repete de rotina em rotina), um C por rotina exportada com o código alcançável a partir dela, sub-rotinas
internas (`BSR`, `JSR` para rótulo do módulo) com PR emulado por uma tabela de endereços de rótulos (`goto *`), `JSR` externo
resolvido pelo protótipo (de cabeçalho ou da definição em C) e `JSR @Rn` com vários destinos possíveis por comparação. Os arquivos
gerados (`src/gen/*_src.c`) não incluem cabeçalhos da árvore: declaram tudo com tipos do tamanho de registrador (a ABI no ARM é
a mesma). Fora: `kmasm_kamui_lib.src` (callback de FPSCR do Kamui), `njMem.src` (`njMemCopy8/16/32/SQ` são `memcpy` em
`sdk_shims_zeebo.c`) e `njTexMemCopy.src` (cópia por store queue para a memória do PVR: as texturas do port vão por GL).
**Sem oráculo de função para os `.src`**: só compilam para ARM.

Com isso o censo de link do residente não tem mais símbolo do jogo faltando: sobram só os 26 de libgcc (resolvidos no link final)
e os 3 de `zeebo_file_*` (em `platform/zfile_zeebo.c`, que o censo não linka). Censo de ARM: 7 falhas (`engine/dc/crash.c`,
`engine/dc/xmtrx.c`, `kmcopy_kamui_lib.c` e quatro arquivos de SDK de cache/interrupção/Sofdec).

**RAM fixa do DC e o primeiro link do residente.** Os endereços fixos de RAM do jogo (`0x8c...`/`0x0c...`) são só ~80 no código
(o resto está em comentários): `src/system/areas.h`, `modules/event/areas.h` e seis `#define` isolados (`garden.c`,
`movie_scene.c`, `track.c`, `card_warning.c`, `app_root.h`, `sg_sycf.c`). Passam por `ZA(a)` (`zeebo_prelude.h`): o endereço em
`zeebo_ram[16 MB]` (`.bss`, `heap_zeebo.c`), constante de link, então vale em inicializadores estáticos; as duas visões (P0 `0x0c`
e P1 `0x8c`) dão no mesmo byte. Onde o jogo converte entre as visões por máscara (`file_span.h`, `areas.h` `DEMO_AREA_BYTES`,
`loader.c` `overlay_callback`, `garden.c`, `pitfall.c`) o `ZEEBO` vira identidade. `ZA` é identidade no build do DC.
(Revisto abaixo: o bloco de RAM deixou de ser `.bss`.)
**Não resolvido:** `loader.c`/`garden.c` carregam *overlays* de código SH-4 do disco (`overlay_callback`): no port os módulos
estão compilados no residente e a instalação de overlay precisa de um substituto.

Duplicatas achadas por `ld -r` (o `nm` não vê): `njLine3DKernels.src` e `njDirectPointLoops.src` saem (o `engine/dc/line.c` e
`direct_points.c` da árvore são o C desses kernels), `sdk/runtime/modff.c` sai (fica o de `libm_zeebo.c`), funções `static` do
asm no Ninja mantêm o `static` no C gerado.

**Link do residente (`tools/zeebo/link_resident.sh`)**: os 865 objetos ARM + libgcc ligam sem símbolo indefinido (com 3 stubs
de `zeebo_file_*`): `.text` 6,3 MB, `.data` 228 KB, `.bss` 22,3 MB (16 MB de arena, 4 MB de heap), 0 instruções VFP. É um link
de verificação, sem ponto de entrada nem .mod: nada foi executado.

**O residente num .mod (`make game`, `build/zeebo/sa2g.mod`).** `arm_census.py` com `SA2_OPT="-O2 -ffunction-sections -fdata-sections
-fno-tree-vectorize -march=armv6 -mno-thumb-interwork"` compila os 3203 objetos em `build/zeebo/res` (menos de 5 min, -j4); com
`link_census.py` sai `resident_objs.txt`; o `Makefile` liga o applet (hello, EGL, zfile, AEE) com eles, `--gc-sections -u AEEMod_Load
-u AEEClsCreateInstance` (sem o `-u AEEMod_Load` o gc joga fora o ponto de entrada do módulo e o zeebx para em PC 0), e o
`elf2mod.exe` gera o .mod: **24,3 MB** (.text 1,87 MB depois do gc, .data 179 KB, .bss 22,2 MB). No zeebx o .mod carrega e o applet
do hello roda dentro dele (EVT_APP_START, 359 quadros em 6 s virtuais). O `main` do jogo só está referenciado
(`hello/game_entry.c`), **não é chamado**: o próximo passo é rodá-lo num fiber.

**O jogo roda num fiber (`hello/game_entry.c`) e o bloco de RAM é dinâmico.** `sa2g_start` (chamado no `EVT_APP_START`) aloca os
16 MB de RAM do DC com `MALLOC` e põe `main` num fiber de 1 MB; o tick do applet chama `sa2g_step` (troca para o fiber) e
`zeebo_game_yield` volta. O bloco não é mais `.bss`: o jogo distingue offset de ponteiro por "abaixo de `0x0c000000`"
(`relocate.c`, `player.c`), os endereços do módulo são baixos e o heap do BREW (`0x10000000` em diante) fica acima. Por isso `ZA()`
deixou de ser constante e os 9 inicializadores estáticos com endereço fixo (`scene`, `script`, `camlin`, `camset`, `mini_event`,
`fall`, `garden`, `pitfall`) guardam o offset (`ZA_OFF`, com `#undef ZA` em volta) e uma `zeebo_rebase_*()` soma a base no início
(`areas_zeebo.c`); `ZEEBO_REBASE(v)` faz a soma. O heap do jogo é o último 1/4 do bloco (`MEMORY_END` em `sbinit.c`), como no DC.
`sdk/shinobi/sg_sybt.c` (chamadas à ROM de boot) foi substituído em `platform_stubs_zeebo.c`; `ntutl`, `sg_dpldr`, `sg_ov.h` passam
por `ZA`. `tools/zeebo/cc_one.py` recompila um arquivo como o `arm_census` com `SA2_OBJ`/`SA2_OPT`.

**Primeiro resultado no zeebx:** o jogo começa (`game start=0`) e para em `syCblCheckCable` (`PDTRA`, `0xff800030`): é a primeira
das camadas de hardware do DC que o `main` toca. Também descobri que o `1ST_READ` não contém `modules/` (nenhum `scene.c`, `garden.c`,
`script.c`, `pitfall.c` entre os 865 objetos): são os programas/overlays que o jogo carrega do disco, e o port precisa ligá-los no
.mod e trocar a instalação de overlay (`loader_start_program`) por uma chamada estática.

**Camadas de hardware que ainda tocam endereços do SH-4/PVR/Holly** (lista por busca de endereços em `sdk/`): `sdk/shinobi`
(`sg_syCbl`, `sg_syRtc`, `sh4tmr`, `syCache`, `syChain`, `syIntChk*`, `syMmu`, `sySq`, `sy_g2_*`, `syhw`, `kdapi`, `mpdrv`,
`sg_exchk`), `sdk/ninja/*_kamui_lib.c` e `njSystem.c`/`njTexLow.c`/`njPalette.c`, `engine/dc/crash*.c`, `sdk/modem`, `sdk/network`
(`scif`, `uart`), `sdk/nexgen`. O SA1 as trata por inteiro (`zshinobi.c`, `zsys.c`, `zninjasys.c`, `zkamui.c`, `zthreads.c`, ~2600 linhas):
é o modelo a seguir aqui.

**Camada de plataforma, primeira passada (o boot chega aos arquivos).** `tools/zeebo/gen_hw_stubs.py` gera `src/zstubs_hw.c`: stubs
zerados (`long long f(void){return 0;}`, dados como vetores zerados do tamanho original) para os símbolos dos arquivos de
`ports/zeebo/hw_stubbed.txt` (os que tocam registradores do SH-4, do PVR, do Holly ou do AICA: 16 de `sdk/shinobi`, os 21
`*_kamui_lib.c`, os 149 de `sdk/sound`); o que o jogo precisa de verdade está à mão em `shinobi_zeebo.c` (cabo composite, `syTmr*`
sobre o relógio do BREW em contas de 1,28 us, `syChain*` com os tratadores de vblank rodados pelo tick do applet).
`link_census.py`/`arm_census.py` pulam as fontes de `replaced*.txt` e `hw_stubbed.txt`. Os símbolos vêm dos objetos de
`build/zeebo/hw` (compilados à parte: os stubs não se perdem ao apagar o objeto do residente).
Em `njSystem.c` os registradores (`SPG_STATUS`, `INT_STATUS`, `BUS_REVISION`...) viram palavras comuns sob `ZEEBO` (a esperas terminam),
`waitVsync` cede ao applet. `frame_wait`/`frame_wait_step` cedem a cada passada (`ZEEBO_YIELD`). `start_sound_driver` não baixa o
`manatee.drv` do ARM7: só aloca o `sound_work`. `rom_system_reload` não faz nada.
**Dois achados de GCC -O2:** `memcpy` de `sdk/runtime` (SH4ZAM para RAM do console) e `_builtin_strcpy`/`strcmp` viravam laço
infinito/recursão; `libc_zeebo.c` traz `memcpy/memmove/memset` simples, `machine.h` as comparações/cópias em laço, e `SA2_OPT` leva
`-fno-tree-loop-distribute-patterns`. Os `wide_*` do `sdk_shims` chamavam a si mesmos pelas macros de `engine/dc/port.h`.
**Depuração:** o applet não enxerga dentro do fiber do jogo; `ZEEBO_BOOT_NOTE(n)` (prelude) escreve no log o passo de `system_boot_init`,
`sbInitSystem` e `njInitSystem`, `zeebo_note` avisa laço de espera no relógio e `port_stop` registra o motivo (`SA2G STOP ...`).
**Estado no zeebx:** `system_boot_init` inteiro roda (20 passos, `sbInitSystem`, `njInitSystem`, som, texturas); `game_init` segue para
`text_fonts_load` e pede `SONIC2/efmsgfont_ascii24E.bin` e `SONIC2/b03_sne.mpb`: **faltam os dados do disco** no diretório do app.
Nada é desenhado ainda (`kmRender`/`kmFlipFrameBuffer` são stubs zero).

**Arena estática e programas em overlay.** `zeebo_ram` (16 MB) é o último `.bss` do módulo (`elf2mod_sa2.x`, seção `.zram`) e `ZA()`
é constante de link: os nomes que o jogo guarda em endereços fixos (`config/PROGRAMA/symbols.txt`) viram `zeebo_ram + offset` por
`--defsym`. O módulo não carrega em múltiplo de 32 (medido: o delta dos dados fica em 0x10 mod 32): os testes de alinhamento de 32
(`njInitMatrix`, `gdFsReqRd32`) não valem sob `ZEEBO`. Os 67 programas (`config/*/splits.txt`) não cabem no módulo (132 MB): cada um
é uma imagem `build/zeebo/ovl/<nome>.ovl` (`tools/zeebo/gen_ovl.py`), ligada para uma de duas regiões do residente (`zovl_prog`,
`zovl_area`, para as áreas Chao que rodam ao lado de CHAO) contra os símbolos do ELF do residente; `program_loader_zeebo.c` a lê,
soma o deslocamento do módulo às palavras absolutas (R_ARM_ABS32) e zera o bss. `loader.c` troca o head lido do disco pelo do
programa ligado. Imagens: 119 MB sem compressão (falta PRS). `tools/zeebo/build_game.sh` encadeia tudo (falta ele chamar gen_ovl).
**Biblioteca de backup (VMU)** fora (`sdk/backup` em `hw_stubbed.txt`): `buInit` ok, `buFindFirstFile` "sem arquivo", `buGetDiskFree`
grande, para `card_check` passar. **Store queues:** `SQ_ADDRESS` cai num anel (`sq_zeebo.c`), `QACR0/1` são palavras: o fluxo de
parâmetros do TA fica ali para um renderizador ler.
**Estado:** o boot passa por `card_check` e entra no desenho (`njDrawPolygon`, `njSetkmPointer`), que para em `_nj_listtype_` nulo: as
listas do TA (Kamui: `kmStartFrame`, `kmiDeviceExtension`) são stubs zero. O próximo passo é o renderizador: dar às listas o anel do
SQ e converter o fluxo do TA em GLES.

**Segmentos do módulo e relocação dos overlays.** O módulo carrega o segmento de código (text, rodata) e o de dados (data, bss, as
regiões, o bloco de RAM) com deslocamentos que podem diferir (medido: 0x10200 e 0x101f0 numa montagem, iguais noutra). Por isso o
`.ovl` (OVL3) classifica cada relocação: palavra absoluta para o lado de dados (soma o delta dos dados), palavra absoluta para o
código/rodata do residente (soma o delta do código) e `bl`/`b` da região para o residente (o deslocamento relativo muda pela
diferença dos dois). O limite é o início do segmento gravável do residente (`readelf -S`). O cabeçalho leva o endereço de `gdFsOpen`
como referência do lado do código. A seção `.head` entra primeiro na imagem (o head do overlay).
**Fila do TA.** `kmSetSystemConfiguration`, `kmRender`, `kmFlipFrameBuffer` e `kmDiscardVertexBuffer` são de `shinobi_zeebo.c`: as cinco
listas são faixas consecutivas de endereços falsos (0x10000000+) que `SQ_ADDRESS` mapeia no anel de `sq_zeebo.c`; `kmRender` entrega as
faixas a `zeebo_ta_submit` (ainda inexistente), `kmFlipFrameBuffer` recomeça as listas.
**asm2c:** chamada computada para alvo fora da lista de candidatos (`njSprite` empurra `njStartVertex*` e chama depois) agora chama o
ponteiro como função (r4..r7 de argumentos, r0 de retorno) em vez de `__builtin_trap`.
**Estado:** o jogo roda 10 s no zeebx sem parar (518 voltas), carrega e executa OTHERPRINT.PRS pelo overlay; nada é desenhado (falta o
leitor do anel do TA e a apresentação em GLES).
**Ponteiros de fila.** `SQ_PTR_OFFSET(sq)` (nj_km.h) devolve o deslocamento que um ponteiro de store queue representa (na DC, seus 26 bits
baixos; aqui, o lugar no anel): `njEndVertex`, `njPrintC` e `njDirectClipLit` o usam para devolver o próximo endereço da lista. Sem isso a
lista pulava para endereços de RAM. Os endereços falsos das listas ficam em 0x30000000 (0x10000000 é o heap do zeebx). **Os `.ovl`
dependem dos endereços do residente:** o alvo `ovl` do Makefile os gera de novo a cada `make game`; uma imagem velha dá deltas e chamadas
erradas (travamentos que mudam com o layout).
**Medido:** com listas sãs, a OTHERPRINT escreve ~40 palavras por quadro na lista translúcida (parâmetros do TA: fim de lista, vértices
com fim de strip). Nada os lê ainda.
**Primeira imagem do jogo.** `ta_zeebo.c` lê as listas do TA no `kmRender` (cabeçalhos de polígono 0/1/2 de cor, vértices com cor
empacotada, em floats ou por intensidade, tiras e sprites) e entrega triângulos em coordenadas de tela; `hello.c` os desenha em GLES com
projeção ortográfica 640x480 (`sa2z_draw_game`; o triângulo de demonstração só aparece antes do primeiro `kmRender`). Texturas ainda não são
lidas: um vértice texturizado usa a cor de base. Verificado no zeebx: o quadro da OTHERPRINT sai como um retângulo 511x480 de cor (30,0,0) entre
duas faixas pretas de ~65 px (`sa2g.gl.bmp`). Não validado: modificadores de volume, sombra, user clip, UV 16 bits, modo de cor
intensidade 2.
**Texturas.** `kmtex_kamui_lib.c` e `kmvertex_kamui_lib.c` (o contexto vira as palavras ISP/TSP/textura do polígono) rodam como estão; o que
elas pedem ao hardware está à mão em `shinobi_zeebo.c`: a memória de vídeo (`zeebo_vram`, 8 MB, alocador first-fit, `pSurface` é o
deslocamento), as cópias para ela e os registradores como palavras. `ta_zeebo.c` entrega lotes (estado do polígono + triângulos com UV);
`zeebo_ta_decode` lê a textura que o lote nomeia (ARGB1555/RGB565/ARGB4444, twiddled ou linear, com ou sem mipmap, VQ) para RGBA, e o
`hello.c` guarda GL textures numa cache por (palavra de textura, tamanho do TSP) validada por um hash dos texels. Fora ainda: YUV, bump e
paletas (cinza), UV de 16 bits em sprites só pelo caminho empacotado, blend por lista só aproximado. Verificado: o quadro da segalogo no zeebx
mostra "PRESENTED BY" e o logotipo SEGA texturizados (`sa2g.gl.bmp`).
**O heap do jogo estava fora da arena.** `sbinit.c` declarava `extern unsigned char *zeebo_ram;` (um ponteiro, do desenho antigo) enquanto
`zeebo_ram` é o array: `MEMORY_END` lia o primeiro word do array (0) e o heap ficava em 0xC00000, por cima de outros dados estáticos. Os travamentos
que mudavam com o layout, e o "heap broken" na carga de texturas, vinham disso. Corrigido (`zeebo_ram[]`); o jogo agora roda 1600 quadros no zeebx
(11 vezes menos instruções por quadro) e fica na tela de título, com "PRESS START BUTTON" piscando; logotipo, fundo e textos texturizados certos
em inspeção visual de 4 quadros (`--frames=N` + `sa2g.gl.bmp`). `FRAMES` do applet passou de 600 para 100000.
**Entrada.** `hello.c` lê o Z-Pad pelo IHID (todos os botões e os dois analógicos; o EVT_KEY só traz a cruz e poucas teclas) e o entrega a `pad_zeebo.c`, que
faz o papel de `pdInitPeripheral`/`pdExecPeripheralServer`/`pdGetPeripheral` (on/off/press/release como no Dreamcast; só a porta A0 tem controle).
`gen_hw_stubs.py` recebe agora a lista de arquivos à mão (`shinobi_zeebo.c`, `pad_zeebo.c`, `platform_stubs_zeebo.c`, `zstubs_sdk.c`, `sdk_shims_zeebo.c`).
No zeebx: `--teclas=MS:start`. Com Start o jogo sai do título e carrega a primeira fase (`stg13*`, `MINIMAL_*`, `E_*TEX`) e desenha o HUD.
`zasm_call` (zasm.h) deixou de travar em alvos que não são `modff`: chama o alvo como função (4 inteiros + 2 floats), o que destravou o
`njCnkSimpleTextureClip` → `njCnkSimpleTextureNearClip`. Em 120 s virtuais não há mais exceção ARM; a cena sai com texturas erradas (ver abaixo).

**3D: o que se sabe (aberto).** Na primeira fase o HUD e os ícones saem certos; o mundo 3D, não. Medido em `ta_zeebo.c` (a cada 50 quadros, `SA2G rows`): na lista
opaca de um quadro, 2039 linhas de 8 palavras têm o controle do vértice na palavra 0 (como o TA pede) e 2620 o têm na palavra 4, no desenho
`x, uv, y, z, controle, 0, cor, 0`. As duas formas vêm de escritores diferentes (a segunda não é o que o corpo `njCnkSimpleTextureD8` gera).
Dentro delas há coordenadas fora da tela (x = -13776) e o resultado é uma laje esticada com textura borrada. Tentei reordenar as linhas ruins e não
melhorou, então a hipótese de "só a ordem" está descartada; a causa provável é a matemática dos corpos Chunk (FTRV/FIPR com o XMTRX do SH4ZAM
em software, ou o par de registradores do FMOV com SZ=1). Próximo passo: rodar esses corpos no oráculo SH-4 contra o C gerado, com o vértice de
uma linha ruim como entrada. Também aberto: paletas e YUV (os dígitos do HUD saem ruído).

**Paleta.** `njPalette.c` escrevia a paleta em 0x005F9000|P2_BASE, que no Zeebo cai dentro do módulo (corrompe estáticos); sob `ZEEBO` ela é o
array `zeebo_palette[1024]` e o modo (`KM_PALETTE_*`) fica em `zeebo_palette_mode`. `ta_zeebo.c` decodifica as texturas de 4 e 8 bits por ela
(seletor nos bits 26-21 da palavra de textura). Compila e roda, mas **não** mudou os dígitos do HUD: as texturas que o primeiro quadro de
gameplay usa são RGB565/ARGB1555/ARGB4444 (inclusive uma 256x64 ARGB4444 linear, `14014500`), nenhuma com paleta; a causa dos dígitos em ruído
segue aberta (UV de sprite ou stride da textura linear são os suspeitos).

**Dígitos do HUD: o que se sabe.** A textura linear ARGB4444 256x64 (`14014500`) é o texto "PRESS START BUTTON / Original Game (c) SEGA" da tela de título
e sai legível (medido com um quadro cheio da textura): o decodificador de textura linear 4444 está certo. As texturas dos dígitos são outras e ainda
não identifiquei qual. A execução não é determinística em quadros (as teclas do zeebx são por tempo virtual), então a mesma contagem de quadros cai ora na
tela de título, ora na fase; para comparar quadros, fixar o momento pelo tempo, não por `--frames`.

**3D: o que o ring mostrou (aberto).** Na lista opaca de um quadro, após ~600 linhas de vértices bons vêm cabeçalhos de polígono de 64 bytes
(controle `808000ae`: intensidade, offset, textura) e, depois deles, vértices cujo x, y, z são do **espaço do modelo** (-3.9, -5.8, -0.03), sem a
projeção; o texto dos dados é de float de normal/uv, não de cor. Ou seja, o caminho com iluminação (os corpos `njCnk*Env*`/`njLtSrcs3`) está
mandando o vértice ao TA sem transformá-lo, ou a transformação (FTRV com o XMTRX do SH4ZAM em software) devolve a entrada. Corrigido de passagem: a
cor de face de um cabeçalho de 64 bytes está nas palavras 8 a 11 (as 4 a 7 só no de 32). Próximo: checar o XMTRX (`zasm_xmtrx_load/store` e a
carga da matriz em `njSetMatrix`/`njCnkSetMatrix`) com um vértice conhecido.

**XMTRX medido.** `zasm_xmtrx_load` conta cargas (`zasm_dbg_*`, relatório `SA2G xmtrx loads` a cada 400 quadros): milhares de cargas por execução e nenhuma
com a matriz toda zero ou identidade. A hipótese "o XMTRX chega vazio" está descartada; sobra a ordem da matriz (coluna x linha) na carga, ou os
corpos de iluminação (`njLtSrcs3`: FIPR/clamp), para o vértice sem projeção e a intensidade negativa (-0.54) vistas no ring.

**Lista sem buffer.** `njInitVertexBuffer` dá a uma lista sem buffer só 100 palavras (`NOBUF_WORDS`): no Dreamcast os polígonos dela vão direto ao TA, cuja
FIFO aceita qualquer volume. O stand-in reservava 100 palavras e o jogo escrevia 112 mil (0x1b7a0) por quadro, por cima das listas seguintes (era o
"overflow" medido por `SA2G TA list overflow`). Agora uma lista habilitada com menos de 0x1000 palavras ganha um trecho de 0x40000 do ring. A cena
mudou (superfícies cinzentas de estrada onde havia ruído), mas o 3D continua errado; o relatório de overflow ficou ligado.

**Experimento: ordem dos pares do FMOV (descartado).** Gerei os 81 corpos de novo com a convenção oposta para `FMOV DRn` com SZ=1 (carga e
escrita naturais, `FRn` no endereço baixo) e rodei a mesma cena: a imagem muda, mas continua uma laje esticada sobre fundo preto, e a contagem de
parâmetros desconhecidos do leitor do TA é a mesma. A convenção do qemu/oráculo (`FRn+1` no endereço baixo) fica. Em `SA2G TA unknown ctl` o
primeiro desvio é um float lido como controle logo depois de linhas `x, uv, y, z, controle, 0, cor, 0` e de um cabeçalho de 32 bytes normal
(`8080008b`); o leitor perde o passo em algum ponto antes e não sei onde.

**Quem escreve as linhas ruins (rastreado).** `SQ_ADDRESS` (nj_km.h) virou `zeebo_sq_address(addr, __FILE__, __LINE__)` (sq_zeebo.c) e guarda, por linha de
8 palavras do ring, quem abriu a escrita; o relatório `SA2G first bad row` diz de quem é a primeira linha que não é cabeçalho nem vértice
(controle na palavra 4). Resultado: é `gen/njDirectClipLit.c:268`, o desenho "direct" iluminado (`njDirectDraw_src.c`), que escreve
`[x, uv, y, z, w4, -, cor, -]`. (A medida anterior de "linhas ruins" contava cabeçalhos com lixo velho na palavra 4; a nova ignora cabeçalhos.)
Nesse corpo o vetor lido por `FMOV @R9+,DR4/DR6` e a matriz só fazem sentido (FR7 = pad, trocado por 1.0 para o FTRV) se `FMOV DRn` com SZ=1
for natural (mem[0] em FRn); com a convenção do qemu (mem[0] em FRn+1) o vetor sai (y, x, pad, 1). Gerei os 81 corpos com a convenção natural e
refiz o ciclo completo (census e programs, que na primeira tentativa faltaram e invalidaram o teste): as linhas ruins continuam e aparecem
infinitos (ff800000/7f800000) no primeiro vértice direct, então a troca sozinha não basta: o `FTRV` do corpo usa `_zf1` (cópia do XMTRX do
SH4ZAM, ordem coluna) e a matriz que o jogo carrega para o desenho direct pode estar vazia nesse ponto. Voltei aos corpos do qemu.
Observação de contexto: o quadro de "gameplay" tem "Press Start Button" por cima, o que é o modo demo do título (o jogo carrega `stg13`, a estrada
Radical Highway, sozinho depois de um tempo parado); ainda não confirmei que o Start do `--teclas` chega a levar ao menu.

**Entrada no zeebx (corrige uma conclusão anterior).** `zeebx run --teclas=MS:nome` entrega **teclas AVK** (EVT_KEY), não botões do Z-Pad: aceita
`up down left right select ok confirma star pound clr`, dígitos e códigos `0x....`; `start`, `b1` e afins eram aceitos sem aviso e não
chegavam ao IHID (nenhum evento de botão; medido com `SA2Z hid event`/`SA2G hid bits`). Por isso o "Start leva à fase" do registro anterior era o **modo demo** do
título (o jogo carrega `stg13` sozinho depois de um tempo). Para apertar Start no applet usar `--teclas=MS:0xe036` (AVK_SOFT1, que
`sa2z_key_bits` mapeia em Start); `select` vira A. Com Start entregue (`SA2G pad press 8`), o título escurece (fade) e os arquivos de menu carregam
(`storyMain`, `newMenu`, `fileSelect`, `screenEffect`), mas até 2400 quadros (71 s virtuais) o menu não aparece: o título fica escurecido.
Esse é o próximo bloqueio, antes do 3D da fase.

**Menu principal visível (ordem das listas translúcidas).** Depois do Start o título passa por `STEP_CARD_WARNING` (sem cartão: `save_warning_create`) e o `A` (`select`)
o dispensa; o menu abre. Os rótulos não apareciam: a textura `04079100` (ARGB1555 linear, 256x32, "Single player mode") decodifica certo (quadro cheio
com `SA2Z_DEBUG_TEX`), mas o jogo conta com a **ordenação automática da lista translúcida do TA** (mais longe primeiro, pelo 1/w) e o renderizador desenhava na ordem
de envio, de modo que os painéis grandes cobriam os rótulos. Agora cada lote guarda o maior 1/w e o desenho põe os lotes opacos/punch como vieram e os
translúcidos do mais longe ao mais perto (empate: ordem de envio). Resultado medido por visão: "1P PLAY", "EXTRA", "OPTIONS", "HOME PAGE" e a legenda "Single player mode"
legíveis. Provável efeito também nos dígitos do HUD. Falta: teste de profundidade para o opaco (3D), que usa o Z-buffer do TA.

**Teclas AVK sem soltura.** O zeebx (e o shell) mandam `EVT_KEY_PRESS` (0x100) e `EVT_KEY` (0x101) e **nenhum** `EVT_KEY_RELEASE`: a tecla ficava "apertada" para sempre
e o jogo só via a primeira borda (o Start do título e o A que dispensa o aviso; depois, nada). `zpad_key` agora segura a tecla 4 chamadas do servidor do pad (um
toque) e solta; a borda `press`/`release` dura até o próximo quadro renderizado. Medido: `SA2G new menu press 4` e o menu abre a sinopse
(`arasujiSonic.PRS`). Também entrou o teste de profundidade (1/w do TA, bits de comparação e de escrita do ISP) e z nos vértices (`ta_pos` com 5 floats: x y z u v).

**Fase real alcançada; HUD: textura dos dígitos.** Com `--teclas=16000:0xe036,22000:select,34000:select,46000:select` o jogo vai do título ao aviso de cartão, ao menu,
ao "STORY SELECT" (HERO/DARK, legível) e ao primeiro estágio (`stg13`, cidade; os `e00xx.prs` de evento não estão no disco extraído e o jogo segue). Em
jogo o 3D ainda sai errado (laje esticada) e os números do HUD em ruído. Uma folha de contato das 64 primeiras texturas do quadro (`SA2Z_SHEET`)
mostra fachadas, tijolos e telhas **corretos**: a decodificação de textura mip/VQ está certa para o cenário. Os dígitos são lotes de 6 vértices, cada um de 16x16 px com uma textura própria de
32x32 ARGB4444 **VQ** sem mip (`0x50000500`, `0x50000640`, 2560 bytes de passo na VRAM: codebook de 2048 mais 256 índices). O conteúdo da VRAM é de codebook de 4444 no começo
e índices plausíveis em +2048, e a decodificação sai com blocos de 2x2 repetidos (linhas em pares) e quase tudo opaco: não é um glifo. Quatro variantes de ordem
(x/y no texel do codebook e no índice) não ficam legíveis. Como o texto do jogo é gerado em memória (`NJD_TEXATTR_TYPE_MEMORY`) e recomprimido por `reload_vq` /
`quantize_channel` em `kmtex_kamui_lib.c` (o codebook e os índices são calculados pelo C do jogo), o defeito provável está nessa recompressão
(`NONMATCHING` guardado), não no leitor do TA. Próximo: reduzir `reload_vq` a um caso (um texel branco) e comparar a VRAM.

**HUD: `kmiVQalloc`.** Os dígitos do HUD vêm de `CONSOLE.PRS` (índices 5000-5010 de `console_texlist`), 11 PVRT 32x32 ARGB4444 *small VQ* prontos (nada de
`reload_vq`). `njConvertSmallVQToMem` escreve o codebook em +0 e os índices em +0x800, e o alocador original empacota 8 texturas por página de 0x1000 para
dividir o vão. O `kmiVQalloc` do port dava só `dwTextureSize` (512), então cada textura vizinha sobrescrevia o codebook/índices da outra. Agora reserva +0x800.
Medido: score, tempo e vidas legíveis no quadro da fase. (Diagnóstico por subagente; simulação com os dados reais do PVM: 0 de 11 dígitos diferem do isolado.)
Notas dos estudos: o run NÃO termina em ~121 s (era o `--seconds` da execução); o jogo segue na fase até o limite. Faltam 59 `SONIC2/EVENT/e00xx.prs`.
Backlog: fog, sombras (volumes modificadores), render-to-texture, YUV/bump e som são zero-stubs (relatório em docs a atualizar).

**FMOV DRn natural (corrige o experimento descartado acima): o 3D da fase aparece.** `asm2c.py` agora carrega/escreve os pares SZ=1 na ordem natural
(primeira palavra da memória em FRn, não em FRn+1) e os 50 corpos de `gen/` foram regerados (sem o `njInitMatrix.c` extra que a ferramenta produz).
Evidências: o `shz_xmtrx_load_4x4` do SH4ZAM carrega matriz coluna-maior com `fmov.d @r,xd0..xd14`, e o `.src` do desenho direct lê
`NJS_DIRECT_VERTEX` (px,py,pz,...) com `FMOV @R9+,DR4/DR6` para alimentar o FTRV. Medido (subagente, mesma cena de 3300 quadros): relatórios `SA2G ta unknown`
de 10 (até 0x4243f) para 0; vértices por quadro de ~0xdd0 para ~0x7458; quadro do GL: rua em perspectiva de City Escape, prédios, carros, anéis, HUD.
A conclusão anterior ("descartado") vinha de um ciclo de reconstrução incompleto (suspeita; não reexecutei o estado antigo). **Não confirmado em SH-4 real**;
o QEMU implementava a ordem oposta: `tests/sh4/qemu-sh4.patch` agora tem os FMOV de memória (`@Rm`, `@Rm+`, `@(R0,Rm)`, e os stores) em ordem natural (`gen_load/store_fpr64_mem`; a aritmética DRn não muda) e `gen_insn_oracle.py` regenerou `insn.c`. Oráculo completo com o qemu refeito: 11 casos, 0 diferenças (insn 8569 valores, cnkvertexv 2484).
Resta: uma faixa diagonal azul/vermelha esticada (canto superior esquerdo), Sonic ausente e bolhas de flare grandes; o quadro ainda tem "Press Start Button" por cima.

**Faixa diagonal e Sonic ausente: o vertex buffer do Chunk (`_nj_vertex_*.sq`).** Os cinco `njCnkModel{E,EM,S,SM}.c` e `njCnkModifier.c` apontavam `.sq` para
`SQ_ADDRESS(buf)`, que no Zeebo é uma palavra do anel do TA (`zeebo_sq_ring`); sem flush da fila de stores (o `asm2c` descarta PREF/OCBI) as entradas projetadas
nunca chegavam ao buffer real e os triângulos liam coordenadas de modelo (vértices em torno de (0,0), z fixado em 0). Agora, sob `#ifdef ZEEBO`, `.sq = (Uint32 *)buf`.
Medido (subagente + minha reconstrução): a faixa azul/vermelha sumiu e o Sonic aparece no centro da pista. Não verificado: as variantes ponderadas/indexadas (VNNF, VI).
Restam: bolhas translúcidas azuis grandes, e "Press Start Button" por cima (modo demo?). Oráculo SH-4: qemu corrigido para a ordem natural do FMOV,
11 casos, 0 diferenças (ryzen; o qemu antigo não foi reexecutado, então não há número "antes").

**Correção: o "gameplay" anterior era o demo do título; agora há gameplay real.** Os modos de jogo (hex) 9/a são DEMO/DEMO_RUN (o "Press Start Button" por cima é do demo), e Start no estágio
voltava ao menu. A história real passava pelo modo 7/8 (EVENT) e caía de volta no menu: os arquivos de evento guardam **endereços absolutos do Dreamcast** como
ponteiros (texlist e mensagens na faixa `0x0cbc…/0x0cbd…`, cena em `0x0c60…`), que não apontam para a RAM do port. `modules/event/loader.c`, sob `#ifdef ZEEBO`:
`zeebo_rebase_texlist()` (cabeça, `->textures` e `filename` via `ZA()`) e `zeebo_rebase_words()` (toda palavra alinhada dentro do vão do próprio arquivo; roda na cena,
base `0x0c600000`, e no banco de mensagens, `0x0cbd0000`); `read_scene()` agora é chamado antes de `scene_directory()`. Heurística conferida no host só para e0350 e `evmesH1` (466 e 472
acertos, sem falso positivo evidente); outros eventos podem ter falso positivo. O evento 350 é o do menu (`MENU_EVENT`) e voltar ao menu depois dele é normal.
Medido (reconstrução limpa, chaves alternadas Start/A a cada 1,5 s): modos c, 7, 8, e, **4 e 5 (STAGE)**; quadro: City Escape com HUD, Sonic no trilho, "Brake" no canto
(prompt de contexto), sem "Press Start". Não verificado: quanto tempo a fase roda, jogabilidade, outros eventos, filmes `.sfd` e áudio.

**Fase real: estabilidade e perfil (subagentes, zeebx).** *Soak:* 600 s virtuais (3092 quadros, ~5,2 fps de média) em City Escape, sem trap, travamento nem esgotamento de heap
(`parou: retornou 0` só no fim, 2216 bytes de heap em uso); modos 0,2,d,15,16,c,7,8,e,4,5 e fica em 5; Sonic anda e agarra o trilho, anéis/placar/tempo avançam
(5→15 anéis, tempo 9→27 s no jogo). Anomalias: `TA list overflow, list 0` (6x, ~40,5 mil palavras contra 40000 reservadas), comandos TA desconhecidos
(`0, 150, 152, 1f4, 2ee, 456, 4ce`), 392x arquivos de evento/filme ausentes (`e?.sfd`, `e?.prs`), muitas chamadas GL (`TexParameterx` 11,2 M).
*Perfil:* o relógio do convidado é determinístico (instruções/528 por µs); sem profiler de função no zeebx, medi fases no applet com `GETUPTIMEMS` (1 ms = 528 mil instruções).
Por quadro de fase: ~960 lotes, 30,7 mil vértices, ~58 M instruções; o passo do jogo gasta ~94 ms (~2,7 ms por mil vértices, ~1400 instruções por vértice: soft-float dos corpos
Chunk gerados é o suspeito, não medido por função), `zeebo_ta_submit` 13 ms, desenho 77 ms. O hash FNV de texels por lote respondia por 73 ms; agora cada textura é
conferida uma vez por desenho (`stamp`/`drawframe` em `hello.c`): total ~184 → ~117 ms por quadro (5,4 → 8,5 fps no zeebx, que não mede o custo GL no aparelho). Próximas, por valor:
corpos de vértice Chunk à mão (25-40 ms), culling (8-10 ms por 10% de vértices), `put()` do TA (4-6 ms), hash→carimbo de upload (10 ms). Não validado no Zeebo real.

**Lista do TA e estado GL.** O jogo dá à lista opaca só o padrão de 100 palavras (`NOBUF_WORDS`) e escreve 0x40658 palavras por quadro; a reserva fixa de 0x40000 transbordava para a fatia da lista seguinte
(daí o `TA list overflow` e os "comandos desconhecidos": na verdade o leitor lia dados da lista vizinha como comando; os `0,150,152…` do relatório eram as palavras `u00..u39` do dump, não ids).
`kmSetSystemConfiguration` agora soma as listas dimensionadas e reparte o resto do anel de 0x100000 palavras igualmente entre as sem tamanho. Medido: sem overflow e `ta unknown 0`
em todos os dumps (antes 48) — correlação entre execuções, sem rastreio da escrita. `hello.c` guarda o estado GL e só chama quando muda, e funde lotes vizinhos contíguos de mesmo estado:
`TexEnvx` 1,82 M → 3,3 mil, `DepthFunc/Mask` 1,85 M → 3,3 mil, `Enable` 2,0 M → 37 mil, `DrawArrays` 1,85 M → 1,63 M; `TexParameterx` ainda 1,79 M e `BindTexture` 1,49 M (mesma textura com tsp diferente).
Identidade da imagem: teste em processo (removido), mesmo quadro TA com e sem cache/fusão, `glReadPixels` em 8 quadros: 0 bytes diferentes. Tempo por quadro não medido.

**Kernels Easy do Chunk à mão (`njCnkEasyVertex{V,V1,VD8,VN,VN1,VND8}`).** Seis corpos escritos à mão em `ports/zeebo/src` (um corpo inline comum, `cnk_easy_kernel.h`: matriz lida uma vez,
sem `_zr/_zf0` zerados nem cópia do XMTRX, luz girada uma vez por chamada) no lugar dos gerados; `asm2c.py` pula os `sdk/ninja/X.c` que têm `ports/zeebo/src/X.c`. Oráculo SH-4 (`cases/cnkeasy.c`, 2520 valores,
12 por kernel, contra os `.o` reais do SH-4 no QEMU): 0 diferenças com tolerância de 32 ulps (as 4 diferenças a 16 ulps eram x/y de tela, soma de termos perto de 300 que cancela a ~14; SH-4 trunca, o host arredonda; a palavra D8 é bit a bit).
Todos os 12 casos do oráculo passam, mas só rodando um de cada vez (rodadas paralelas dividem `/tmp/sh4oracle` no ryzen). ARM, `-Os`: V/V1/VD8/VND8 221→142-144 instruções, VN/VN1 338→236.
**Ganho de velocidade: não medido, e a medida grosseira não mostra nada**: o número de disparos de timer em 300 s virtuais ficou em 2686 (antes 2683) e o quadro de fase é o mesmo; ou esses seis kernels não
são o grosso do passo do jogo, ou o custo está em outro lugar (próximo passo: contar vértices por tipo de lista Chunk em City Escape e cronometrar por fase com o `GETUPTIMEMS` do perfil). Não feitos: VNNF, VNX, VNX1, SHV, SHVN, VI.

**Perfil real da fase (amostragem de PC no zeebx, build à parte).** 114 G instruções amostradas em modo 5 (31-300 s virtuais; JIT em fatias de ~1000 instruções, PC e LR por parada; ferramenta e
simbolizador em `~/.hermes/cache/scratch/sub_prof/`, patch `pcprof.patch` para `zeebx-emu-copytex`, não comitado). **Soft-float de libgcc = 81% das instruções**: `__aeabi_fadd` 26,8%, `__mulsf3` 24,3%, `__divsf3` 15,6%,
`__nesf2` 5,6%, comparações ~7%; `zeebo_ta_decode` 9,0% (decodificação de textura para o hash/cache), `list` 2,6%, `sa2z_tick` 2,3%, `sqrtf` 1,6%, `put` 1,3%. Quem chama o soft-float (LR):
`njDirectDrawD8` 27,9 M das 91,6 M de amostras, `sqrtf` 26,8 M, `njDirectDrawD8Clip` 4,2 M, `put` 2,9 M, `njCnkSimpleVertexVN` 2,8 M; os kernels Chunk Easy ficam em 0,13% (por isso a troca anterior não rendeu).
Alvos: o desenho direct (`njDirectDraw*` do land da fase: `world_land_draw_entries`), `sqrtf`/FSRRA, `zeebo_ta_decode`. Ressalvas: o JIT só para em fim de bloco (viés para entradas de helper); a contraprova com o interpretador foi só
em outra janela (carga); não confirmei qual fase é; só instruções, sem o custo do GL no host.

**FSRRA e sqrtf rápidos: +44% de disparos de timer.** `zasm_rsqrt()` (`zasm.h`): semente por truque de bits inteiros mais dois passos de Newton, sem divisão (entrada <=0, inf ou nan cai em `1/sqrtf`);
`asm2c.py` `op_FSRRA` emite `zasm_rsqrt(x)` e os 14 `gen/*.c` que usavam `1.0f / zasm_sqrt(x)` foram trocados por sed; `libm_zeebo.c` `sqrtf` = `x * rsqrt(x)` com três passos
(antes 4 iterações de divisão e ajuste de ulp). Medido na fase real (mesma lista de teclas): 2686 → 3862 disparos em 300 s virtuais. Quadro final conferido por visão (cena coerente).
Não verificado: oráculo SH-4 nos casos de FSRRA (o FSRRA do SH-4 também é aproximado), `libm_test.c` (o sqrtf agora tem ~1-2 ulp, não "dentro de 1 ulp"), denormais, e o fluxo de vértices do TA não foi comparado por hash.
Pendente do mesmo perfil: corpos `njDirectDraw*`, `zeebo_ta_decode` (9%), `list`/`put`.

**Correção do sqrtf/FSRRA rápido (verificado no host e no oráculo).** A versão do commit 6537979 errava: `sqrtf` até 2 ulps (o comentário dizia 1), denormais muito errados (`sqrtf(1.4e-45)` dava 6.2e-26, certo 3.74e-23),
10337 quadrados exatos k² não voltavam k, e `zasm_rsqrt` tinha erro relativo 4,7e-6 (pior que os ~2^-21 do FSRRA do SH-4) e errava denormais. Agora: `zasm_rsqrt` com três passos de Newton e denormais escalados por 2^48
(resultado por 2^24); `sqrtf` com a mesma escala, três passos e uma correção de Heron sem divisão. Medido (gcc -O2 x86 SSE, 20 M amostras aleatórias): `sqrtf` máx 0,76 ulp, 0 quadrados exatos falhando (k<5e6), `libm_test` 1 ulp;
`zasm_rsqrt` erro relativo máx 1,48e-7 (2^-22,7); casos 0, ±0, denormais, inf, nan, -1 corretos. Oráculo SH-4 `insn` (regerado: o FSRRA estava velho como `1.0f/zasm_sqrt`): 8569 valores, 0 diferenças.
Não verificado: o FSRRA isolado (o oráculo só usa entradas positivas em grade de 1/64), os outros casos com sqrt (meshsearch etc.), FMA em outros alvos, e uma reconstrução ARM com a versão corrigida.

**Segunda rodada de otimização: 3862 → 4433 disparos (+14,8%).** Reperfil (soft-float ainda 52%: `__aeabi_fadd` 21,6%, `__mulsf3` 21,3%; chamadores `njCnkSimpleVertexVN` 16,0 M,
`njDirectDrawD8` 14,5 M, `njCnkSimpleTexture` 10,0 M, `njCnkSimpleVertexVNNF` 8,3 M; `zeebo_ta_decode` 10,7%, `tw_index` 7,5%). As decodificações completas de textura acabam por volta do quadro 1670 (250 no total):
`tw_index`/`texel16` são custo de carga; o custo contínuo é o hash de detecção de mudança. Mantido: `tw_index` por espalhamento de bits (sem laço por bit), hash lido em palavras de 32 bits quando alinhado, e cada entrada do cache de textura guarda
`zeebo_vram_serial` (já incrementado por `kmiCopyToFrameBuffer`): textura não paletizada não é re-hasheada enquanto o serial não mudar (reconferência forçada a cada 120 desenhos); paletizadas (formatos 5 e 6) sempre re-hasheadas
(`njPalette.c` escreve a paleta fora do serial). Verificação: o hash do fluxo de vértices do TA nos primeiros 68 de 164 quadros é idêntico ao da base (depois diverge por dependência de tempo do jogo); quadro final correto por visão.
Rejeitado: trocar `__mulsf3/__addsf3/__divsf3` e conversões da libgcc por C inteiro (igual ao hardware bit a bit em 20 M casos de host, mas a fase rodou mais devagar: 3546 contra 3994). Não feito: `njDirectDraw*` (o D8 gerado já está enxuto: ~15 multiplicações e 11 somas por vértice),
`put`/`list`. Próxima alavanca: portar à mão `njCnkSimpleVertexVN`, `VNNF` e `njCnkSimpleTexture`. Não testado: outra fase com streaming de textura (o serial supõe que só `kmiCopyToFrameBuffer` escreve textura não paletizada).

**Kernels Simple do Chunk à mão (`njCnkSimpleVertex{V,V1,VD8,VN,VN1,VND8,VNNF}`, `njCnkSimpleTexture`, `cnk_simple_math`).** Oráculo SH-4 (`cases/cnksimple.c`, 22448 valores): 0 diferenças a 32 ulps (flutuantes estritos até 22 ulps; as
marcas `f_pt/f_nrm/f_scr/f_spec` ganharam piso absoluto no cabeçalho do caso, `oracle.py` sobrevive a fluxos que perdem o passo); mutação (inverter a comparação da textura: 6488 diferenças; a contagem do VN: 1) mostra que o caso pega erro. Os 12 casos antigos
passam, um de cada vez. ARM dinâmico por vértice (qemu-system-arm): V/V1/VD8 −4%, VN/VN1 −13%, VND8 −7%, VNNF −3 a −8%, Texture −34 a −45%; tamanho −17 a −37%. Medida na fase no zeebx: 4433 → **4457** disparos (+0,5%, na prática nada: o soft-float da libgcc já era
quase o mínimo para essas contas, e as contas fundidas inteiras custaram mais). Quadro final correto por visão. Não verificado: tempo no aparelho, VNX/VS4/VS5/VI e `njDirectDrawD8` não tocados.

**Áudio e FMV: pesquisa e decodificador ADX.** `docs/zeebo/AUDIO-FMV-PLAN.md` (relatório) e `ports/zeebo/audio/` (`adx_dec.c/.h` só com inteiros, 3,2 KB, sem malloc nem libm, laços e leitura em fluxo; `run_tests.py` compara 20 casos de arquivos reais do disco
com uma referência Python independente, byte a byte). O decodificador do jogo (`sdk/sofdec/adx_dcd3.c`, float com 16 bits fracionários) casa em 98,7% das amostras e o resto em ±1 LSB. Dados: 137 ADX de música (330 MiB), voz AFS 74/71 MiB, SFX em SE_*.PRS/MLT/MPB, 10 SFD (159 MiB).
Recomendação: mixer por software (ADX → PCM), SFX por amostra em tempo de execução (bancos SMLT v2, o driver difere do SA1), FMV pulado primeiro (o stub devolve "terminou") e depois reencode 320x240. Esforço estimado: música+voz ~10 dias; com SFX ~24-29; com FMV ~32-38. Nada rodou no Zeebo; tempos de ARM são estimativas.

**Áudio, primeiro caminho: BGM por `ADXT_*` sobre IMedia/MP3 (`src/zaudio_zeebo.c`, `platform/zaudio_zeebo.c`).** Os 15 stubs `ADXT_*` que o jogo chama (`Init/Finish/EntryErrFunc/Create/Destroy/SetAutoRcvr/SetSvrFreq/SetOutVol/GetOutVol/StartFname/StartAfs/Stop/Pause/GetStat/GetTime`; as demais ADXT_* seguem stub) saíram de `zstubs_hw.c`. O lado do jogo (tipos do tree) implementa a API da CRI; o lado do BREW (`platform/`, cabeçalhos do SDK) só expõe chamadas C simples (`zmedia_play/stop/stat/pause/volume/time_ms/exists`), pelo mesmo motivo de `zfile_zeebo.c`. `StartFname("X.ADX")` procura `<cwd do gdFs>/x.mp3` (e `x_lp.mp3`, o trecho do laço, tocado sem fim ao fim do primeiro pelo aviso `MM_STATUS_DONE`; convenção do SA1) e toca no IMedia direto do arquivo (o DSP decodifica). `GetStat` devolve PLAYING enquanto a mídia toca, PLAYEND no `DONE` (sem `_lp`), STOP depois de `Stop` ou sem MP3; DECINFO/PREP não aparecem. `GetTime` em ms (escala 1000) do relógio da plataforma menos o tempo em pausa (não é a posição do DSP). `SetOutVol` (décimos de dB, -999 = mudo) vira 0..100 por curva de meias de 6 dB. Vozes (`StartAfs`) ainda não tocam: mostram PLAYEND na hora. `zeebo_gdfs_cwd()` novo em `gdfs_zeebo.c`; `hello.c` chama `zaudio_init(shell)` no `EVT_APP_START`. Os MP3 ficam em `build/zeebo/sonic2/` (minúsculos, fora do git), copiados de `~/.hermes/cache/scratch/sub_bgm/out/` (`title`, `c_escap1`, `c_escap1_lp`, `item_get`).
Verificação (zeebx, City Escape, lista de teclas de `sub_prof`, `--dump-audio`): WAV de 299,96 s, 44,1 kHz estéreo; o log mostra `title.mp3` aberto aos 16,6 s e `c_escap1.mp3` aos 33,2 s (a faixa anterior é parada e liberada antes); RMS 2810-6100 e pico 32767 por janela de 10 s entre 10 s e 100 s, 0 antes (boot) e depois de 100 s (a lista de teclas termina com o jogo em pausa: 20 Pause/19 Resume chegaram ao IMedia). RMS total ~2830 (amostrado). `tempo:` 4457 (igual à base). Censo: 0 definido duas vezes; os nomes novos sem definição no residente são os `zmedia_*` e `zeebo_gdfs_cwd`, que vêm do applet. Não verificado: comportamento do DSP real (um decodificador MP3 só; latência; Pause/Resume no aparelho), a troca para `_lp` (a fase não chegou ao fim da faixa em 300 s), a emenda do laço, `GetTime` contra o que o jogo espera (`music_time`), dois MP3 ao mesmo tempo, o pico 32767 (clipping dos MP3 do irmão ou do mixer do zeebx: não separado), jingles (`item_get`) e fades em jogo longo, a fila `music_play_next`.

**Áudio: conversão ADX→MP3 das faixas da fase e do menu (ryzen).** `City Escape` normal usa `c_escap1.adx` (`modules/stg13/city_escape.c:54`; `c_escap2/3` por `music_change.c`; o demo usa `t9_sonic.adx`), título/menu usa `title.adx`
(`title_screen.c:55`, `fake_title.c`); cadeia: `music_play_or_defer`/`music_play_name` → `music_start_pending` → `ADXT_StartFname` (`src/sound/adx.c:245/258`), nomes em minúsculas. Receita do SA1: `ffmpeg -c:a libmp3lame -b:a 128k -ar 44100 -ac 2`, e
`x_lp.mp3` com `atrim` nos pontos de laço (amostras a 32 kHz; `C_ESCAP1` 248544..4149477 de 4153172). Medido contra o decodificador ADX de host: duração ±0,5 ms, correlação 0,989-0,995, RMS 0,95, SNR 16-19 dB
(MP3 e reamostragem 32→44,1→32, não isolados) — `tools/zeebo/verify_bgm_mp3.py`. Tamanhos: C_ESCAP1 2,08 MB (ADX 4,67), TITLE 0,34, ITEM_GET 0,08; os 137 ADX: 158 MB a 128 kbps só faixas inteiras (270 MB com `_lp`), 119/203 a 96 kbps, 79/135 a 64 kbps.
Atraso do codificador 1105 amostras (576+529): o decodificador do Zeebo pode não honrar o cabeçalho LAME, e o laço não cai em fronteira de quadro (por isso o arquivo `_lp` separado, ~35 ms mais longo que o esperado). Não testado: DSP real, mono 22,05 kHz, laço contínuo.

**Áudio: primeiro caminho no jogo (`ADXT_*` sobre IMedia).** `src/zaudio_zeebo.c` implementa 15 `ADXT_*` (Init, Finish, EntryErrFunc, Create, Destroy, SetAutoRcvr, SetSvrFreq, SetOutVol, GetOutVol, StartFname, StartAfs, Stop, Pause, GetStat, GetTime;
os stubs saíram de `zstubs_hw.c`), e `platform/zaudio_zeebo.c` toca o MP3 direto do arquivo pelo IMedia (o DSP decodifica): `x.mp3` uma vez e depois `x_lp.mp3` em laço (convenção do SA1). `StartFname("X.ADX")` procura `<cwd do gdfs>/x.mp3`;
`GetStat` = PLAYING enquanto toca, PLAYEND ao fim (sem `_lp`), STOP após Stop ou sem MP3; `GetTime` em ms do relógio da plataforma menos o tempo em pausa; volume em décimos de dB → 0-100. Vozes (`StartAfs`) ainda dizem PLAYEND de imediato; SFX (`sd*`) intocados.
Prova (zeebx `--dump-audio`, fase real, `tempo:` 4457 inalterado): WAV de 299,96 s, 44,1 kHz estéreo; `title.mp3` abre aos 16,6 s e `c_escap1.mp3` aos 33,2 s; RMS 2810-6100 por janela de 10 s entre 10 e 100 s, pico 32767; silêncio antes de 10 s e depois de 100 s (fim da lista de teclas). Os MP3 ficam em `build/zeebo/sonic2/` fora do git.
Não verificado: DSP, latência e pausa/retomada no aparelho; troca para `_lp` e a emenda do laço (a fase não chegou ao fim da faixa); `GetTime` contra o que o jogo espera de `music_time`; duas faixas ao mesmo tempo (`IMEDIA_EnableChannelShare` não chamado);
só 4 das 137 faixas convertidas (as demais ficam mudas).

**SFX, primeiro caminho: camada `sd*` em C sobre um modelo da memória do AICA (`src/zsd_zeebo.c`, `platform/zaudio_zeebo.c`, `src/sound/sound.c`).**
*Superfície de chamadas* (zeebx, menu + City Escape, 300 s virtuais; o log `SD ...` leva `t=` em ms hex; `sd_calls.log` em `~/.hermes/cache/scratch/sub_sfx/`): o jogo usa só `sdMemBlkCreate/SetPrm/Destroy/SetTransferMode`, `sdDrvInit`, `sdMultiUnitDownload`,
`sdBankDownload`, `sdMidiOpenPort`, `sdMidiSetMes`+`sdMidiSendMes` (nota/programa/controle), `sdMidiPlay` (só as 4 sequências de reset: bancos 0, seq 49 nas portas 0-2 e banco 2 seq 49 na porta 2), mais `sdMidiGetStat/Pause/ResetAllPrm`, `sdSndSetFxPrg/ClearFxPrg/SetMasterVol/SetPanMode`,
`sdSysServer/FlushHostCmd/HostCmdBufFlush/SetSlotMax` (esses seguem stubs que só contam: `zsd_hit`). Um efeito é **(banco, programa)**: `src/sound/sound.c` manda CC0=banco, program change, nota 48 vel 127 num canal de uma das portas (efeito "nota", `SOUND_NOTE`) ou `sdMidiPlay(banco, seq)` (efeito "sequência", `SOUND_SEQUENCE`).
O id do jogo (`0x8000+n`) indexa a lista (`gen/src/sound/lists/sounds_0.inc` = banco 0): cursor `0x8000` → {banco 0, programa 0, prio 2, flags 4}; anel `0x8005` → {0, 5, sem flags}, i.e. **sequência**, não nota (o SMSB ainda não é tocado).
*Correção de causa:* `sound_load_file` tinha `#ifdef ZEEBO return -1` (nenhum MLT era lido, listas nunca ligadas); removido. Os bancos chegam assim: `manatee.drv` (`sdDrvInit`), `se_ch_ss.mlt` (personagem: SMPB 0/1/2, SMSB 0-3, os dados dos bancos 0-2 vêm AQUI), `b03_sne.mpb` (voz, banco 3 via `sdBankDownload`), `menu.mlt`, `e_test.mlt`, `se_ac_ce.mlt` (estágio: SMPB 4-6, SMSB 4-6). **Os bancos 0-2 com offset 0xFFFFFFFF dos MLT de estágio são só mapeamento (tamanho sem dados, `data_size<=0`): os dados vêm do `SE_CH_*` do personagem e do `E_TEST`/`MENU`** (resolvido).
*Formato (conferido nos 48 `SE_*.PRS` descomprimidos e no log do jogo):* SMLT v2 = cabeçalho 0x20 {"SMLT", ver=2, n, ...} + n registros de 0x20 {tag, banco, endereço na RAM de som, tamanho mapeado, offset no arquivo, tamanho dos dados (>0 = copiar)}; `sdBankDownload/MultiUnit` copiam os bytes crus (cabeçalho do banco incluído) para `RAM[endereço do mapa]`. SMPB: "SMPB", +0x10 tabela de programas, +0x14 contagem, +0x18/+0x1c tabela de níveis (128 B); programa → 4 ponteiros de camada → {n splits, off 1º split, ..., [12]=faixa de pitch} → split de 0x30 B (registros AICA: r00 bit7-8 formato 0=PCM16 1=PCM8 2=ADPCM, bit9 laço, bits0-6:r04 endereço (relativo ao início do banco), [4]=início do laço, [6]=fim/nº de amostras, [21]=total level, [36..37]=faixa de teclas, [38]=nota base, [39]=ajuste fino em cents). Mesmo layout do SA1 (`engine/pc/sound.cpp`).
*Decodificador:* `zsd_adpcm_decode` (ADPCM AICA 4 bits, passo 0x7f..0x6000, tabela {230,230,230,230,307,409,512,614}). **Teste de host**: 144 amostras reais ADPCM (SMPB 0/4/5 de 12 `SE_*`) contra o `adpcm_aica` do ffmpeg (via GENH codec 10): **0 diferenças com `-DZSD_NO_CHANGE_CLAMP`**. Com o corte da variação em ±0x7fff (como o MAME `aica.cpp`; o ffmpeg não corta) 51 das 144 diferem: **qual dos dois é o do hardware não foi verificado** (mantido o do MAME).
*Execução:* nota ligada → `render_split` decodifica a amostra (ADPCM/PCM8/PCM16, laço, passo de pitch 2^(cents/1200) em tabela 1/192 de oitava, ganho por total level + velocity + volume via tabela de níveis do banco, camadas somadas) para um clipe mono 16 bits a **22,05 kHz, máx. 1,5 s**, e `platform/zaudio_zeebo.c` toca como WAV em memória (`MMD_BUFFER`, um IMedia por clipe, 6 vagas, reaproveita a que acabou, senão a mais velha), como o SA1. Em dispositivo de host (`zsd_zeebo.c` + `host/t.c`): cursor (banco 0 prog 0, tecla 48) = 887 amostras, anel-nota (prog 5) 14675, pico 31006.
*Prova (zeebx `--dump-audio`, mesma lista de teclas, `tempo:` 4442 contra 4457 antes, -0,3%):* 68 renderizações; contra o WAV só-BGM da rodada anterior, janelas onde a base é 0 e agora há som: t=21,52 s (banco 0 prog 8, RMS 352), 23,59 (prog 1, 602), 25,09 (prog 1, 599), 26,18-28,00 (prog 34 ×12, RMS 222-314), 28,31 (prog 32, 595), 43,20/46,17/49,20/... (prog 2, RMS 330→84, a cada ~3 s, no estágio). Tabela completa: `sub_sfx/proof_table.txt`. Ressalva: a comparação é entre duas rodadas (a BGM não é idêntica depois de 33 s), então só as janelas de base 0 são prova; **não ouvi o resultado**.
*Não verificado / não feito:* sequências SMSB (anel 0x8005, jogar, pulo etc. dependem delas: `sdMidiPlay` só registra), envelope AEG (decay/release) e LFO/filtro ignorados, `note off` ignorado (laço corta no fim do clipe), pan e `sdMidiSetVol/Pan/Pitch` (stubs), sem IMediaPCM (poderia dar polifonia/pitch dinâmico), voz (banco 3) não tocada, FX/DSP, a rajada de ~30 notas (programas 0/2/3/8) ao carregar o estágio (de `sound_update` com slots em MODE_START: **causa não investigada**, pode ser artefato de `sdMidiGetStat`/stubs), o clipe da 2ª camada com 0 quadros em `prog 3` (41,58 s), custo de CPU/memória no aparelho (6×~66 KB + RAM de som 2 MiB via `zeebo_malloc`), e os efeitos específicos pedidos (anel/pulo/spin): só o cursor/menu e programas do banco 0 foram identificados.

**Áudio: todas as 137 faixas de música em MP3.** `tools/zeebo/adx2mp3.py` (ffmpeg libmp3lame, 96 kbps, estéreo 44,1 kHz, lote por lote pelo `/tmp` do ryzen) gerou 137 `x.mp3` + 88 `x_lp.mp3` (laço recortado por `atrim` nos pontos do cabeçalho ADX, reescalados a 44,1 kHz) e um `.loop.json` por faixa: 118,65 MB + 84,28 MB = **202,93 MB**.
As 13 faixas mono 22,05 kHz também saíram estéreo 44,1 kHz (o caminho já provado; mono 22,05 kHz exigiria confirmar as restrições MPEG-2 do decodificador do BREW, e a 96 kbps fixo não encolheria). Todos os 225 decodificam sem erro (`ffmpeg -f null`) e a maior diferença de duração contra o ADX é 1,8 ms; `docs/zeebo/bgm_manifest.json` tem duração, pontos de laço, tamanhos e sha1.
Esquema de dois arquivos mantido (ADX único + seek do IMedia não é gapless nem confirmado); a 64 kbps o conjunto cairia a ~135 MB. Não refiz o SNR/correlação a 96 kbps. Vozes: `EVENT_ADX.AFS` (74,6 MB de carga, 2678 clipes) e `EVENT_ADX_E.AFS` (71,3 MB, 2678), mais `DPETC/VOICE.AFS` (3,7 MB, não analisado): decisão de bitrate/mono pendente antes de converter.
Os MP3 ficam em `build/zeebo/sonic2/`, fora do git.

**Áudio: efeitos (`sd*`) — primeiro som.** Causa do mudo: `sound_load_file` tinha `#ifdef ZEEBO return -1` e nenhum MLT era lido (removido). Chamadas usadas no menu e na fase: `sdMemBlk{Create,SetPrm,Destroy,SetTransferMode}`, `sdDrvInit`, `sdMultiUnitDownload`, `sdBankDownload`, `sdMidiOpenPort`,
`sdMidiSetMes/SendMes` (notas), `sdMidiPlay` (só as 4 sequências de reset). Um efeito é (banco, programa) como nota ou (banco, sequência); o jogo manda CC0=banco, troca de programa e nota 48 com velocidade 127. Ordem de carga: `manatee.drv`, `se_ch_ss.mlt`, `b03_sne.mpb`, `menu.mlt`, `e_test.mlt`, `se_ac_ce.mlt`;
os bancos 0-2 dos MLT de fase têm `data_size <= 0` (só mapeamento: os dados vêm do `SE_CH_*`, `E_TEST` e `MENU`). Cursor = `0x8000` (banco 0 programa 0, nota); anel = `0x8005` (sequência SMSB, **não implementada**); pulo e giro: ids não identificados.
`src/zsd_zeebo.c`: modelo de 2 MiB de RAM de som e mapa de bancos; na nota decodifica a amostra AICA e soma as camadas em um clipe mono 22,05 kHz de até 1,5 s; `platform/zaudio_zeebo.c` toca o clipe como WAV em memória pelo IMedia, 6 vagas (como o SA1). Decodificador ADPCM AICA testado contra o `adpcm_aica` do ffmpeg em 144 amostras reais: 0 diferenças sem o grampo de variação por passo (`-DZSD_NO_CHANGE_CLAMP`); o build usa o grampo de ±0x7fff (como o MAME), que faz 51 das 144 diferirem — não sei qual vale no AICA real.
Prova (`--dump-audio`, 68 renderizações): janelas em que a linha de base só com música está muda têm RMS 84–602 (t=21,5 s programa 8: 352; 23,6 e 25,1 s programa 1: ~600; 26,2–28,0 s programa 34 ×12: 222–314; 28,3 s programa 32: 595; 43,2 s e a cada ~3 s programa 2: 330→84). Fraqueza: comparação entre duas execuções (a música deriva depois de 33 s) e eu não ouvi o resultado.
`tempo:` 4442 (antes 4457, −0,3%). Não feito: sequências SMSB (anel e todo efeito sem a flag de nota), envelope AEG, LFO e filtro, note-off de amostra em laço, pan/volume/pitch (`sdMidiSet*`), banco de voz, FX/DSP; ~30 notas disparam em rajada na carga da fase (causa não investigada, talvez o `sdMidiGetStat` falso); uma renderização de segunda camada devolveu 0 quadros (programa 3 em t=41,6 s). CPU e memória no aparelho não medidos.

**Áudio: efeitos (`sd*`) — sequências SMSB, status, note-off, pan (09/12/2026).**
*A rajada de notas na carga não é laço de repetição.* Instrumentei `slot_take` (temporário, removido): as 12 notas de 26,2–28,0 s (programa 34 = `0x22`, id `0x801e`, um a cada ~150 ms em canais 0..b) são o jogo pedindo `sound_play(0x801e)` (tique de contagem na tela de resultados, no mesmo código de `hud.c` `SOUND_SHOW/RANK`), uma vez por chamada, cada uma num slot novo; as notas de programa 2 a cada ~1,4 s são `0x8002` (pausa/menu) das teclas `select` do teste. Nenhuma é reenvio por status falso: `sound_update` só repete com `MODE_REPEAT`. `sdMidiGetStat` ainda foi implementado (antes stub que não escrevia o `SDS_MIDI_STAT`).
*O anel (`0x8005`) não é sequência.* É a nota-48 da porta 2 (CHARACTER_PORT): `sound_update` não manda programa para `character_sound`; quem dá o programa é `ports_set_up`, que toca `sdMidiPlay(porta 2, banco 2, seq 31)`, uma sequência de preparo (CC bancos/volume/pan e programa 5 nos canais 0-3). Sem aplicar os CC/PC de sequência, o anel tocava o programa 0 (377 quadros, quase mudo); agora toca o programa 5 (14675 quadros = 0,67 s, pan 0x20/0x60 alternando). Banco é CC `0x20` (`SDD_MIDI_CTL_CHG_MSB+BANK`), não CC0 (todos os bancos eram lidos como 0).
`src/zsd_zeebo.c`: (1) SMSB (formato de SA1, `engine/pc/sound.cpp`: banco: tamanho +8, contagem +12, offsets +16; `SMSD`: tempo +8, eventos +12, tique = tempo/800 ms; nota: byte<0x80 canal, tecla, vel, gate (2 bytes se bit 0x20), passo (2 se 0x10); `0x84` tempo, `0xbn`, `0xcn`, `0x82`, `0x83` fim) — conferido contra as sequências 0, 5, 6, 31 de `SE_CH_SS` (a 5 é uma nota ch 7 prog 5, 1080 tiques = 675 ms). `sdMidiPlay` renderiza a sequência de uma vez para um clipe (até 1,5 s, 24 notas, camadas somadas nos tempos), aplica no canal da porta os CC/PC da sequência, e guarda duração para `sdMidiGetStat` (`m_Flg` PLAY enquanto dura; sem nota = já acabou: a espera de `ports_set_up` não trava). (2) `sdMidiStop` corta o clipe da porta; `sdMidiSetVol` (0 = nominal, −127 mudo → volume do clipe) e `sdMidiSetPan` (−127..127 → pan do clipe) ficam na porta e valem na hora do `sdMidiPlay`. (3) note-off (0x80, ou 0x90 vel 0) corta o clipe de uma amostra em laço; laço com gate numa sequência: segura até o gate e dá 20 ms de fecho; sem gate, laço enche o clipe com fade. Amostra sem laço toca até o fim. (4) pan do CC10 no note-on: `platform/zaudio_zeebo.c` `zsfx_start_pan` alarga o clipe a estéreo no lugar (lado oposto atenuado), mono se pan 62–66; buffers de 44+1,5 s×4 bytes. Novos: `zsfx_start_pan`, `zsfx_stamp` (um note-off/stop não corta um clipe reaproveitado por outro som). Botões de teste (dados, mesmo layout de código): `zsd_mute` (sem efeitos, linha de base só com música) e `zsd_seqtest` (toca banco 0 seq 5/6/20 nas portas 3-5 em 60/70/80 s, porque o teste de fase nunca toca sequência).
Prova (`--dump-audio`, 100 s; música deriva entre execuções com/sem efeito, então comparo janelas e filtro casado): clipes de sequência (`zsd_seqtest`, notas `ch 7/6/8 prog 5/…`) aparecem no WAV: correlação normalizada com o clipe renderizado 0,66/0,81/0,73 contra ≤0,12 na execução muda, com atraso do gravador de −107…−176 ms; RMS 8002 vs 7043 (60,0 s), 6289 vs 2791 (70,1 s). Anel: nas 5 pegadas (t=47,95, 49,04, 51,57, 54,20, 56,95 s; chamadas `SD NOTE-ON port 2 ch 0..4 bank 0 prog 5 key 30 vel 7f vol 64 pan 20/60` + `SD render ... 0 5 30 3953`, IMedia `SetMediaParm ... 58744 bytes RIFF`) só a de 49,04 s tem a música já calada na linha de base, e nela o WAV tem RMS (100 ms) 1644, 754, 191, 108, 36 em 49,1–49,5 s contra 0 na execução muda: é o anel decaindo; nas outras a música cobre. Janelas antigas continuam (programa 34 ×12: 222–334 contra 0; programa 32: 617; programa 2: 371) . `tempo:` 4440 em 300 s (antes 4442).
Não verificado: nada foi ouvido; o L e o R do anel saem parecidos no zeebx (o pan estéreo vai no WAV, mas não vi o efeito no WAV do zeebx); pan/volume só valem no início do clipe (CC/`sdMidiSetVol` depois do início não mudam um clipe já tocando); pitch (`sdMidiSetPitch`), envelope AEG, LFO, filtro, pausa de sequência (`sdMidiPause` ainda stub), sequências mais longas que 1,5 s (cortadas), laço segurado além de 1,5 s (clipe acaba), e o corte ±0x7fff do ADPCM continuam abertos. Nenhuma sequência de efeito é tocada pelo teste de fase sem `zsd_seqtest`.
**Cuidado de build:** compilar `zsd_zeebo.c` com `-DZSD_*` extra (mudando só o código) gerou módulos que caem aos 0,5 s com `--dump-audio` (acesso inválido em `pc 0x1d4c08`); mesma fonte com a diferença só em dados roda. Causa não investigada (suspeita: sensibilidade a layout).


**Efeitos: sequências SMSB, nota-off e pan.** `sdMidiPlay` renderiza a sequência inteira (até 1,5 s, 24 notas, mistura por linha do tempo; mesmo formato SMSB/SMSD do driver do SA1) em um clipe e aplica os CC/PC da sequência nos canais da porta; `sdMidiGetStat` devolve PLAY pela duração (sequência sem notas já conta como acabada,
para a espera de `ports_set_up` não travar); `sdMidiStop/SetVol/SetPan` agem na porta (valem no início da sequência); nota-off corta só amostra em laço (laço com gate sustenta até o gate + 20 ms de release); CC10 vira pan estéreo no clipe (`zsfx_start_pan`, `zsfx_stamp`). Correções: o banco vinha do CC0 e é o CC 0x20 (todo som lia o banco 0).
A **rajada de ~30 notas não era laço de retentativa**: o jogo chama `sound_play(0x801e)` 12 vezes a cada ~150 ms (palpite: `hud.c`, contagem do placar; chamador não rastreado); as notas do programa 2 a cada ~1,4 s são o `0x8002` das teclas `select` do teste. **O anel (`0x8005`) é uma nota na porta 2, não uma sequência**: `ports_set_up` toca a sequência 31 do banco 2, que seta o programa 5 nos canais 0-3; antes os CC/PC da sequência eram ignorados e o anel tocava o programa 0 (377 quadros, quase mudo);
agora programa 5 com 14675 quadros (0,67 s), pan 0x20/0x60 alternado. Prova (100 s de fase, `tempo:` 4440 contra 4442): os cinco anéis (t = 47,95; 49,04; 51,57; 54,20; 56,95 s) disparam `NOTE-ON port 2 bank 0 prog 5` e um RIFF de 58744 bytes; **só o de 49,04 s é limpo** (a música da linha de base já parou: RMS 1644, 754, 191, 108, 36 em 49,1-49,5 s contra 0 sem efeitos);
nos outros quatro a música cobre e o filtro casado não achou nada. Sequências de teste (`zsd_seqtest`, banco 0 seq 5, 6 e 20 a 60/70/80 s): correlação normalizada 0,66/0,81/0,73 contra no máximo 0,12 sem efeitos, atraso do gravador 107-176 ms; a fase de teste nunca toca uma sequência sozinha.
Não verificado: o L/R do anel sai quase igual no WAV do zeebx apesar do pan (estéreo do zeebx?), mudanças de volume/pan/pitch depois do início, sequências/laços acima de 1,5 s (cortados), AEG/LFO/filtro/`sdMidiPause`, o grampo ±0x7fff do ADPCM, e um travamento (acesso inválido em pc 0x1d4c08 aos 0,5 s com `--dump-audio`) em um módulo compilado com outro `-DZSD_*` (suspeita de sensibilidade de layout; por isso os botões de teste são variáveis de dados, não defines).

**Vozes: análise dos AFS e decodificador AHX.** Os 2678 clipes de `EVENT_ADX.AFS` (JP, 156,7 min, 74,6 MB) e `EVENT_ADX_E.AFS` (EN, 149,1 min, 71,3 MB) **não são ADX, são AHX** (MPEG-2 camada II, mono, 22,05 kHz, mediana 2,6 s, 0,13-31,8 s, sem laço nem tabela de nomes); `DPETC/VOICE.AFS` (383 clipes de 0,5 s, ADX padrão) não é referenciado pelo jogo. (O relatório de áudio anterior estava errado ao dizer ADX a 12,4 KB/s.)
Recomendação: decodificar o AHX no ARM com um decodificador de inteiros novo (`ports/zeebo/audio/voice/ahx_dec.c`: 179 instruções por amostra no ARM1136 sob qemu, 6,7 KB de código, 10,6 KB de estado por voz; ~1,0-1,5% de CPU por voz **assumindo** 1,3-2,0 ciclos por instrução), sem conversão e sem armazenamento extra (71,3 MB para o inglês). Precisão contra o ffmpeg nos 5356 clipes: pior diferença 5 LSB (EN) e 9 LSB (JP, clipe 2028), sem diferença de comprimento. Alternativas: MP3 mono 32 kbps 36,3 MB (rejeitada: o DSP só tem um decodificador de MP3 e cortaria a música), IMA ADPCM 22,05 kHz 100,1 MB (reserva sem CPU), PCM16 394,7 MB.
Projeto de execução em `docs/zeebo/VOZES-AHX-SPEC.md` (fatias de 8192 amostras por consulta de `ADXT_GetStat`, mesmo caminho de buffer do IMedia dos efeitos, latência ~0,3 s para um clipe de 3,35 s e ~2,9 s para o de 31,8 s, memória de 115 KB a 1,4 MB por voz; `zvoice.c` com leitor de AFS e gerenciador de vagas, teste de host com ASan/UBSan; o trecho BREW `zpcm_*` está em `zpcm_platform.c.txt` e **não foi compilado**). **Ainda não integrado ao jogo.**
Não verificado: ciclos reais e latência do IMedia no Zeebo, heap livre para dois buffers PCM de até 1,4 MB, quantos objetos IMedia simultâneos (SDK diz 4 codificados), campos de volume/pan do cabeçalho AHX (ignorados), o clipe JP 2028. Ferramentas: `tools/zeebo/afs/`.

**njDirectDrawD8 à mão (zfast.h) + `put` sem comparação de float (perf3) — NÃO MANTIDO no código (+1% não paga um corpo que não é bit a bit; o diff está em `docs/zeebo/experiments/perf3-njDirectDrawD8-zfast.diff`).** `src/njDirectDrawD8.c` substitui a tradução de máquina (o `asm2c.py` pula exports que têm `ports/zeebo/src/<nome>.c`); aritmética truncante inteira (`zfast.h`: mul/add/1/|z|, erro < 1,5 ulp em 50 M casos no host), sem linha w, w==1 soma a translação. `ta_zeebo.c put`: grampo de z e zmax por comparação inteira. Tempo (300 s virtuais, lista de teclas de sub_prof): 4463 → 4506 disparos (+1%); a 100 s: 2062 → 2108. Ablações a 100 s (baseline 2062): sem D8 (matemática nula) 2429; sem `world_land_draw_entries` 2722; sem todos os `_njCnk{Simple,Easy}DrawModel` 3020. Escala do clip do terreno 0,7/0,5: 2203/2247 (com D8 novo, base 2108) — não mantida. Quadro GL final conferido por visão (City Escape coerente, pausa). Não verificado: aparelho real; hash dos vértices TA (D8 não é bit a bit).

Conclusão do perf3: o perfil por LR superestimou o D8 (~15% do tempo do quadro, não mais); **o desenho dos modelos Chunk (terreno, objetos e jogador) é ~40% do tempo e é a única alavanca que pode dar +35%**: o portão de 20 fps (6000 disparos) não foi atingido (melhor: ~4500 = 15 fps). Não tentado: perfil inclusivo por cadeia de quadros, `__aeabi_fadd/fmul` em assembly ARMv6, `-O3`, e política de distância/LOD de objetos.

**Política de qualidade do Zeebo (`zquality`): portão de 20 fps atingido.** `ports/zeebo/src/zquality.c` + `include/zquality.h` (tudo sob `ZEEBO`; botões são variáveis de dados, valores de entrega nos macros `ZQ_*`): `zq_far[cat]` (distância máxima em profundidade de vista) e `zq_min_px[cat]` (raio mínimo na tela em pixels) por categoria; orçamento de vértices por quadro (`zq_budget`, desligado e não medido); máscaras de ablação (`zq_abl`, `zq_abl2`, `zq_skipname`). Ganchos nas quatro entradas de desenho de modelo Chunk (`njCnkModel{S,E,SM,EM}`, um teste de esfera por modelo), em `world_land_list_drawn` (`src/collision/world.c`, teste de profundidade e tamanho por entrada de terreno) e em `task_draw_one` (`src/system/task.c`, categoria por tarefa); `ta_zeebo.c` conta vértices.
Valores de entrega: objetos longe 250, terreno longe 600, 2 px mínimo para ambos. **zeebx v0.8.0 (`~/zeebx-bins/zeebx-current`), fase real de City Escape: 6000 disparos em 286 055 ms virtuais (≈21,0 fps; a execução para no teto de `--frames=6000`) — antes 4463 em 300 s (14,9 fps).** O subagente mediu 6279 em 300 s com `--frames` maior; sem divergência da 0.6.0 (a base sem política dá 2002 disparos em 100 s nas duas).
Tabela de ablação (100 s, base 2002, 0.6.0): terreno por `njDirectDrawObject` sem desenho 2530 (+26%); `LandManager` inteiro 2698 (+35%); todos os desenhos de tarefa do nível 1 exceto o jogador 2961 (+48%); nível 2 (carros, placas, HUD) 2163 (+8%); `put` do TA 2157 (+8%); modelos Chunk que não são terreno nem jogador 2091 (+4%); modelos do jogador 2059 (+3%); `BgExec` 2036, `RingModelExec` 2028, `Extra_Exec` 2002 (0%). O terreno é geometria grande e próxima: corte por tamanho quase não ajuda (24 px: +2%, 40 px: +6%), a distância é que faz o trabalho. Passos (100 s / 300 s): ganchos desligados 2002; terreno longe 800: 2239; 400: 2377; 300: 2396; objetos 250 + terreno 250 + 2 px: 2403 / 6401; terreno 400: 6373; **terreno 600 (entrega): 6279**.
Custo visual: terreno além de profundidade 600, objetos além de 250 e tudo com raio < ~2 px somem; a vista por visão (quadro GL de City Escape, pausado, a 135 s) mostra pista, casas, árvores, HUD e mar sem buracos; com terreno longe 250 a pista terminava abruptamente e a cidade distante sumia (não entregue). Não verificado: aparelho real, viradas rápidas de câmera (aparecimento de objetos a 250 é provável), chefes e outras fases, utilidade do orçamento de vértices, quadros equivalentes contra a build sem política. Não medido: linhas por nome após `Extra_Exec` (a busca quebrou na saída da 0.8.0), sombras, partículas e consulta de textura sem linha própria.
O gancho extra de `njDirectDrawObject` do subagente ficou fora: o objeto vem de `ports/zeebo/src/gen/njDirectClipLit.c` (gerado), não do `sdk/ninja/njDirectClipLit.c` editado, e o portão foi atingido sem ele.

**Soft-float ARMv6 (`ports/zeebo/src/softfloat_arm.S`, antes em `pending/`) — LIGADO.** `git mv` para `src/`: o `arm_census.py` compila `.S` de `ports/zeebo/src` (como `fiber_zeebo.S`) e o `link_census.py` o põe em `resident_objs.txt` antes do `libgcc.a`, então `fadd/fsub/fmul/fdiv/compares/i2f/f2iz` do libgcc deixam de ser puxados (não há mais `__aeabi_fadd` do libgcc no ELF; 0 definições duplicadas). Acrescentá-lo também em `APPLET_O` dá "multiple definition of `__fixsfsi`" — não fazer. `OBJS` do app de teste (`make tudo`) tem a regra própria. **zeebx v0.8.0, mesmos flags (`--frames=9000 --seconds=300`, teclas de sub_prof):** base (libgcc) 6279 disparos em 300 037 ms virtuais, 96 711 M instruções (15,40 M/passe); com o `.S` 6421 disparos (+2,3%), 90 612 M (14,11 M/passe, **−8,4%** de instruções). Modos 4/5 alcançados (26× modo 5); quadro GL de City Escape (pausa, HUD, pista, casas) normal por visão. Comportamento: o hash md5 de cada quadro GL dos **primeiros 1049 quadros (boot até o menu) é idêntico** entre as duas builds; depois diverge porque o jogo é dirigido pelo relógio virtual (o `.S` roda mais rápido: a contagem de quadros muda, `SD ... t=` e `ta verts` por quadro diferem), então a igualdade bit a bit do jogo inteiro NÃO é provada aqui; a prova de exatidão é a do `tests/softfloat` (112 M pares, 0 diferenças). Áudio do dump (md5) difere pelo mesmo motivo de tempo. Mantido (mais rápido, quadros iniciais idênticos).

**Vozes AHX integradas (`ports/zeebo/src/{ahx_dec,zvoice}.[ch],ahx_tables.h` movidos de `audio/voice/`; os testes de host de `audio/voice/` agora precisam de `-I../../src`).** `src/zaudio_zeebo.c`: `ADXF_LoadPartition` (novo; entrada removida de `zstubs_hw.c`) guarda `SONIC2/<nome>` em `zvoice_set_archive`; `ADXT_Create(maxnch<2)` atribui um slot de voz (`vslot`, 2); `StartAfs/GetStat/GetTime/Stop/Pause/SetOutVol/Destroy/Finish` roteiam para `zvoice_*` (GetStat decodifica 8192 amostras por chamada: PREP→PLAYING→PLAYEND). `platform/zaudio_zeebo.c`: os 7 `zpcm_*` (de `zpcm_platform.c.txt`, removido). Notas de diagnóstico `SA2G ADXT_StartAfs clip` / `voice stat ...` (primeiras 8/24). **Verificado no zeebx v0.8.0:** o teste de fase chama `ADXT_StartAfs` (clipe 0x373 no menu, 0x70e em City Escape) — a voz toca de fato; o FNV do PCM produzido no ARM do clipe 1806 (194 234 amostras) = o do decodificador de host (0xab0466c6, bit a bit); no `--dump-audio` a correlação do clipe 1806 (host, ×2 linear) com a saída: ncc 0,9999989, ganho 1,000, resíduo rms 8,9 (sinal rms 5931). Tempo: 6420 disparos (= build só do soft-float, 6421): sem queda. Heap no fim: 2 628 624 B em uso, igual à build sem vozes (nenhum vazamento); o buffer PCM por clipe é 44+2·amostras B (clipe 1806: 388 KB, 883: 58 KB), liberado ao fim. Estático novo: ~21 KB de estado + 16–32 KB do TOC (.bss). **Não verificado:** evento de história (Hero 350/evmesH1) por falta de teclas; ordem de grandeza de CPU/latência no hardware; limite de objetos IMedia (2 de voz + música + 6 SFX).

**Corridas longas (1500 s virtuais, zeebx v0.8.0, ideapad, GPU=0, 08/12-10/12/2026).** Teclas: `ports/zeebo/src/pad_zeebo.c` agora liga o analógico esquerdo ao D-pad do applet (sem HID, `pad.x1/y1` = ±127/-128 quando as setas estão apertadas; o jogador lê `x1/y1`, não os bits do D-pad). O zeebx só manda *press*, e a porta segura 4 chamadas do servidor (~4 quadros ≈ 190 ms): `right` a cada 180 ms mantém a direção; `select` (A, pulo) a cada ~2 s. Script: `.hermes/cache/scratch/sub_long/gen.py` (Start 16 s, A 22/34/46 s, depois direita+pulo desde 70 s; o argumento do exec limita a ~120 KB, daí o passo de 180 ms). Instrumentação nova (só `#ifdef ZEEBO`/notas): `SA2G stage_mode / stage id / stage rings / stage clock sec` em `stage_step`, `SA2G game mode` com `ta frames`, e contagem de stubs por nome (`zeebo_stub_hit_n` em `shinobi_zeebo.c`; `zstubs_hw.c` e `gen_hw_stubs.py` passam o nome; nota na 1ª chamada e em cada potência de 2, `SA2G stubtop` + nome a cada 1000 passos de `game_state.mode`). Log completo e com tempo: `--serial=ARQ` do zeebx (o resumo do fim só guarda as últimas ~1000 notas).

**Correção: ponteiros absolutos do DC nos dados crus do arquivo do estágio.** O 2º estágio (stg21, 356 s) caía em `resolve_shared` (`str [r3,#4]` com `r3=0x8c593b54`, falha em `0x8c593b58`): `config/stg21/splits.txt` deixa `disc 0x8c593b58..0x8c593e88` como bytes do próprio `stg21.prs` (texlists, nomes, objetos) e esses bytes guardam ponteiros absolutos `0x8c5xxxxx`, que fora do DC apontam para lugar nenhum. `read_overlay` (src/system/loader.c, `#ifdef ZEEBO`) agora refaz toda palavra alinhada do arquivo cujo valor cai em `[0x0c500000, 0x0c500000+tamanho)` (vista `0x8c` ou `0x0c`) para `ZA(v)`, como o `zeebo_rebase_words` dos eventos; nota `SA2G stage file words rebased N` (0xa6..0x3d15 palavras por programa, 0x2334 em stg21). Heurística: um inteiro/cor `0x8c5xxxxx` dentro da faixa seria reescrito por engano (não vi um). Efeito medido: stg21 carrega e joga (356 -> 560 s); stg16, 14, 9, 18 também carregam e rodam. Roda também para os programas (título/menu), sem regressão visível.

**Medido (3 corridas de 1500 s + 300 s, mesma sequência de teclas, determinísticas):** 32017 disparos em 1500,039 s virtuais (21,3/s) sem falha, travamento ou parada (`SA2G STOP` nunca); heap BREW no fim 2 893 328 B em uso, 23 objetos, 0 buracos, maior bloco livre 64 215 536 B (sem vazamento em 6 cargas de estágio). Linha do tempo (s virtuais): 0-9 título/boot; 9-16 evento 350 (`MENU_EVENT`, evmesL1, pulado por Start); 16-37 menu/story select; 37 stg13 (City Escape) carrega; 41 jogo; anéis 5 (54 s) -> 140 (267 s); 67/109/232/245/249 `ADXT_StartAfs` (clipes 0x609, 0x607, 0x609, 0x611, 0x605); 289 `stage_mode 8` (CLEAR_FADE); 293 volta ao evento 350 (menu) e ao menu (334); 356 stg21 (id 21) carrega; 560 clear; 572 evento 350; 635 stg16; 881 clear; 947 stg14; 1134 clear; 1209 stg9; 1387 clear; 1451 stg18 jogando até 1500 s. Hero 350 = `MENU_EVENT` (evmesL1, e0350: a música toca 10,6 s, **nenhum** `ADXT_StartAfs` nele); `evmesH1`/evento da história Hero **não foi alcançado** (o Start pulou o primeiro evento e a sequência volta ao menu com `event_sequence_index` 0 depois de cada estágio): não verificado. Quadros por janela de 30 s (disparos de render, `ta frame`): estágio 14-20 q/s, menus 40-48 q/s, picos 26-31 q/s em estágios 560-600 e 1110-1200, 1440-1470; sem queda ao longo do tempo (1ª metade ~= 2ª). Visão (GPU=1): título; City Escape correndo (HUD 00:01:49/0 anéis -> 00:16:47/23 anéis, pontos 0 -> 1230, Sonic de costas na prancha, cenário correto); 262-287 s: robô GUN, escada, depois a cena de fim (tint azul, anel de transição, Sonic na rua, relógio parado em 01:09:94, fade). Tela de resultados **não** vista (o estágio vai de CLEAR_FADE direto ao evento de menu em 4 s); o anel de meta não aparece em nenhum quadro.

**Stubs mais chamados (contagem em ~1447 s):** `kmSetUserClipping` 377 740 (~14/quadro: o clipping do TA não existe; o port desenha tudo sem recorte, ver HUD/splitscreen), `syTmrGenGetCount` 162 067, `kdGetDeviceInfo` 117 310 e `kdDevGetLCDInfo` 117 300 (VMU/LCD; ~4/quadro), `buExecServer` 31 077 e `syTmrGenSetClock` 31 074 (1/quadro, inofensivos), `sdSysServer`/`syTmrGenStop/Start/SetCount`/`pdGetPeripheralInfo` >= 16 384 (cota de 2^k), `kmSetBackGroundPlane` >= 8192, `kmQueryFinishLastTextureDMA` >= 4096; restantes <= 32 (`sdSysHostCmdBufFlush`, `kmSetCullingRegister`, `kmSetFog*`, `syRtc*`, `sdSndSetFxPrg`, `sdMidi*`, `buStat`, `buExit`, `kmResetPointer`, `mwPlyPreInitSofdec` 1). Nenhum assert.


## FMV: player Sofdec por software (10/12/2026, zeebx v0.8.0, ideapad, GPU=0)
**Passo 1 (travamento/falha):** `mwPlyCreateSofdec` devolvia NULL (stub), logo o filme em tela cheia caía em `failed_load` e os filmes de cena (`movie_scene.c`) ficavam num laço sem fim. Agora `src/zmovie_zeebo.c` define `mwPly*` e `SFD_SetVideoCh/AudioCh/ErrFn` com um objeto jogador de tabela `MWD_IF` (STOP -> PREP -> PLAYING -> PLAYEND/ERROR); os nomes saem de `zstubs_hw.c` e `tools/zeebo/gen_hw_stubs.py` passou a contar `zmovie_zeebo.c` entre os arquivos à mão (a regeneração não os traz de volta). Um filme sem `.m1v` é pulado limpo (PREP, PLAYING, PLAYEND no 1º ExecServer). `modules/event/fullscreen.c` (`#ifdef ZEEBO`): a verificação `loader_file_size(.sfd)` aceita também `zmovie_available()` (o `.sfd` não precisa estar no pacote).
**Passo 2 (player real):** `platform/zmovie_plat.c` (flags BREW, sem `-fpack-struct`; `platform/pl_mpeg.h` = pl_mpeg MIT com o patch de leitura rápida do SA1; `platform/zplm_shim/` = `string.h`/`stdlib.h` mínimos, memmove/memset próprios; malloc contado por BREW `MALLOC`): decodifica o `.m1v` 320x240 (`movie_zeebo/eNNNN.m1v`, procurado em `<cwd>/`, `sonic2/` e raiz), converte YUV->RGB565, textura GLES 512x256 e quad 640x480 (`SetBright` -> `glColor`); `hello.c` chama `zmv_draw()` no início de `sa2z_draw_game` (devolve 1 = o filme é o quadro). Som: `eNNNN_j.mp3`/`_e.mp3` conforme `SFD_SetAudioCh` (0 JP, 1 EN) pelo `zmedia_play` no slot 4 (`SLOTS` 4 -> 5 em `zaudio_zeebo.c`), iniciado no 1º `Pause(FALSE)` com o jogador em PLAYING; o que toca (BGM) é pausado e retomado no `Stop`; relógio = `zmedia_time_ms(4)`; atraso > 3 quadros -> pula B; PLAYEND quando o vídeo acabou e o som terminou. **`njWaitVSync` não cede a CPU ao applet no Zeebo** (só `frame.c` cede): o laço do filme não desenhava nem recebia eventos do IMedia; `mwPlyStartFrame` agora chama `zeebo_game_yield()` (um tique do applet por quadro do filme).
**Ponto de teste:** `build/zeebo/movie_test.txt` (nome, ex. `e0428.sfd`): `stage_step` (~300 passos) muda para `GAME_MODE_EVENT` e `loader.c` (SELECT_EVENT) toca esse evento (o overlay `event` não é chamável do estágio). Só `#ifdef ZEEBO`; sem o arquivo nada acontece.
**Verificado:** e0428 (33,5 s): abre 320x240 29,97 fps; 997 quadros decodificados, 0 pulos de B, atraso máx 7 quadros no início; `Start` interrompe (som para, BGM volta, o jogo segue); 2ª reprodução na mesma sessão ok; vazamento do decoder 0 bytes (contador do `zmv_malloc`; `GETRAMFREE` do zeebx devolve 0, não serve de medida). Imagem (`sa2g.gl.bmp` aos ~22 s) vista (disco rachado/explosão, cores e orientação certas) e comparada ao quadro do ffmpeg na hora certa: erro médio 2,4/255. Áudio (`--dump-audio`): correlação de envelope 0,988 com o decode do `e0428_e.mp3`, início em 9,90 s (o `IMedia` começou em 9,898 s), fim do filme = fim do som (43,41 s). Só o e0428 foi tocado; o resto vem do mesmo código.
**Não verificado / pendências:** (a) os outros 9 filmes e `scene.c` `play_ending_movie`; (b) japonês (`SFD_SetAudioCh` 0) e fade-in (`fade_in>0`, brilho por `glColor`); (c) tempo de decode no aparelho real (o zeebx roda em tempo virtual; ~30 tiques/s do applet durante o filme, quadros do filme pelo relógio do som); (d) filmes de cena `.M1V` (overlay/textura/máscara: `movie_scene.c`/`movie_texture.c`): `CreateSofdec` agora devolve um jogador, que termina em 2 quadros e dá `GetMvFrm` 0 (sem imagem), TODO: decodificar o `.M1V` real para textura e composição; não rodado no emulador; (e) o tempo do estágio não foi medido de novo (o decode só roda dentro de filmes; o custo fora deles é a chamada de `zmv_draw` por tique); (f) `tests/` do SDK não reconstruídos.

**Por que a história não avançava (análise estática, `docs/zeebo/HISTORIA-AVANCO-ANALISE.md`).** As fases da corrida longa eram demonstrações do título (modo 9, `GAME_MODE_DEMO`, tabela `demos[]` em `title_screen.c:42`: City Escape, Sand Ocean, Wild Canyon, Radical Highway, Prison Lane, Dry Lagoon), não fases de história; a demo termina por `stage_end(STAGE_END_CLEAR)` quando a entrada gravada tem Start. Por isso não há anel de meta nem tela de resultados, e `sequence_advance()` não roda (sequência `SEQUENCE_NONE`). O Start nunca foi aceito no título (o roteiro de teclas é que precisa mudar: esperar o título ~16 s, Start, dispensar o aviso de cartão com A, escolher Story/Hero). `pdGetPeripheralInfo` agora devolve um registro zerado em vez de NULL (o jogo lê `->type` por quadro). Nota: o relatório da corrida longa que dizia "fases escolhidas pelo menu" estava errado.
`tools/zeebo/sfd_to_zeebo.py` converte um SFD em `eNNNN.m1v` (320x240, 1000 kbps, GOP 15, B=2, GOP fechado) + `eNNNN_j.mp3` / `eNNNN_e.mp3` (96 kbps, stream ADX 0 = japonês, 1 = inglês; e0409, e0428 e e0609 têm as duas faixas idênticas); 10 filmes, 50,5 MB, em `build/zeebo/sonic2/movie_zeebo/` (fora do git). O pl_mpeg decodifica um quadro a menos em 8 de 10 arquivos (provável último quadro não emitido, não confirmado). `tempo:` com o player e o patch do pd: 6419 em 300 s (zeebx 0.8.0).

## História real (Hero) jogada de verdade (10/12/2026, zeebx v0.8.0, ideapad)
**Receita (roteiro de teclas):** `sub_story2/gen_story.py` + `RECIPE.md` (cópia em `~/.hermes/cache/scratch/sub_story2/`). Tempo virtual é determinístico. 16,0 s `0xe036` (AVK_SOFT1 = Start = `PDD_DGT_ST`) pula o evento 350 do menu (sem isso o título só aparece ~37 s depois; um Start antes de ~16 s é consumido pelas logos); 19,5 s Start no título → aviso "sem cartão" (`STEP_CARD_WARNING`); 22,5 s `select` (A) o dispensa → `save_set_drive(REFUSED)` → menu novo; 26,0 s A (Single/Story); 29,0 s A (Hero) → `FLAG_SEQUENCE=1 STEP 0`, modo 7/8, **evento 0 (intro Hero) de 29,7 s a 351,3 s** (322 s virtuais; o helicóptero "Sigma-Alpha 2", legendas, cenas 3D renderizam); 351,3 s `seq/step 0x101`: `GAME_MODE_STAGE` 4/5, stage 0xd **City Escape real** (demo=0), `stage_mode` 0,1,2,7,10 (PLAY às 358,6 s). Nenhuma correção foi necessária até aqui: a razão de "a história nunca avançar" era só o roteiro de teclas (Start antes do título, 2º Start, A para o aviso).
**Instrumentação nova (só `ZEEBO`):** `main.c` (modo/sequência/passo/estágio/`sequence_events[0]` a cada mudança de modo), `title_screen.c` (passo + botões), `stage.c` (posição, velocidade, ação do jogador e anéis a cada 150 passos).
**Taxa de quadros:** ~13,7 quadros TA/s virtuais no evento 0 (4821 quadros em 352 s) e ~14,5/s em City Escape; o relógio da fase anda 5 s de jogo por ~26 s virtuais (≈0,19x, ~11,5 passos/s). 1 minuto de jogo ≈ 5,2 min virtuais.
**Pad:** `pad_zeebo.c`: o toque de uma tecla agora dura 6 quadros desenhados (não 4 chamadas do servidor, que é chamado várias vezes por quadro) para teclas repetidas (o roteiro) manterem o analógico contínuo.
**City Escape (jogada de verdade, GPU=1, quadros vistos por visão):** corre pela rua (anéis, trampolins, pulos; HUD ok, 04 vidas). Cego (só `up` + A a cada 4 s) o Sonic chega a ~(-1530,-6250,z 9334) (≈ clock 0:29 de uma corrida boa; 1:19 na cega) e para num muro azul-cinza: o percurso real vira à direita ali (o demo gravado faz isso); sem direção por feedback o roteiro cego não passa. Tentativa: `autopilot13.bin` (repetição do pad gravado do demo 13, 4247 passos; `sub_story2/mkautopilot.py`; `pad.c` o alimenta como DEMO_ON faz, só com o arquivo presente) chega ao mesmo trecho mas desvia do demo por volta do clock 0:10 (velocidade 5,5 vs 7,8; 20 vs 140 anéis ao fim): determinismo da repetição NÃO reproduzido (causa não achada: `game_state.demo==0` muda algo, ou diferença de passos/câmera). **Meta (anel de chegada) NÃO atingida jogando.**
**Teste do fim da fase (ATALHO DOCUMENTADO, não é jogo):** `build/zeebo/clear_test.txt` (qualquer conteúdo) faz `stage_step` chamar `stage_clear(0)`, a entrada do Goal Ring, com 1200 passos numa fase real. Verificado (cadeia em `sub_story2/timeline_clear_test.txt`): `stage_clear` → tela de resultado ("1st MISSION CLEARED!", Score/Time/Rings, bônus de tempo contando, RANK D) ~60 s virtuais → `stage_mode` 8 (CLEAR_FADE) → 0x13 → `OVERLAY_DONE` → modo 0x11/0x12 (tela de Emblemas, "0", ~10 s) → modo 0xc `seq/step 0x102` → modo 4/5 estágio 0x32 (Big Foot, "F-61 BI", HUD, inimigo) com `sequence_advance` funcionando. Sem cartão (drive REFUSED) `save_write` não faz nada e o fluxo não trava. **Não é o clear real** (o Goal Ring e o que o dispara não foram exercidos).
**Filmes (532/409/411/420/429):** não alcançados: `hero_steps` só tem 409/411 nos passos 13/15 (depois de 12 fases/eventos); 532 está em `city_escape_steps` (seleção de fase), não na história; o player de e*.m1v continua só verificado com e0428 (`movie_test.txt`).
**Não verificado:** salvar com cartão virtual (nenhum `bu*` real), vozes AHX nos eventos da história (o evento 0 toca, sem checar o áudio), `zeebo_rebase_*` além do evento 0, tela de Emblemas "0" com `save_data` (esperado com REFUSED), qualquer fase além de City Escape/Big Foot (só o carregamento).

**História real do Hero e plano de distribuição (resumo do dia).** Receita de teclas que inicia a história de verdade (`tools/zeebo/story/RECIPE.md`, `gen_story.py`): Start aos 16,0 s (só pula o evento 350 do menu), Start aos 19,5 s, A aos 22,5 s (dispensa o aviso sem cartão), A aos 26,0 s (Single/Story), A aos 29,0 s (Hero). O evento de abertura 0 roda de 29,7 a 351,3 s virtuais (cena do helicóptero, legendas) e entra na fase real (modo 4/5, fase 0xd, `demo=0`, passo de sequência 1) aos 351,3 s.
Jogando às cegas (cima + pulo a cada 4 s) o Sonic para numa parede; um piloto automático que reproduz o pad gravado da demo (`mkautopilot.py`, inerte sem `build/zeebo/autopilot13.bin`) acompanha ~10 s de jogo e diverge (~20 anéis contra 140 da demo; causa não achada). **A meta nunca foi alcançada jogando.** Um atalho de desenvolvimento (`clear_test.txt` chama `stage_clear(0)` após 1200 passos) mostrou o fluxo de resultados: "1st MISSION CLEARED!", contagem, RANK D (~60 s), modo 8, tela de emblemas, passo 0x102 e a fase do Big Foot, sem nada bloqueando com cartão REFUSED.
**Velocidade do jogo:** ~13,7 quadros TA/s no evento e ~14,5/s em City Escape; o relógio do jogo anda a ~0,19x (um minuto de jogo custa ~5,2 minutos virtuais; só o evento 0 leva 5,4 min). **O portão de 20 fps mede disparos de timer, não a velocidade de jogo: a jogabilidade em tempo real exigiria passo de lógica por tempo ou pular quadros de desenho.** Filmes 409 e 411 só aparecem nos passos 13 e 15 da sequência. `pad_zeebo.c`: tecla tocada agora segura 6 quadros renderizados (era 4 chamadas do servidor). `tempo:` 6419 em 300 s (zeebx 0.8.0), modo 5 alcançado no roteiro de teste padrão.
Distribuição (`docs/zeebo/DISTRIBUICAO-PLANO.md`, `tools/zeebo/dist/make_dist.py`, simulação): instalação em pacotes ZPAK (reaproveitar o leitor do SA1; hoje o port não tem leitor): Full (BGM 96k, vozes EN+JP, filmes) 739 MiB, Lite (BGM 64k, EN, sem filmes) 579 MiB, Minimal (BGM 48k, sem vozes/filmes) 489 MiB; só a Minimal cabe em 512 MiB. Alavancas: `.ovl` com zstd-19 (123 → 21 MiB); BGM dividido em intro + laço (194,6 → 112,5 MiB, sem mudar código, emenda sem lacuna não testada); o `sa2g.mod` tem 45 MiB porque 44,7 MiB de `.bss` vão zerados no arquivo (e um bss desse tamanho passa dos ~32 MB do heap BREW: **verificar**). Nunca abertos em execução (por leitura do código): 67 PRS de programa SH-4, 137 ADX, 10 SFD. Não verificado: espaço livre real da NAND, limites de arquivos do BREW, conversão com `--execute`.

## Lógica desacoplada do desenho (`zc_*`, 10/12/2026, zeebx v0.8.0, ideapad, GPU=0, roteiro real da história com Start aos 36 s: jogo real em City Escape, demo=0)
**Mecanismo.** O SA2 já tem passos de lógica por quadro desenhado (`stage_run`: `frame_step_count`, até 4, calculado dos tempos `draw_time/frame_time` do relógio do SH-4; no Zeebo ficava em 1). `zquality.c` `zc_steps()` agora decide o número de passos (só `stage_run`, i.e. fase com 1 jogador; `stage_run_solo`, menus, eventos e filmes não mudam): passos devidos = tempo do relógio do `syTmr` (`zeebo_uptime_ms`, o mesmo que o jogo usa) desde o quadro anterior / (1/60 s), de 1 até `zc_max`; o atraso além do teto é descartado (o jogo fica lento em vez de acumular). Os passos extras rodam em sequência (pad, tasks, colisão, relógio da fase, **sem** `task_draw_all`, HUD, `njRenderStart` nem espera de blank: `frame_wait_step` (`src/system/frame.c`) volta direto com `zc_enable`; o servidor de pads roda 1x por quadro desenhado, `frame_wait`). Desenho, submit do TA e flip: 1x por ciclo.
**Botões (variáveis de dados em `zquality.c`; arquivo `zc.txt` nos dados, "ENABLE FIXED MAX", ex. `1 0 3`; ausente = padrão):** `zc_enable` (padrão 1; 0 = comportamento antigo, 1 passo por quadro), `zc_fixed` (>0: sempre N passos por quadro desenhado = "desenhar 1 a cada N passos"), `zc_max` (teto do modo por relógio, padrão 3). Contadores: `SA2G zc logic steps` e `SA2G zc draws` (a cada 150 chamadas de `stage_step`).
**Medidas (relógio da fase em s de jogo por s virtual, janela ~50-65 s virtuais a partir de ~60 s, 130-150 s de corrida; quadros TA/s = taxa de desenho):**
| config | jogo (s/s virtual) | quadros desenhados/s | passos lógicos/s |
|---|---|---|---|
| antigo / `zc_fixed=1` | **0,187** | 11,4 | 11,2 |
| 2 passos por quadro* | 0,268 | 8,1 | 16,1 |
| 3 passos (fixo ou por relógio, o relógio sempre bate o teto) | **0,312** | 6,3 | 18,7 |
| 4 passos* | 0,344 | 5,2 | 20,6 |
| 6 passos* | 0,359 | 3,9 | 23,2 |
| teto 10 (por relógio) | **0,42-0,44** | 2,8 | 26,2 |
(*) rodadas com instrumentação de fase (≈0,23 ms por chamada de `GETUPTIMEMS`, ~15 chamadas por quadro) que foi retirada; 1 e 3 passos e o teto 10 foram remedidos sem ela. Modelo medido: um ciclo custa ≈51 ms fixos (desenho das tasks ≈23 ms + render/flip/espera ≈28-35 ms) + **≈37 ms por passo de lógica**.
**Conclusão (negativa para o objetivo):** **tempo real (1,0x) não é atingível só desacoplando**: um passo de lógica (tasks + colisão + física em soft-float) custa ≈37 ms contra 16,7 ms de orçamento; mesmo sem desenhar nenhum quadro o teto seria ≈27 passos/s ≈ 0,45x (medido 0,42-0,44x com 10 passos por quadro, 2,8 quadros/s, injogável). Com 3 passos o jogo anda 1,7x mais rápido que antes (0,19→0,31x) a custo de 6,3 quadros/s (era 11,4). O custo está na lógica: para chegar a 1,0x seria preciso cortar o passo de ~37 ms para <15 ms (perfil de lógica, mesmo tipo do perfil de desenho; não feito, o perfilador pc está em ryzen).
**Imagem:** GPU=1 aos ~89-100 s com 3 passos: City Escape coerente (HUD 00:20:85 / 5 anéis / 04 vidas, Sonic na prancha, caixas de jornal); os artefatos de geometria (faixas horizontais/cunhas azuis, sem recorte de usuário) aparecem também na build de 1 passo (quadro de controle aos ~105 s). Corrida de 570 s virtuais com 3 passos (roteiro real da história, jogo cego): sem parada nem queda (`SA2G STOP` 0), relógio da fase 164 s aos 557 s virtuais (0,32x médio incluindo cargas), estável do início ao fim.
**Padrão entregue:** `zc_enable=1, zc_max=3` (mais rápido, 6 q/s); `zc_enable=0` ou `zc.txt` "0 0 3" volta ao antigo. **Não verificado:** relógio/tempo no aparelho real, latência de entrada (com 3 passos o pad é lido 1x por ~160 ms; o toque de tecla dura 6 quadros desenhados = ~1 s de tempo real a 6 q/s, não 6 passos), demos gravados (determinismo da repetição com passos agrupados; a demo de City Escape da tela de título usa o mesmo `stage_run`), cena de evento/FMV (não tocadas: o sincronismo legenda/voz do evento 0 não foi remedido, só `stage_run` muda), 2 jogadores, o teto 10 e as outras fases.

**Decisões após o desacoplamento lógica/desenho e a análise do `.bss`.** (1) O esquema de passos de lógica extras (`zc_steps`, botões `zc_enable/zc_fixed/zc_max`, arquivo `zc.txt`) **fica desligado por padrão** (`ZC_ENABLE 0`): ligado com teto 3 a velocidade de jogo vai de 0,19x a 0,31x, mas o desenho cai de 11,4 para 6,3 quadros/s (o portão de 20 fps seria perdido); o custo medido é ~51 ms fixos por ciclo de desenho + ~37 ms por passo de lógica, então a velocidade de jogo em tempo real (1,0x) só vem se o passo de lógica cair de ~37 ms para menos de ~15 ms (tarefas, colisão, soft-float). Com o esquema desligado, `tempo:` 6419 em 300 s (zeebx 0.8.0).
(2) `.bss` do mod (`docs/zeebo/BSS-MOD-ANALISE.md`): o cabeçalho BREW tem o campo de tamanho do bss (+0x24 = 44,8 MiB) mas o `elf2mod.exe` (fechado, sob wine) grava os zeros no arquivo (SA1: 24,2 MB de arquivo para 16,5 MB de bss; Mania: 9,4 para 6,9); o zeebx não lê o campo (folga fixa de 1 MiB, `layout.rs:30-33`), então um mod reduzido (2,5 MB) para com acesso inválido em 0x02d311fc. Maiores no bss: `zeebo_ram` 16 MiB, `zeebo_vram` 8, `zeebo_sq_ring` 4, `texbuf` 4, `ta_pos` 1,7, `game_stack` 1. `zeebo_ram` é constante de ligação (`ZA(a)=&zeebo_ram[a&0xFFFFFF]`, ~80 usos mais o asm traduzido): trocar por ponteiro em tempo de execução é invasivo. O risco real é de RAM: ~47 MiB de imagem contra um heap BREW de ~30-32 MB (o zeebx dá 64 MiB e esconde isso); só o aparelho confirma. Recomendação: reduzir a RAM (`zeebo_ram`, `vram`, `sq_ring`, `texbuf`), não o arquivo.

**Custo do passo de lógica da City Escape real (10/12/2026, zeebx 0.8.0, GPU=0; história Hero com o evento 0 pulado por Start aos 36 s, sem entrada de direcional = reproduzível).** *Achado principal:* os ~37 ms "por passo de lógica" eram, em ~22 ms, um **desenho por passo**: em `stage_run` (jogo, não demo) o lado NONMATCHING chamava `present_step(frame_step, play_draw_step)` depois de CADA passo (`task_draw_all` + `fade_draw`, ~22 ms), além do desenho final do quadro. Agora no ZEEBO `present_step(frame_step, NULL)` (só o desenho de depois dos passos). Verificado exato: hash rolante de pos/spd do jogador por passo (`zp_check` em `stage.c`, nota `SA2G zp hash` a cada 600 passos) idêntico antes/depois em 3 configurações (zc desligado, teto 3, fixo 8: 6 hashes seguidos iguais). O quadro final continua normal (screenshot). Também: `zc.txt` nunca era lido com `zc_enable=0` (a leitura estava dentro de `zc_steps`, só chamado com enable): agora `zc_init()` lê o arquivo antes (formato `ENABLE FIXED MAX ABL`, ABL = máscara de ablação decimal só para bench).
*Instrumentação (bench, tempo virtual em ms, ~0,14 ms de custo por par de relógios medido):* `zp_acc[]`/`ZP_RUN` (`zquality.h`) em `stage.c`, `task.c` (por nível 0-5), `collision.c` (6 listas); notas `SA2G zp ms` (fase<<24 | ms acumulados). Tabela, ms por passo, fixo 8 passos por desenho, antes → depois de cortar o desenho por passo e o filtro de terra:
| fase | ms/passo (incl. ~0,14 de relógio) |
|---|---|
| pad_scan | 0,14 |
| tasks nível 0 (jogador, câmera) | 1,80 |
| nível 1 | 1,22 |
| nível 2 (objetos) | 1,06 |
| níveis 3/4/5 | 0,23 / 0,14 / 0,14 |
| collision_collide_all (total; 6 listas 0,16-0,31 cada) | 2,49 |
| collision_mesh_update | 1,32 → **0,33** |
| stage_clock_step / fade_idle | 0,16 / 0,14 |
| laço de lógica completo | 10,6 → **9,4** (≈8 sem os relógios) |
| desenho de cada passo (`present_step`) | **22,1 → 0** |
| ciclo total por passo (8 passos/desenho) | 44,3 → 18,8 → **17,1** |
*Filtro de terra* (`world_collect_near_players`, `world.c`, `#ifdef ZEEBO`): antes, para cada uma das ~2700 entradas da terra, 3 subtrações + 3 produtos + `sqrtf` em soft-float; agora um corte por bits do float (|dx| ou |dz| > 2·max(raio da entrada, raio de perto) ⇒ fora, sem raiz) e o teste completo só nos sobreviventes: resultado exato (mesmos hashes), `collision_mesh_update` 1,32 → 0,33 ms/passo.
*Velocidade de jogo (relógio da fase / s virtual; `tempo:`-independente), desenhos/s:* zc desligado (padrão) 0,18x/11,4 q/s → **0,28x/16,7 q/s**; teto 3: 0,31x/6,3 q/s (antes) → **0,61x/11,8 q/s**; teto 6: **0,84x/8,2 q/s**; teto 10: **0,93x/5,9 q/s**; fixo 8: **0,98x/7,3 q/s** (58,6 passos/s). O novo gargalo é o desenho (~65 ms fixos por quadro). `zc_enable` fica **0 por padrão**: o portão de 20 q/s não é atingido nem desligado (16,7 q/s) nem ligado, e o teto 3 (11,8 q/s, 0,61x) troca q/s por velocidade; escolha de produto (recomendado se o jogador preferir jogo em tempo quase real: teto 6). Hashes com teto 6/10 (dinâmico) não são comparáveis entre builds: o agrupamento de passos varia com o tempo e a lógica depende dele (não investigado).

## Custo de um quadro desenhado da City Escape real (10/12/2026, zeebx v0.8.0, ideapad, GPU=0; mesmo roteiro real com Start aos 36 s)
**Medição inclusiva** (`zp_acc`, novos `ZP_DRAW0..5`, `ZP_DRAWALL`, `ZP_HUD`, `ZP_VSYNC`, `ZP_SUBMIT`, `ZP_VERTS`, `ZP_BATCHES`, `ZP_NSUB`, `ZP_LLIST/LENT/LMOT`; `ports/zeebo/hello/hello.c` mede o tique do applet; `~/.hermes/cache/scratch/sub_logic/run4.sh`+`an4.py`). ms virtuais por quadro desenhado, `1 1 1 0` (1 passo por desenho = zc desligado), 13,1 mil vértices e ~350 lotes por quadro:
| fase | antes | depois |
|---|---|---|
| ciclo total | 60,8 | 45,7 (42,2 numa janela de 120 s) |
| passo de lógica | 4,3 | 4,0 |
| `task_draw_all` (nível 1 20,2: terreno 12,1 + lista 0,7 + outras tasks ~7; nível 2 3,7; resto 0,2) | 24,6 | 24,4 |
| `kmRender` = `zeebo_ta_submit` (decodifica listas TA, `put`) | 5,0 | 3,3 |
| tique do applet: desenho GL 1,5; **espera de 16 ms do timer 16 ms ociosa**; `eglSwapBuffers` | ~27 (16 ocioso + 9,5 troca + 1,5) | ~13 (troca 12,7 = espera de retraço) |
**Achado principal (ociosidade):** `sa2z_tick` rearmava o timer com 16 ms *depois* do tique; um quadro que já durava >16 ms levava mais 16 ms de espera inerte (medida: 16 dos 60 ms). Agora o próximo tique vence 16 ms *depois do início* do anterior (`wait = max(1, 16 - gasto)`): ciclo 60,8 → 45,7 ms, 16,5 → 21,9 q/s desenhados (zc desligado), hash do jogador idêntico (0x1c3efc29). **O que sobra no "tique" é a troca de buffers:** no zeebx `eglSwapBuffers` espera o próximo retraço de 60 Hz (`wait_for_vsync`, `src/machine/egl.rs`), então um ciclo é sempre múltiplo de 16,67 ms: trabalho real do jogo ~35 ms → 3 retraços (50 ms) na maior parte, 2 (33,3 ms) só quando <33,3; cada ms abaixo de ~33 vale 16 ms de ciclo (30 q/s). A troca não depende de GPU=0/1 (relógio virtual: tempos idênticos).
**`zeebo_ta_submit` sem ponto flutuante** (`ta_zeebo.c`): `byte01_bits` (conversão 0..1 → byte pelos bits do float, inteira com `clz`; **testada para todos os 4 278 190 082 padrões de float não-NaN: 0 diferenças**, `tools/zeebo/tests/ta_byte01_test.c`), `z` limitado e `zmax` comparados pelos bits, `face/255` calculado por cabeçalho e não por vértice (3 divisões por vértice no caminho de intensidade). **Hash contínuo do fluxo TA** (pos+rgba+lotes dos desenhos 300..500 da fase) **idêntico antes/depois: 487879b0 e ce3aea6f** (NaN em `z` precisa passar sem corte: a 1ª versão diferia por isso). SUBMIT 5,0 → 3,3 ms (−1,7).
**Disparos de timer em 300 s (lista `sub_prof`, demo da City Escape): 6643 → 9473 (+43%)** (inclui a troca do timer).
**Resultados com zc** (120 s, mesmo roteiro; antes → depois): zc desligado 16,45 q/s, 0,278x → 23,7 q/s, 0,40x; teto 3: 11,8→14,2 q/s, 0,71x → 0,73x; teto 6: 8,2→9,4 q/s, 0,857x → 0,859x. Os ganhos com zc são pequenos: com teto n o ciclo = n passos × ~9 ms + ~36 ms de desenho, arredondado para cima ao retraço, e a velocidade do jogo é n×16,67/ciclo. Tempo real a ≥15 q/s exige passo ≤9 ms **e** desenho ≤~30 ms (hoje ~29-33 ms de trabalho, 36 contando o tique): ainda não. `zc_enable` fica 0.
**Não adotado:** `ZQ_FAR_LAND` 450 (em vez de 600): nível 1 20,2 → 18,4 ms, vértices −10%, ciclo 42 → 39,6 ms, mas corta o horizonte do terreno (não julgado a movimento; as imagens sub_lod só mostram um quadro); fica 600. Perfil por draw-function (instrumentação por task) perturba demais (116 ms/quadro): removido.
**Não medido/pendente:** o terreno (12 ms, `njDirectDrawObject`) é a maior fase; D8 em ponto fixo segue sem prova de ganho (ver OTIMIZACAO-PENDENTE P1); cache de `TexParameterx`/`BindTexture` já existe em `hello.c` (cache por textura `tpar[]`, estado mesclado); o custo de GL do zeebx não é cobrado por chamada (só a espera de retraço), então reduzir `glDrawArrays` não rende aqui (não medido no aparelho). Não feito: dirty-flag de textura (ta_decode fora dos quadros de carga custa ~0 na fase), HUD/fade (HUD mede 0 ms).

## Terreno: `njDirectDrawD8`/`njDirectDrawD8Clip` à mão e RAM do `.bss` (10/12/2026, zeebx v0.8.0, ideapad, GPU=0, mesmo roteiro real da história com Start aos 36 s; sem commit)
**Achado (leitura do ELF, `objdump`):** o corpo traduzido de `njDirectDrawD8` fazia por vértice 29 `__aeabi_fmul`, 11 `__addsf3`, 3 `fsub`, 5 `fcmpeq`, 1 `fdiv` e 1 `sqrtf`: o `FTRV` virava as 16 multiplicações + 12 somas da matriz 4×4 (a 4ª linha é jogada fora pelo próprio assembly: `FMOV FR11,FR7` a sobrescreve) e `FSRRA(z*z)` virava `zasm_rsqrt` (3 passos de Newton: ~9 mul + 3 sub) mais o desvio de exceção. O D8 já não era "enxuto": metade das chamadas de soft-float era trabalho morto.
**O que mudou (`src/njDirectDrawD8.c`, `src/njDirectDrawD8Clip.c`, novos; os corpos gerados saem de `gen/njDirectDraw_src.c` e `gen/njDirectDrawClip_src.c`; `tools/zeebo/asm2c.py` agora pula um export com `.c` à mão em `ports/zeebo/src/<nome>.c` também dentro dos `.src`, e a regeneração dá exatamente os arquivos `gen/` atuais):** matriz sem a 4ª linha; `w == 1.0f` (teste por bits) soma a translação em vez de multiplicar (`m*1.0` é exato: mesmos bits); `1/|tz|` por uma divisão em vez de `rsqrt(tz*tz)` (sqrt(z·z) == |z| em binary32 e a divisão é arredondada: mais exata que o Newton do `zasm_rsqrt`, que já era uma aproximação como o FSRRA do SH-4). No `D8Clip` a contabilidade de plano próximo é a mesma do assembly (vértice "atrás" = `1.0f > tz`, `1/|tz|` = +inf nesse caso, trecho do primeiro ao último vértice que muda de lado vai a `njDirectD8NearClip` se alguns, não todos, estão atrás).
**Prova de equivalência (o próprio corpo gerado como referência no mesmo processo, `-DZD8_CHECK`/`ZD8C_CHECK` + `ZD8_EXACT`, escreve ambos em buffers pré-preenchidos e compara tudo):** com `ZD8_EXACT` (rsqrt antigo) **0 palavras diferentes** em 4000 chamadas do D8 (60 s virtuais) e em 1800 chamadas do D8Clip (50 s, 13 852 chamadas de `njDirectD8NearClip` exercitadas): **bit a bit**. Sem `ZD8_EXACT` (o que fica): mesmos tamanhos e cursores em todas as chamadas (as mesmas decisões de clip), só o arredondamento de 1/|tz| e de x'/y' difere: diferença máxima relativa a (1+|v|) 6e-5 em x'/y' (cancelamento perto de 0; < 1e-3 pixel), 1/|tz| dentro de ~2 ulp. Os modos de teste ficam no código sob `#ifdef` (`ZD8_CHECK`, `ZD8C_CHECK`, `ZD8_EXACT`, `ZD8_BASE` = corpo traduzido para comparar tempo). Não verifiquei por visão um quadro GL (GPU=1): o erro numérico é < 1e-3 px; o hash do jogador (`zp hash 0x1c3efc29`) é igual antes/depois.
**Tempo (zc desligado `0 1 1 0`, 120 s, `run4.sh`+`an4.py`; base = o corpo traduzido na mesma build, `ZD8_BASE`; ms por quadro desenhado):**
| | base | novo | Δ |
|---|---|---|---|
| `task_draw_all` (DRAWALL) | 23,21 | 19,00 | **−4,21** |
| terreno (LENT, `world_land_draw_entries`) | 11,11 | 8,17 | −2,94 |
| nível 2 (DRAW2) | 3,67 | 2,53 | −1,14 |
| quadros desenhados/s (ciclo) | 23,45 (42,6 ms) | 28,45 (35,2 ms) | +21% |
| velocidade do jogo | 0,404x | 0,472x | |
Com zc (120 s, mesma janela): teto 3: 14,2 → 14,81 q/s, 0,73x → 0,755x; teto 6: 9,4 → 10,79 q/s, 0,859x → 0,931x (valores "antes" da seção anterior, a mesma medida). Disparos de timer em 300 s (lista `sub_prof`): 9473 → 9609 (+1,4%; o ciclo é arredondado ao retraço de 16,67 ms, por isso o ganho de 4 ms de trabalho vira pouco no contador). Ainda cerca de 35 ms de ciclo > 33,3 ms: o patamar de 30 q/s não foi atingido (28,45 q/s).
**Não feito / negativo:** `njDirectDraw`/`njDirectDrawClip` (variantes com luz/ambiente, 136/144 chamadas de soft-float) têm o mesmo padrão (4ª linha e rsqrt) mas não vi o quanto são chamadas no terreno; o perfilador de PC está em ryzen (não usei); dobrar `sx/sy` na matriz (−2 mul por vértice, erro de 1 ulp) não feito; `ZQ_FAR_LAND` não mudou.

**Memória (`.bss`, itens de baixo risco de `docs/zeebo/MEMORIA-PICOS.md`):** (a) `zeebo_sq_owner_file/line` (1 MiB) só era lido pelo diagnóstico "SA2G first bad row" de `ta_zeebo.c`: agora sob `ZEEBO_SQ_OWNER` (desligado), e `zeebo_sq_address` deixa de gravar 2 palavras por chamada de `SQ_ADDRESS`; (b) `texbuf` (`hello/hello.c`) 4 → 2 MiB, com teste antes de decodificar (`w*h*4 > sizeof(texbuf)` → devolve 0 = sem textura, em vez de estourar; TEX_MAX permite até 1024², 4 MiB); (c) `zeebo_vram` 8 → 6 MiB (`VRAM_BYTES 0x600000`; o limite de endereço de `zeebo_ta_decode` passou a 0x600000 para não ler fora; `kmiTXalloc` devolve `KMSTATUS_NOT_ENOUGH_MEMORY` e agora anota `SA2G vram alloc failed, bytes`). Os endereços da VRAM são os que `kmiTXalloc` devolve (primeiro encaixe a partir de 0x1000), o port não tem bancos em endereços fixos altos (`grep` de 0x7xxxxx/0x8xxxxx em `shinobi_zeebo.c`/`ta_zeebo.c`/`hello.c`: só o limite acima). **`.bss` do ELF (`arm-none-eabi-size`, build base vs nova): 44 849 856 → 39 608 128 B (−5 241 728 B ≈ −5 MiB)**; o `.mod` encolheu de ~47 MB para 42 078 828 B (aqui o `elf2mod` o encolheu junto). **Verificação (zeebx v0.8.0, GPU=0):** teste de fase 300 s: 9609 disparos (junto com o D8 novo); demo ocioso do título 1400 s virtuais (sem teclas): as 6 fases de demo (ids d, 10, 15, e, 9, 12 = 13, 16, 21, 14, 9, 18) carregaram e rodaram, 41 615 disparos, **nenhum** `SA2G vram alloc failed`, nenhum `STOP`; o menu/título/Hero (roteiro `sub_prof`) idem. O único aviso `SA2G first bad row` (fase 21, ~72 s dentro da fase) **também aparece na build base** (rodada de 375 s sem as mudanças): anterior a estas mudanças. Pendente/não verificado: chefes, Chao, 2 jogadores, texturas > 1 MiB decodificadas (o guarda do `texbuf` nunca disparou: não há caso), o aparelho real (heap BREW).
