# Sonic Adventure 2 (decomp reshaped) → Zeebo: análise e plano

Branch de trabalho: `zeebo-port` (criada de `main` = `362c7d7`, 08/12/2026).
Alvo: Sonic Adventure 2 v1.008, decomp 100% matching, rodando no Qualcomm Zeebo
(ARM1136EJ-S @528 MHz sem VFP, Adreno 130, BREW 4.0.2, GLES 1.0 core + OES, 32 MB de heap).

Documento é análise de engenharia, não promessa. Números marcados como **medido** saem
de comandos rodados nesta árvore; os marcados como **estimativa** ainda dependem do disco.

---

## 0. Estado desta branch

- Repositório clonado em `~/projects/sonic-adventure-2-zeebo` (107 MB, `main` = `362c7d7`,
  `main` está 3 commits à frente de `origin/develop`, nada pendente em `develop`).
- Branch `zeebo-port` criada e ativa; árvore limpa antes deste documento.
- **Disco (resolvido em 08/12/2026):** Redump "Sonic Adventure 2 (USA) (En,Ja,Fr,De,Es)" via
  Vimm, 3 tracks (cue). SHA-1 das tracks conferem com o `.txt` do Vimm/Redump
  (track 1 `affa820d…`, 2 `0fbfde20…`, 3 `48a62fd0…`). Convertido para `orig/disc.gdi`
  no Ryzen (`1 0 4`, `2 5574 0`, `3 45000 4`) e `make unpack REGION=us` extraiu
  `1ST_READ.BIN` + 67 `.PRS` de overlay **verificados contra `config/us-disc.sha256`**.
  Árvore de trabalho no Ryzen: `/mnt/200GB/sonic-adventure-2-zeebo`.
- **Build de referência (Ryzen, 08/12/2026):** `make dc-check` fechou limpo (`census 0 names in 68 censuses`, 25 min, com a
  compilação do GCC 16.2.0 de fonte) e `make dc REGION=us` fechou em ~9 min com disco real: `addresses/gen.ok` presente,
  `chao/banks.txt` (4552 nós de modelo, 1839 meshes, 241 headers de movimento), 68 censos em `build/dc/census/`, 2,0 GB de
  `build/`. Um segundo `make dc` responde "Nada a ser feito" com exit 0. Não rodei `dc-images`/`dc-files`/`dc-disc` (linkam e
  empacotam as 68 imagens de SH-4; não são necessários para o port ARM, só como referência de comportamento).
- **Z1 (08/12/2026):** no caminho do port DC (`DREAMCAST`+`ZEEBO`, cabeçalhos-sombra) 3126 de 3214 fontes compilam para ARM1136 soft-float (aí entram 18 de `engine/dc`, SH4ZAM software e os corpos portados), com 0 VFP; as 88 que faltam têm só asm SH-4 (81 de desenho/luz, que a rota B substitui, e 5 de SDK). O residente tem 243 símbolos por resolver (`LINK-CENSUS.md`). **Primeiro gate parcial atingido:** `ports/zeebo/hello` gera `sa2z.mod`, que roda no zeebx com `prs_decompress` portado, ponto flutuante em software e divisão de 64 bits corretos, 600 quadros e 0 VFP. Falta o residente linkar e bootar. Método em `ARM-CENSUS.md`, lista em `ASM-BACKLOG.md`, política de edição em `ports/zeebo/PATCHES.md`.
- **PC:** descartado por decisão do usuário (o autor do projeto deve fazer o port PC); o levantamento A-E fica em `~/projects/sa2-zeebo-stuff/pc-recon/` só como referência.
- **Saves:** codec e catálogo em `tools/zeebo/sa2save.py` e `docs/zeebo/SAVES-SA2.md` (formato validado em 65 saves + o do usuário).
- **Disco do host:** 11 GB livres (98% cheio). `make dc` escreve objetos e imagens em
  `build/dc/` (estimativa de ordem de grandeza: 1–2 GB, não medido aqui); builds de verdade
  devem ir para o Ryzen (`/mnt/200GB`), como já é hábito nos ports.

---

## 1. O que o repositório entrega hoje (**medido**)

| Item | Valor |
|---|---|
| Imagens/programas | **68** (1 executável residente + 43 fases + 8 chefes + 8 arquivos Chao + 8 outros) |
| Código do jogo | 16.495.733 B, 99,4% C / 0,6% asm |
| Linhas C | `src/` + `modules/` = 845.278 linhas; `sdk/` = 201.565 linhas (~1,05 M) |
| Arquivos de disco (lista US, alvo) | **2.573**: 1.768 `.prs`, 296 `.bin`, 137 `.adx`, 87 `.scr`, 60 `.pvr`, 49 `.pvp`, 11 `.pvm`, 30 `.mpb`, 15 `.m1v`, **10 `.sfd`**. A lista JP tem 2.568 (64 `.pvr`, 53 `.pvp`); `config/{jp,us,eu}-disc.sha256` existem |
| Tamanho do disco | track 3 = 1.185.760.800 B, mas os **arquivos** somam **967,8 MiB** (2.572 via `gdi list`; o resto é overhead de setor/padding) |
| Por tipo (medido) | `.adx` 137 = 330,2 MiB; `.prs` 1.768 = 272,5 MiB; `.sfd` 10 = 159,0 MiB; `.afs` 3 = 148,8 MiB; `.m1v` 15 = 16,7; `.bin` 295 = 13,0; `.mlt` 54 = 10,1; `.pvm` 11 = 8,6; `.pvr` 60 = 4,8 |
| Por pasta | `SONIC2/` 690,0 MiB (1.721 arq.), dos quais `SONIC2/EVENT/` 263,4 MiB (763); `DPETC` 5,4; raiz 4,3 (6) |
| Maiores | `EVENT_ADX.AFS` 74,3; `EVENT_ADX_E.AFS` 71,0; `E0411.SFD` 33,3; `E0420.SFD` 31,8; demais SFD 10–14 MiB |
| Mapa de RAM | 16 MB: residente em `0x8c010000`, pilha `0x8c00c000`–`0x8c00f400`, `WORK_AREA` 2 MB em `0x8c300000`–`0x8c500000`, `STAGE_SLOT` `0x8c500000` (o programa da fase tem de terminar antes de `DEMO_AREA` = `0x8cb00000`; áreas de câmera vão até `0x0cbd0000`), heap do jogo `HEAP_SIZE 0x400000` (**4 MB**) no fim da RAM |
| Endereços absolutos | `config/addresses.txt` documenta **126** linhas de tabela de números que dependem de `0x0c`/`0x8c` (âncoras, não valores de dado) |
| Mapa de memória verificado | `tools/dc_memory.py` (contrato de RAM por imagem/estado) |
| Build GCC/Dreamcast | `make dc-images` links as 68 imagens; `tools/*.py` geram dados do disco |
| Asm SH-4 a reimplementar | **54 `.src` (13.939 linhas) + 185 corpos `#pragma inline_asm`** (heurística: ~18 mil linhas de mnemônicos SH-4 espalhadas em 137 arquivos `.c`) ≈ **32 mil linhas** |
| Concentração do asm | `sdk/ninja/`: **153 corpos em 131 arquivos** (desenho de modelos, matrizes, clipping) |
| Kamui | fonte completa em `sdk/ninja/*_kamui_lib.c` (11.011 linhas); **100 funções `km*` distintas** alcançadas por `src/`, `modules/` e `sdk/ninja` |
| Entradas de desenho de modelo (chamadas em `src/`+`modules/`) | `njCnkEasyDrawModel` 766, `njCnkEasyDrawObject` 178, `njCnkSimpleDrawModel` 156, `njCnkSimpleDrawObject` 139, `njCnkSimpleDrawMotion` 89, `njCnkEasyDrawMotion` 53, `njCnkSimpleDrawShapeMotion` 37, `njCnkEasyDrawShapeMotion` 11, `njCnkDirectObjectCompile` 31 |
| Formatos de chunk | `NJD_CV_V`, `VN`, `VN_NF`, `VNX`, `SH`, `IN`, `D8` (e variantes `Multi*`, `Db*`) |
| Determinismo | `-ffast-math -mno-ieee`, `-m4-single-only` (double = 4 B), `-fpack-struct=4` |

Ou seja: não é um fork com stub, é o jogo inteiro em C com o caminho Dreamcast reconstruído
(Ninja + Kamui + Shinobi + AICA/Sofdec). Isso determina onde a portabilidade dói.

---

## 2. O alvo (fatos do Zeebo Developer Guide 0.97 e do port SA1)

| Item | Zeebo | Consequência para SA2 |
|---|---|---|
| CPU | ARM1136EJ-S @528 MHz, **sem VFP/NEON** | todo float é soft-float; ±5–10× mais caro que `FTRV`/`FMAC` do SH-4 |
| GPU | Adreno 130, **GLES 1.0 core** (`AEEIID_GLES11 = NULL` no console real), + OES/QUALCOMM | sem shaders; sem GLES 1.1; `GL_FIXED`, VBO, dual texture no máximo |
| T&L | **motor de transformação de vértices em hardware**; clipping em software; luz **em software** | matriz + vértices em espaço de objeto, sem projetar nada na CPU |
| Vídeo | 640×480, 16 bpp, Z 16 bits, sem stencil (0 bits medidos no SA1) | ordenação de translúcidos tem de ser explícita |
| Perf | guia 2.1: "Polygon performance: 1.6M triangles per second", "3D pixel Fill Rate (textured): 63M polygons (2 textures)" — a segunda linha do guia está mal rotulada (o número é de pixel rate, não de polígonos); e "frame rate must be held down to 35 frames per second" | orçamento de geometria por frame ≈ 20–40 k tri a 30 fps |
| RAM | heap de app **32 MB** (SMI), 1 GB de NAND, 128 MB EBI | cabe o residente + overlay + VBO/texturas de uma fase; assets vão por streaming |
| Áudio | guia §9.2: **4 objetos codificados + 4 MIDI** simultâneos, formatos misturáveis (QCP/ADPCM/PCM/MP3 no QAudioFX 1.1c); 4 decoders no MSM7201A | 137 `.adx` precisam virar MP3/ADPCM e bancos SFX; MIDI do CMX não serve para o formato do driver da Sega |
| Bônus (memória do port SA1) | `IMemCache1` para D-cache flush/I-cache invalidate; VFS próprio sobre `IFileMgr`; `udata/` com cota ~64 KB | save de SA2 (VMU 10 blocos) precisa de formato próprio |

Referência de base já pronta: o port **SA1 no Zeebo** (mesmo autor, `ports/zeebo` do
`sonic-adventure-zeebo`) roda em `.mod` de 24,2 MB + 419–467 MB de assets em ZPAK, com fases
entre **16,6 e 37 ms** de `Work` no zeebx e maratona a ~36 fps. É o teto realista: SA2 é
mais pesado (43 fases, dois personagens por fase, split-screen, Chao maior, kart).

---

## 3. Onde está a costura em SA2

O decomp do SA1 tinha um ponto de injeção explícito (`sa1_send_vertex` → store queue). O de
SA2 **não tem**: o desenho é o Ninja original da Sega, em três camadas:

```
jogo (njCnkEasyDrawModel / Object / Motion)   <- 775+162+179+145 chamadas
  └─ por formato: njCnkEasyVertexVN/VNX/SH/IN/D8/Direct...   <- asm SH-4 inline (FTRV/FIPR)
        ├─ _nj_vertex_buf_  (x,y de tela, 1/|z|, uv, cores)   <- espaço de TELA
        └─ njCnkEasyPlist → njCnkEasyPolygon*  → strips
              └─ Kamui: kmStartVertexStrip / kmSetVertex / kmRender*  -> TA do PowerVR
```

Antes das opções, um ajuste de escala para não superestimar o trabalho: das ~32 mil linhas de
assembly, a maior parte é trivial e portável em C direto (`njSin`, `njRotate`, `njUnitMatrix`,
`njSetMatrix`, `njCalcPoint`…). O que dói são os **corpos de desenho por formato**
(`njCnk{Easy,Simple}{Vertex,Polygon,Texture,Multi,Motion}*`, ~90 corpos) e
`njInvertMatrix.c` (996 linhas). Os `.src` de `sdk/sofdec` (13 arquivos) não precisam ser
portados — o vídeo é reencodado.

Duas opções de portabilidade, com custos muito diferentes:

### Opção A — "portar o Ninja" (traduzir os 32 mil asm + Kamui sobre GLES)
Fiel ao original, mas mantém **transformação e projeção por vértice na CPU** — exatamente o
que o port do SA1 mediu como 88% do frame e depois eliminou. Num ARM11 sem FPU, transformar
20–60 mil vértices por frame em soft-float é inviável: a conta não fecha nem a 20 fps.
Serve só como andaime de validação (um objeto, uma cena).

### Opção B — "compilar o chunk para VBO" (recomendada)
Manter do Ninja o que é grafo de cena e decisão (matriz: `njPushMatrixEx`/`njRotateEx`/
`njScaleEx`, luz `njSetLight`, culling por esfera `model->r`, flags `NJD_EVAL_*`,
`NJ_CV_*`/material), e substituir **só o desenho por formato** por um compilador de chunk:

```
model->vlist (formato NJD_CV_*)  -> VBO de vértices em espaço de objeto (GL_FIXED)
model->plist (strips)            -> IBO de índices (expandir para triângulos ou strips)
por draw: glMultMatrixx(matriz do Ninja) + glDrawArrays/glDrawElements
```

O Adreno transforma, testa o frustum e faz o viewport. CPU fica com matrizes de objeto,
animação esquelética, lógica e culling — igual ao que o SA1 port faz hoje
(`zlive.c` + `zstrip.c`: `GL_FIXED`, VBO estático, cache de modelo).

Escopo do compilador de chunk (contado em `sdk/ninja/njCnkModelE.c`, os `case` do `njCnkEasyVlist`):
27 rótulos de vértice sobre **9 formatos-base** — `V`, `VN`, `VNX`, `SH`, `VN_SH`, `IN`, `D8`,
`VN_D8`, `VNX_D8` — mais os sufixos `UF`/`NF`/`S4`/`S5`; e 8 tipos de chunk de polígono
(`CB_BA/CP/DA/DP/EXP`, `CS`, `CS_UVH`, `CS_UVN`), os mesmos em `E`, `S`, `EM` e `SM`. O sentido
prático: o trabalho de desenho não é "~90 corpos" independentes, é **9 formatos × 4 variantes**
(Easy/Simple, com/sem Multi). Falta medir quais formatos os dados de fato usam (contar os
chunks nos modelos dos `.PRS` decodificados com `prskit`).

Consequências e armadilhas que a Opção B obriga a tratar (todas identificadas no código):

1. **`_njCnkEasyDrawModel` devolve −1 quando o modelo está inteiramente fora** do near/far e
   do retângulo de tela (`njCnkModelClip`, `sdk/ninja/njCnkModelE.c:445`), e
   `_njCnkEasyDrawObject` usa isso para pular a subárvore quando `NJD_EVAL_CLIP` está ligado
   (`:513-519`). O teste é **uma esfera por modelo** (`clip_sphere`, corpo asm SH-4 com
   `FTRV`/`FDIV`) e o flag está ligado em `src/main.c` durante as fases, desligado em
   evento/kart. Com T&L de hardware esse número deixa de existir: reimplementar a esfera em C
   (custo desprezível, uma por modelo) e mantê-la, senão o jogo para de podar subárvores —
   perde frame, não quebra.
2. **Luz por vértice** (`NJD_CV_VN/SH/IN`) vira cor de vértice. `GL_LIGHTING` no Adreno é
   software (guia 7.4.1) → regra: pré-cozinhar cores por vértice quando a luz do objeto é
   estável (caso da maioria das fases), usar GL lighting só em objetos dinâmicos.
3. **Transparência**: o PVR ordena por profundidade no TA; GLES 1.0 não ordena nada.
   Reaproveitar a ordenação por inserção e o mapa de blend PVR→GL do SA1 (`zstrip_blend_pvr`,
   4 = src_alpha, 5 = inv_src_alpha) e a regra de *punch-through* por alpha test.
4. **Objetos "direct"** (`njCnkDirectObjectCompile`, 34 sites) compilam listas de comandos TA
   com vértices já transformados: não servem como estão; tratar como modelo normal (Opção B)
   ou manter um compilador próprio.
5. **Texturas**: PVR com VQ/paleta/Morton. O SA1 já tem decodificador pronto
   (`ports/zeebo/assets/pvr.c`, 15.955/15.955 texturas) e upload 565/4444 → reusar.
6. **Matrizes**: Ninja guarda `XMTRX`; a conversão para `GL_FIXED` 16.16 já foi feita e
   provada no SA1 (`zcube.c` → `glMultMatrixx`). Reusar a mesma rotina.
7. **Escala**: SA2 usa matrizes por osso (animação) e skinning de até 2 matrizes — o
   hardware suporta (`Vertex skinning support with up to two matrices`).

---

## 4. O que já existe e é reusável do port SA1

Componentes independentes de jogo, com fonte no `sonic-adventure-zeebo/ports/zeebo`:

| Componente | Arquivo | Estado |
|---|---|---|
| Bring-up BREW/EGL | `platform/brew_egl.c`, `app.c` | funciona no zeebx e no console (GLES 1.0) |
| Decodificador PVR/PVM/PRS | `assets/{pvr,pvm,prs}.c` | 15.955/15.955 texturas OK |
| FS virtual sobre `IFileMgr` | `zgdfs.c` + `zfile.c` (ZPAK v1) | 419–467 MB em 76–82 arquivos |
| Overlays ARM + I-cache | `zovl`/`zthreads.c` + `IMemCache1` | 249 `.ovl`, 0 armadilhas |
| Matemática sem VFP | `zfpu.c`, `softfloat.c`, `zmotion.h` | 49 primitivas Ninja, sqrt/rsqrt inteiros |
| T&L GL_FIXED + VBO + scache | `zlive.c`, `zstrip.c` (3.540 l.) | fases a 16–37 ms |
| Áudio | `zaudio.c` (1.980 l.) | MP3 joint-stereo com loop, vozes ADPCM, bancos SFX |
| Vídeo | `zmovie.c` + `pl_mpeg` | MPEG-1 320×240 30 fps, 5–11 ms/frame, 0 drops |
| Save/VMU | `zshinobi.c` | cartão `udata/sa1vmu.bin`, PIP 48×32 |
| Controles | `zhid.c`, `zboom.c` | Z-Pad, boomerang, 2 pads USB HID |
| Localização | `zloc.c` + `gen_ptbr.py` | PT-BR/EN/ES sobre `.ztx` |
| HUD/perfil/menu | `zhud.c`, `zmenu` | profiler e toggles ao vivo |

Ou seja: **a plataforma está resolvida**. O trabalho de SA2 é (a) o pipeline Ninja de chunk,
(b) os sistemas de jogo que SA2 tem e SA1 não (kart, 2P, Chao maior, radar diferente),
(c) assets.

---

## 5. Análise por subsistema

### 5.1 CPU / soft-float — o gargalo nº 1
SA2 usa a FPU do SH-4 intensamente (ocorrências em `src/`+`sdk/`+`modules/`+`engine/`:
`FSCHG` 860, `FIPR` 281, `FTRV` 261, `FSCA` 242, `FSRRA` 173, `FRCHG` 42 — as três primeiras
são o caminho quente de transformação/iluminação por vértice). Na Opção B o custo por vértice sai da CPU, mas
continuam na CPU: animação esquelética (`njCnkMotion`, `pose_matrix`), colisão
(`src/collision/mesh.src`, 1.114 linhas de asm, `polygon_find_floor`), lógica de objetos,
LOD/culling e ordenação de translúcidos.
Medição de referência do SA1: substituir o `asm.o` por C/ARM inteiro deu **−31% de
instruções** (7.109 M → 4.908 M em Emerald Coast) — é esse o tipo de ganho que se repete.
Para SA2 a expectativa honesta é 20–30 fps nas fases abertas, com LOD e *step*.

### 5.1.1 Endereçamento e heap — o que trava antes de qualquer desenho

Três diferenças que não aparecem no port do SA1 como problema novo, mas que precisam ser
resolvidas no Z1, antes de existir imagem na tela:

1. **Endereços absolutos.** O residente linka em `0x8c010000`, cada programa de fase em
   `0x8c500000`, e o código lê âncoras em `0x8c0000xx` (vetores do boot ROM, tabela de
   bibliotecas) além de dados com ponteiros `0x0c`/`0x8c` gravados no disco. São 126 linhas
   em `config/addresses.txt`. No Zeebo o `.mod` roda em endereço de heap arbitrário: precisa
   do mesmo par `zrebase.h` + arena `zdc_ram` do SA1 (compilação com base relativa + mapa
   por região), não de um link em `0x8c...`.
2. **Heap do jogo = 4 MB.** `sbinit.c` faz `syMallocInit(MEMORY_END - 0x400000, 0x400000)`.
   No Zeebo o heap é de 32 MB e é dele que saem VBO, texturas decodificadas e buffers de
   áudio. O port tem de trocar a arena do `syMalloc` (é o que o `zdc_ram` faz no SA1) e
   recontar o orçamento — 4 MB não comportam uma fase de SA2.
3. **Overlays.** 43 programas de fase + chefes + Chao precisam do carregador de overlay com
   flush de D-cache/invalidate de I-cache (`IMemCache1`) e do conjunto `.ovl` casado com o
   `.mod`: o SA1 já paga esse preço com 249 `.ovl` e o erro clássico documentado lá
   (rodar um `.mod` antigo ao lado de `.ovl` novos) vale igual aqui.

### 5.2 GPU / RAM de vídeo
VBO por modelo + texturas 565/4444: uma fase de SA2 tem mais geometria que SA1 (land + objetos
+ 2 personagens + efeitos). Orçamento de trabalho: VBO 4–8 MB, texturas 4–8 MB, resto do heap
para o `.mod` e overlays. O `scache` de 768 KB do SA1 é pequeno para SA2; planejar 2–4 MB e
medir. Sem stencil: sombras de SA2 (blob/projeção) precisam de fallback (alpha ou skip).


**Medido nos arquivos do disco US** (191 arquivos de textura `LANDTX*`, `OBJTEX_STG*`, `BGTEX*` e os
64 `E????TEXTURE.PRS`, descomprimidos com `build/prskit`; `tools/zeebo/textures.py`):
- **8.211 texturas PVRT**, 171,0 MiB armazenadas, **413,4 MiB decodificadas para 16 bpp** somando
  o jogo inteiro (com cadeia de mip). Nenhuma paletizada nessa amostra.
- Formatos: RGB565 VQ+mip 2.841, RGB565 twiddled+mip 3.929, ARGB4444 (574+124+78), ARGB1555 (159),
  small-VQ+mip 162. Tamanhos: 64×64 (3.057), 128×128 (2.363), 32×32 (1.462), 256×256 (861),
  512×512 (206).
- **Conjunto de trabalho por fase (terra + objetos + fundo): mediana 4,3 MiB, máximo 10,7 MiB**
  (`stg25`; depois `stg26` 8,9, `stg28` 8,8, `stg18` 8,2) em 16 bpp com mips. Eventos: até
  9,3 MiB (`E0106`). Ficam de fora desse número as texturas de personagem e as de HUD/menu
  (outros arquivos), a medir no próximo passo.
- Conclusão: cabe no heap de 32 MB com folga **se a fase decodificar só o seu conjunto**; dropar
  os mips (o Easy do SA1 faz isso em parte) tira ~25%. O PVR 16 bpp do SA2 é o mesmo formato
  que o decodificador do SA1 já cobre (twiddled, VQ, small VQ, mip).

### 5.3 Armazenamento
Medido (US, `gdi list`): **967,8 MiB** de arquivos; NAND de 1 GB no console e teto do guia
de 25 MB por jogo padrão / 50 MB premium para distribuição OTA (guia §2.3) — o SA1 ignora
isso e vai por eNAND/SD, e o SA2 deve seguir o mesmo caminho. O `.mod` do SA1 tem 24 MB e os
assets ficam em ZPAK fora do módulo.

O orçamento por categoria mostra onde está o peso: **áudio = 479 MiB (49%)** (`.adx` 330,2 +
`.afs` 148,8; os dois `EVENT_ADX*.AFS` são 145 MiB só de vozes de cutscene em dois idiomas),
**vídeo = 159 MiB (16%)** (10 `.sfd`) + 16,7 MiB de `.m1v`, **`.prs` = 272,5 MiB (28%)**
(modelos, texturas, fases — o que não é áudio nem vídeo), e só ~48 MiB de resto.

Por grupo (`tools/zeebo/inventory.py`, saída em `docs/zeebo/inventory-us.{md,json}`; agrupamento
por nome de arquivo, heurístico): **eventos/cutscenes 439,3 MiB** (vídeo 162,0 + áudio 145,3 +
modelos 58,2 + texturas 56,6 + dados 17,0); "outros" 310,9 MiB, dos quais **áudio 230,4 MiB**
(BGM); Chao 88,0 MiB (áudio 70,3); boss/título 42,3 MiB (áudio 32,9); e as **53 séries `STGnn`
somam só 87,4 MiB** (~1,6 MiB cada, só camera/set/landtex/overlay de dados). Ou seja: o jogo
em si (fases) é barato; o peso do pacote está em **cutscene + trilha**, não em geometria.
Esse número também ajuda o runtime: uma fase pesa ~2–3 MiB em disco, então streaming por fase é
viável sem sustos de heap.

Reduções:
- 10 `.sfd` → ou tocar como estão (159 MiB) ou MPEG-1 320×240 (~35–55 MiB; `pl_mpeg` do SA1 faz 5–11 ms/frame); ver §5.5;
- 137 `.adx` + 3 `.afs` → MP3 (BGM) + ADPCM (vozes/SFX), como no SA1; escolher 1 idioma de voz
  por pacote corta ~70 MiB de AFS de cara;
- `.prs`: manter PRS (política do SA1: nada de zstd/LZ4); ganho vem de meia resolução de
  textura e de cortar duplicatas entre fases (medir no inventário por fase).
Meta inicial: **≤ 450 MiB** (SA1 chegou a 419 MiB); fecha depois do inventário por fase.

### 5.4 Áudio
SA2 fala com o ARM7/AICA por dois caminhos, não por `sd_*` de nome plano: o driver da Sega
(`sdLibInit`, `sdDrvInit`, `sdMemBlk*`, `sdMidi*`, `sdSnd*`, `sdPstm*`) e o CRI ADX
(`ADXT_SetOutVol/Play/Stop/Pause/GetStat`) — **119 chamadas** em `src/`+`modules/`, com o
grosso em `src/sound/` (5.040 linhas) mais `sdk/sound/` e `sdk/sofdec/` (**37.757 linhas**).
No Zeebo não existe ARM7 nem AICA: trocar isso pelo `IMedia`. O SA1
já provou MP3 com loop exato e vozes ADPCM; SA2 tem muito mais bancos SFX e mais vozes
(2 idiomas), então o orçamento de 4 objetos simultâneos precisa de um mixer de software.

**Medido nos arquivos do disco US (cabeçalhos ADX/AFS lidos, nada decodificado):**
- 137 `.adx` = **164,6 min**, 330,2 MiB: 120 estéreo 32 kHz, 4 estéreo 44,1 kHz, 13 mono 22,05 kHz.
  Estimativa de tamanho como MP3 (não codificado ainda): 96 kbps estéreo / 56 kbps mono ≈
  **111 MiB**; ADPCM IMA 4 bit na taxa nativa ≈ 293 MiB — ou seja, **ADPCM não reduz quase nada**
  (ADX já é 4 bit); a redução de verdade só vem de MP3.
- Mais longas: `E210_SN1` 250,9 s, `BOSS_07` 249,0 s, `E210_SN2` 183,1 s, `BOSS_06` 175,0 s.
- `EVENT_ADX.AFS` (JP) e `EVENT_ADX_E.AFS` (EN): **2.678 clipes cada**, todos ADX mono 22,05 kHz,
  nenhum vazio, mediana 2,8 s / máx. 31,5 s, 156,7 min (JP) e 149,1 min (EN). Estimativa de MP3
  mono 48 kbps ≈ 54 / 51 MiB. Um idioma de voz por pacote economiza ~71–74 MiB de AFS.
  `DPETC/VOICE.AFS`: 383 entradas, 3,5 MiB.
- Consequência de runtime: 2.678 clipes curtos por idioma não cabem em "um objeto `IMedia` por
  clipe" sem custo de criação; reaproveitar o pool de vozes ADPCM do SA1 (`.zva`) ou concatenar
  por cena num contêiner, com tabela de offsets, e testar a latência de `IMEDIA_Play` no zeebx.

### 5.5 Vídeo (FMV)
Sofdec (`sdk/sofdec`, 32 mil linhas) não roda em ARM por caminho direto — não vale portar.
Reencodar os 10 `.sfd` para MPEG-1 e usar `pl_mpeg` (já integrado no SA1). Alternativa aceita
por muitos ports: cortar os FMVs na v1.

**Medido (sequence header MPEG-1 lido, nada decodificado):**
- **10 `.sfd` = 159,0 MiB, MPEG-1 480×336 @ 29,97 fps, ~2,4–3,4 Mbps**, com PES de áudio embutido.
  Maiores: `E0411` 33,3 MiB e `E0420` 31,8 MiB (~90 s cada).
- **15 `.m1v` = 16,7 MiB, já em 320×240** (30/29,97/24 fps; vídeos usados como textura em cenas).
  Entram no `pl_mpeg` do SA1 sem reencode.
- O SFD é MPEG-1 padrão: o `pl_mpeg` decodifica sem reencode. SA1 mediu 5–11 ms/frame em
  320×240; 480×336 tem 2,1× os pixels → **~10–23 ms/frame (estimativa, não medida)**, dentro do
  quadro de 33 ms numa cutscene sem jogo rodando junto. Duas rotas: (a) tocar os SFD como estão
  (159 MiB, zero reencode, risco de CPU) ou (b) reencodar para 320×240 a ~0,7–1 Mbps
  (~35–55 MiB + áudio). Decisão depende de medir um SFD no zeebx.

### 5.6 Save / entrada / rede
- Save: `sdk/backup` (7.263 linhas, VMU) → `zshinobi` (cartão próprio). O jogo escreve 3 saves
  de `0x4a0` bytes numa VMU de 10 blocos; o SA1 já tem o formato de cartão e o bom, é só mapear.
- Entrada: `src/system/pad.c` sobre Maple → `zhid` (Z-Pad/HID). SA2 usa analógico com curso
  maior e gatilhos; o SA1 já trata deadzone e diagonais.
- Rede/modem (`sdk/modem` 32 k, `sdk/network` 24 k): **fora de escopo**, não linkar.
- DLC/Chao online: fora de escopo.

### 5.7 Determinismo e demos
SA2 é mais sensível a replay que SA1 (rank A/B, Chao Race). Onde o port mexer em `rand()` ou
em ordem de desenho, comparar com o build PC/DC. O `hash_ref` do SA1 (FNV do que chega ao GL)
serve como gate de regressão de desenho, não de lógica.

---

## 6. Plano por marcos (com gates verificáveis)

**Z0 — Árvore de pé (1–2 dias)**
`make dc-check` (não precisa de disco) para provar os 68 alvos e o `shckit`; criar
`tools/zeebo/inventory.py` que lê o disco extraído e emite o orçamento por categoria
(textura/modelo/áudio/vídeo) e por fase.
*Gate:* 68/68 imagens; relatório de tamanho com números reais.

**Z1 — Bring-up ARM (1–2 semanas)**
Plataforma do SA1 (EGL, heap, prints, watchdog) + `sdk/ninja` compilado para ARM com as
funções de matriz em C, **mais o item 5.1.1**: base relativa (sem linkar em `0x8c...`), arena
de heap no lugar dos 4 MB do `syMalloc`, e carregador de overlay com `IMemCache1`. Sem
desenho: residente sobe, roda N frames, imprime `GETUPTIMEMS`.
*Gate:* `.mod` bootando no zeebx, 600 frames sem fault, `novfp` = 0 VFP.

**Z2 — Compilador de chunk + 1 cena (2–4 semanas)**
`vlist → VBO`, `plist → IBO`, `njCnkEasyDrawModel`/`SimpleDrawModel`/`Object` por cima,
materiais/blend PVR→GL, texturas PVR. Uma fase (City Escape) com land + Sonic parado.
*Gate:* screenshot comparável com referência PC/DC (razão de cor por região ~1,0, como no SA1),
triângulos/frame e ms/frame no HUD.

**Z3 — Cobertura de desenho (3–5 semanas)**
Formatos restantes (`SH`, `IN`, `VNX`, `D8`, `Multi*`), transparência ordenada, fog, sprites 2D,
HUD, sombras sem stencil, motion (animação) desenhando esqueleto animado.
*Gate:* fase jogável com Sonic/Tails animados e HUD; `hash_ref` estável entre builds.

**Z4 — Sistemas de jogo (3–4 semanas)**
GDFS→ZPAK (streaming por fase), tasks/fibras, colisão (`mesh.src` portado para C/ARM),
pad, save, menu, eventos/mini-eventos, radar/objetivos.
*Gate:* City Escape completa do início ao fim (com cutscene inicial e resultado).

**Z5 — Áudio e vídeo (2–3 semanas)**
ADX→MP3/ADPCM, bancos SFX, mixer de 4 objetos + vozes; FMVs em pl_mpeg.
*Gate:* BGM + vozes + SFX na fase; FMV com 0 frames perdidos.

**Z6 — Matriz de fases e performance (contínuo)**
Script de matriz (como `stage_matrix.sh` do SA1) sobre as 43 fases + 8 chefes; julgar por
contato-visão + ms/frame; LOD, distância de desenho, resolução dinâmica, corte de partículas.
*Gate:* todas as fases com imagem plausível; nenhuma acima de 50 ms/frame.

**Z7 — Pacote**
eNAND/ZPAK, localização PT-BR, menu de opções, congelamento de build reprodutível.

Fora do MVP (depois): 2P split-screen, kart, Chao completo, modo batalha, multiplayer.

---

## 7. Riscos

| Risco | Impacto | Mitigação |
|---|---|---|
| Soft-float em animação/colisão/lógica | 15–20 fps em fase aberta | `Q16`/LUT como no SA1; LOD agressivo; medir instruções por fase |
| Compilar chunks por formato custa caro no load | engasgo ao trocar de área | cache em ZPAK de VBO/IBO pré-cozidos por fase (arquivo derivado, não asset original) |
| Luz de hardware é software no Adreno | custo por vértice volta | cores pré-cozidas por vértice; GL lighting só onde é dinâmico |
| Sem stencil no console real | sombras de SA2 | fallback alpha/blob; opção de desligar |
| Falta do disco US v1.008 | não há dados nem assets | ripar do acervo próprio; sem disco o trabalho para em Z1 |
| Heap de 32 MB com VBO+texturas maiores | OOM em fase grande | orçamento por fase medido no Z2, scache 2–4 MB, texturas por área |
| 1,19 GB de assets para 1 GB de NAND | não instala | reencode: FMV 320×240, áudio MP3, textura meia-res, cortar duplicatas |
| Divergência de demo/replay | rank e Chao Race errados | comparar por estado/tick com a referência DC; não confiar em `hash_ref` para lógica |

---

## 8. Próximos passos concretos

1. Ripar/extrair **SA2 US v1.008**. A extração não precisa ser caseira: o repo já lê `.gdi`
   e valida os arquivos contra `config/us-disc.sha256` (`tools/dc_iso.py`, `tools/gdi/`), e
   aceita `orig/SONIC2/` + `1ST_READ.BIN` já extraídos.
2. `make dc-check` na árvore (não precisa do disco — o Makefile diz "Without the disc, make
   dc-check builds and sums the port's objects") para validar toolchain e os 68 alvos.
3. Rodar o inventário de assets e fechar o orçamento MB por categoria e por fase.
4. Copiar do port SA1 a camada de plataforma (`platform/`, `assets/`, `zgdfs`/`zfile`,
   `zfpu`, `zthreads`, `zshinobi`, `zhid`, `zaudio`, `zmovie`) para `ports/zeebo/` daqui,
   com licença/atribuição preservadas.
5. Começar Z1: `sdk/ninja` em ARM com matemática em C, sem desenho.

Sem disco, o item 1 é o único bloqueio duro.

---

## 9. Licença, build e disciplina de repositório

**Licença.** O README do upstream é explícito: MIT só para `Makefile`, `dc.mk`,
`config/**/*.mk`, `config/**/*.ld*`, `.github/`, `engine/`, `tools/` e `tests/`;
*"This project grants no license for the rest of the repository"* — ou seja `src/`,
`modules/` e `sdk/` (o jogo em si) não têm licença concedida. Consequências práticas para o
port, iguais às que o SA1 já adotou: o port vive em `ports/zeebo/`; assets de disco, GDI e
`1ST_READ.BIN` nunca entram no git; shims derivados do decomp ficam no diretório do port.

**Como plugar no build.** O mecanismo do port Dreamcast é `#ifdef NONMATCHING` no código
compartilhado + `config/dreamcast.mk` listando `DC_REPLACED` (objetos que substituem os
originais) e `DC_ADDED` (que entram na imagem). Um port Zeebo deveria espelhar isso num
`config/zeebo.mk` próprio com `ZEEBO_REPLACED`/`ZEEBO_ADDED` e um alvo `make zeebo-mod`,
sem tocar no caminho `DREAMCAST` (que continua sendo o build de referência para comparar
imagem e comportamento).

**Tradução de asm.** `tools/split.py` + `build/shckit` traduzem SHC → GNU as **para SH-4**;
no ARM isso não serve. Arquivos com corpo `#pragma inline_asm` precisam de corpo C alternativo
(como `zarm11_asm.h`/`zfpu.c` no SA1) e os `.src` ficam fora do link ARM.

**Não quebrar o upstream.** `make lint`/`make format` (clang-format/clang-tidy) e `make check`
rodam na árvore inteira; qualquer arquivo novo no jogo precisa continuar passando. O jeito
seguro é não editar `src/`/`modules/`/`sdk/` fora de guardas `NONMATCHING` e concentrar o port
em `ports/` + `engine/zeebo/`.

**Testes.** O repo tem harnesses de host (`tests/`, `test_*.py`) que o port não deve quebrar;
o SA1 mantém os seus (`ports/zeebo/tests`, `make host-selftest`) — repetir o padrão é o que
permite provar blend, matriz e formato sem o console.
