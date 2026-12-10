# Otimizações pendentes (a resolver em breve)

Registro de itens de desempenho já identificados e medidos, mas ainda **não implementados**. Cada item diz de onde vem
a evidência, o que mudar, como provar que não quebrou e o que fica de fora. Quando um item for feito, mova-o para
`ports/zeebo/PATCHES.md` com a medição e marque aqui como feito (com o hash do commit).

Última atualização: 09/12/2026 (revisada após auditoria contra `PATCHES.md`; ver "Correções" no fim). Origem da
evidência: perfis de PC por amostragem no zeebx (`PATCHES.md`, seções "Perfil real da fase" e "Segunda rodada de
otimização") e comparação com o SA1 (`~/projects/sonic-adventure-zeebo`).

## Prioridade atual (reavaliada com o 2º perfil)
Linha do tempo medida (disparos de timer em 300 s virtuais, mesma lista de teclas, City Escape): **2686** (base)
-> **3862** (+44%, `sqrtf`/FSRRA rápidos) -> **4433** (+14,8%, detecção de mudança de textura, `8a67aa2`).
Depois disso o soft-float ainda é ~52% (`__aeabi_fadd` 21,6%, `__mulsf3` 21,3%) e os chamadores são:
`njCnkSimpleVertexVN` 16,0 M, `njDirectDrawD8` 14,5 M, `njCnkSimpleTexture` 10,0 M, `njCnkSimpleVertexVNNF` 8,3 M.
1. **P4 (kernels Chunk Simple VN/VNNF/Texture)** passa a ser o primeiro alvo (é o que a sessão tem em andamento).
2. **P1 (`njDirectDrawD8`)** vem em seguida; ver as ressalvas dele (o corpo gerado já é enxuto).

---

## P1 — `njDirectDrawD8` (e família `njDirectDraw*`) em ponto fixo / ASM ARM1136

**Estado:** pendente. Prioridade média: era o maior alvo no 1º perfil; no 2º, `njDirectDrawD8` fica atrás de `njCnkSimpleVertexVN`.

**Evidência (zeebx, City Escape, modo 5)**
- **1º perfil** (antes do `sqrtf` rápido): soft-float da libgcc = 81% das instruções: `__aeabi_fadd` 26,8%, `__mulsf3`
  24,3%, `__divsf3` 15,6%, `__nesf2` 5,6%. Chamadores (LR): `njDirectDrawD8` 27,9 M de 91,6 M de amostras, `sqrtf` 26,8 M,
  `njDirectDrawD8Clip` 4,2 M. Os kernels Chunk Easy escritos à mão ficaram em 0,13% (por isso não deram ganho).
- **2º perfil** (depois de `sqrtf`/FSRRA rápidos e do cache de textura): soft-float 52%; `njDirectDrawD8` 14,5 M (queda
  de 27,9 M porque o `sqrtf` saiu do caminho). **O que domina agora é o Chunk Simple** (VN 16,0 M, Texture 10,0 M, VNNF 8,3 M).
- A sessão avaliou o D8 gerado e o achou **já enxuto: ~15 multiplicações e 11 somas por vértice**. Q16 reduz o custo do
  soft-float por operação, mas não o número de operações: o ganho esperado é menor do que o 1º perfil sugeria.
- `njDirectDraw*` desenha o terreno da fase (`world_land_draw_entries`, `src/collision/world.c`). Código: `sdk/ninja/
  njDirectDraw.src`, `njDirectDrawClip.src`, `njDirectClipLit.c`; a tradução usada no ARM é
  `ports/zeebo/src/gen/njDirectDraw_src.c` (gerada por `tools/zeebo/asm2c.py`). O formato D8 guarda u/v numa palavra
  (metades altas de dois floats); ver `sdk/include/nj_direct_draw.h`.

**O que fazer**
- Reescrever o laço por vértice (matriz 4x4 de XMTRX, divisão por |z|, escala/centro de tela, profundidade 1/|z|) em
  **Q16/Q24 com `SMULL`/`SMLAL` e `CLZ`** para o recíproco (tabela + uma iteração de Newton), no estilo do
  `zarm11_asm.h` do SA1 (`ports/zeebo/zarm11_asm.h`, 212 linhas). Tratar `D8Clip` (recorte do plano próximo) junto.
- Mesma ideia para `sqrtf` / `FSRRA` por inteiro com `CLZ` + Newton (hoje há versão em C sem divisões:
  commits `6537979`, `483c503`).
- Ordem sugerida (após P4): (1) `njDirectDrawD8`, (2) `njDirectDrawD8Clip`, (3) variantes lit (`njDirectClipLit`).
  O `sqrtf`/FSRRA já foi feito em C (ver `PATCHES.md`); uma versão com `CLZ` só vale se o perfil mostrar que ainda pesa.
- **Já rejeitado pela sessão (não repetir às cegas):** trocar `__mulsf3`/`__addsf3`/`__divsf3` e as conversões da libgcc
  por C inteiro. Foi igual ao hardware bit a bit em 20 M casos no host, **mas a fase rodou mais devagar (3546 contra
  3994 disparos)**. Ponto fixo/ASM só vale onde a conta cabe em poucas instruções `SMULL`/`SMLAL`; medir antes de adotar.

**Gates de aceitação (todos)**
1. **Oráculo SH-4** (QEMU com os `.o` reais, `ports/zeebo/tests/sh4/`): novo caso por função, tolerância declarada. O
   ponto fixo muda arredondamento; documentar a diferença máxima em ulps e **não** relaxar além da tolerância atual
   (32 ulps) sem justificar. Rodar os casos um de cada vez (rodadas paralelas dividem `/tmp/sh4oracle` no ryzen).
2. **Imagem:** mesmo quadro TA antes/depois (hash de quadro e `glReadPixels` em ≥ 8 quadros); a diferença de pixels
   tem de ser 0 ou explicada (x/y de tela com arredondamento, como no caso do Chunk).
3. **`tools/novfp.sh`: 0 instruções VFP** no ELF (o ARM11 do Zeebo não tem VFP).
4. **Medição:** disparos de timer em 300 s virtuais no zeebx com a mesma lista de teclas (referência atual: **4433**) e
   perfil de PC antes/depois; reportar a fatia do soft-float. Um ganho que não aparece nos disparos não conta (foi o caso
   dos seis kernels Chunk Easy: 2686 contra 2683).
5. Sem regressão de estabilidade: soak de 600 s virtuais em City Escape sem trap.

**Ressalvas / riscos**
- Ganhos medidos no **zeebx**, que não cobra custo de GL nem de pixels; **nunca validado no Zeebo real**.
- Overflow em Q16 perto da câmera (|z| pequeno) e perto do infinito; cobrir com casos de fronteira no oráculo.
- O SA1 não tinha exigência de bit-compatibilidade com o SH-4; aqui ela existe (oráculo).
- O perfil tem viés (JIT só para em fim de bloco); reconfirmar com o interpretador depois da mudança.

---

## P2 — Culling antes de transformar no terreno (`world_land_draw_entries`)

**Estado:** pendente. Lição do SA1: culling/LOD rendeu mais que micro-otimização (distância de desenho em 50%, corte de
animação distante, poda de `polygon_sweep`).
- Descartar entradas totalmente fora do frustum antes de chamar o drawer direto (esfera envolvente por entrada).
- Distância de desenho configurável (ver `drawdist.cfg` do SA1) como alavanca de FPS; padrão 50% a validar visualmente.
- Gate: hash de quadro com a mesma câmera (a diferença deve ser só o que ficou fora da tela) + medição de timer.

## P3 — `zeebo_ta_decode` (~10,7%) e `tw_index` (7,5%)

**Estado:** parcialmente feito (`8a67aa2`, +14,8%): `tw_index` por espalhamento de bits, hash em palavras de 32 bits e
serial de VRAM (`zeebo_vram_serial`) por entrada do cache, com reconferência forçada a cada 120 desenhos.
**Falta:** as texturas paletizadas (formatos 5 e 6) ainda são sempre re-hasheadas (`njPalette.c` escreve a paleta fora do
serial). As decodificações completas acabam por volta do quadro 1670 (250 no total): o custo de carga é pontual; o
contínuo é o hash de detecção de mudança.
**Risco não testado:** o serial supõe que só `kmiCopyToFrameBuffer` escreve textura não paletizada; testar outra fase com
streaming de textura.

## P4 — Demais kernels Chunk (Simple/VNNF/VNX/SHV...)

**Estado:** **em andamento e agora o 1º alvo.** A família Easy (feita à mão, `ea8ef53`) valia 0,13% e não rendeu. No 2º
perfil os que pesam são `njCnkSimpleVertexVN` 16,0 M, `njCnkSimpleTexture` 10,0 M e `njCnkSimpleVertexVNNF` 8,3 M. Os
arquivos da sessão estão em `ports/zeebo/pending/` (`njCnkSimple*`, `cnk_simple_kernel.h`) com o caso de oráculo
`cases/cnksimple.c`. Mesmos gates do P1. Faltam também VNX, VNX1, SHV, SHVN e VI (não são quentes hoje).

## P5 — Pacote de processo (acelera o desenvolvimento, do SA1)

- Cache de overlays por conteúdo e `-MMD`/`flock` no build (no SA1 o build foi de 453 s para 41 s).
- Gate de regressão por hash de quadro (`hash_ref.sh`/`frame_hash.sh`/`check.sh` do SA1) no lugar de conferência manual.
- Histograma de chamadores por endereço de retorno (`tools/instr.sh` do SA1) antes de mexer em qualquer função.
- Matriz de fases no ryzen (`remote_matrix.sh` do SA1) com `tools/zeebo/ryzen.sh`.

---

Não feito neste documento: áudio (ADX→MP3/ADPCM) e FMV (10 `.sfd` via `pl_mpeg`), que são o marco Z5 do plano
(`PLANO-PORT-SA2-ZEEBO.md`).

---

# Dicas do SA1 Zeebo para acelerar o SA2

Levantadas em 09/12/2026 da história do SA1 (391 commits, 20/11 a 08/12/2026, branch `zeebo-port` de
`~/projects/sonic-adventure-zeebo`) e dos docs dele em `ports/zeebo/docs/` (`otimizacoes-propostas.md`, `pdca-build.md`,
`licoes-sonic-mania-dreamcast.md`, `qwen-cpu-zeebo-uteis.md`, `relatorio-oportunidades-otimizacao-2026-12-03.md`).
Os docs de Mania, GTA3, RE4DC e Qwen são estudo de técnica: nada copiado; manter assim (licenças diferentes).

## Cronologia resumida do SA1 (referência de ritmo)
- 20–21/11: port BREW/ARM11/GLES1.1 nasce; `zkamui` (stubs de Kamui), bench float soft x ponto fixo, texturas no GLES, logo SEGA no zeebx.
- 22/11: filmes Sofdec tocando com `pl_mpeg` (vídeo 00:30, som pelo `IMedia` 00:35, leitura de bits mais rápida, pulo de quadros B); kernels do `njModel` e luz em C.
- 23/11: lote de strips opacos, perfil por task (`PROF=1`), PRS, overlays para os 204 eventos, matriz de fases no ryzen, build 453 s -> 41 s.
- 24/11: áudio completo (MP3 pelo DSP, vozes IMA ADPCM, mixer por software, SFX renderizados no host).
- 25–26/11: Z-Pad, menu de debug, cortes de RAM, distância de desenho configurável (padrão 50%), NN10 fechado.
- 01/12: filmes 448p, HUD de profiler em tela, 3D em sub-resolução com HUD nativa 480p, censo de 15.955 texturas.
- 02–03/12: 18 + 40 wrappers `f__*` de `asm.o` trocados por C/ASM ARM1136, `sqrtf`/`sa_fsrra` em inteiro (`UMULL`), culling e LOD de animação/IA, ZPAK v1 + ZSF2 (eNAND 1,52 GB -> 418 MB).
- 04/12: PT-BR (menus e texturas em pak próprio, com gate de desenho). 08/12: gates de áudio e release.
Do primeiro quadro ao jogo completo (áudio, FMV, PT-BR): ~18 dias de calendário.

## Otimização (onde está o ganho)
1. **Trocar os `f__*` por C e ASM ARM1136** (`SMULL`/`SMLAL`/`CLZ`/`LDMIA`/`STMIA`, `UXTB16`). Foi o grande ganho do SA1.
   Referência: `ports/zeebo/zarm11_asm.h` (212 linhas) e `zfpu.c` (44 entradas nativas). Funções quentes que o SA1 listou:
   `sa_ftrv`, `vector_inner_product*`, `matrix_calc_point`, `polygon_find_*`, `njProjectScreen`, `njClipZ`.
   Validar com paridade no host (`host-selftest`) + fuzz + `novfp.sh` + `instr.sh` + `hash_ref`.
2. **Culling/LOD antes de transformar** rendeu mais que micro-otimização: distância de desenho 50%, corte de animação
   distante, LOD de IA (Tails), poda de `polygon_sweep`. No SA2: descartar entradas de `world_land_draw_entries` fora do
   frustum antes do drawer direto.
3. **Cache de matriz:** cache da modelview cortou 34% das `LoadMatrixx`; inversa de matriz nos welds com cache por
   comparação (até ~4%); identidade empilhada deve virar cópia no lugar de `mul4x4`; não recalcular `njDetMatrix` sem mudança.
4. **Estado GL:** o batching opaco do SA1 já funcionava (6 draws/quadro); 155 de 161 draws eram translúcidos, um por strip, e a
   ordem por z impede agrupar. Juntar strips sem vértices degenerados desenha geometria espúria (10.659 pixels diferentes):
   só unir com degenerados.
5. **Texturas:** 16 bpp (`TEX16`), modo PS1 PALETTE4/8 + Fast-Alpha, ATITC (sem encoder ainda); upload só no começo do quadro
   (GPU Adreno com binning não gosta de alterar textura já usada no quadro).
6. **Resolução dinâmica:** 3D em sub-resolução + HUD 2D nativa via `glCopyTexSubImage2D`. Só ajuda fill; o gargalo é CPU.
7. **Compilação:** no SA1 o código do jogo sai em `-O3 -fno-tree-vectorize` e os arquivos do port em `-Os`; sem
   `-ffast-math`; flags `-ffp-contract=off`, `-fno-strict-aliasing`, `-fwrapv`, `-mfloat-abi=soft`. **No SA2 hoje:** jogo em
   `-O2` (`SA2_OPT` em `tools/zeebo/build_game.sh`, com `-fno-tree-loop-distribute-patterns` por causa de laços que
   viravam `memcpy`) e port em `-Os` (`ports/zeebo/Makefile`). Testar `-O3` só nos arquivos quentes é barato, mas medir
   tamanho do `.mod` e os disparos de timer; não conferi se `-ffp-contract=off` está nas flags do SA2.

## Processo (como acelerar o desenvolvimento)
8. **Build 453 s -> 41 s:** `gen_traps` lê o ELF direto, `gen_ovl` com dicionário e cache por conteúdo (inclui o hash do
   compressor), `flock`, `-MMD`. Ciclo 2 do PDCA (`pdca-build.md`): `make all` como pré-requisito, cortar cópias de 100 MB,
   cache por hash de `full.o`, variantes como alvos que compartilham objetos, `lld` no lugar do `ld`. O SA2 tem 865 objetos
   e 68 overlays: o cache por conteúdo vale a pena.
9. **Gate de regressão por hash de quadro** (`hash_ref.sh`, `frame_hash.sh`, `hash_gate.sh` em `ports/zeebo/tools/` e `ports/zeebo/check.sh`): toda otimização do
   SA1 foi provada com "hash IGUAL". No SA2 hoje é `glReadPixels` em ~8 quadros; vale padronizar em script.
10. **Instrumentação por função antes de mexer:** histograma por endereço de retorno (`tools/instr.sh`), `prof_report.py`, HUD de
    profiler em tela (CPU/GPU/tasks/timeline 64F), contadores `vprof`. Perdeu-se ~1,5 h no SA2 com kernels Chunk que valiam 0,13%.
11. **Matriz de fases no ryzen** (`remote_matrix.sh` no SA1; `tools/zeebo/ryzen.sh` no SA2), julgando por contato-visão + ms/quadro.
12. **Telemetria de softlock/eventos** junto com `check.sh` (sequência de teclas e conferência).
13. **Documentação como trilho:** roadmap com estado real, handoff por dia, auditoria contra fonte primária (o SA1 corrigiu o
    próprio relatório de áudio/SD depois da auditoria).

## Ressalvas herdadas do SA1
- O zeebx não cobra o custo de GL nem de pixels: decidir ganho real com `FPSHUD=1` no Zeebo físico.
- Hipóteses não medidas no SA1: `SMLAD`/`SMUAD` (risco de overflow em Q15 sem normalizar) e faixa do `GL_FIXED` (Q16.16, ±32767,99998).
- `aee_GetUpTimeMS` chamado 396 vezes por quadro: cachear por tique derruba a resolução do timer do engine (60 Hz); investigar o uso antes.
- O SA1 não tinha a exigência de bit-compatibilidade com o SH-4 que o SA2 tem (oráculo): ponto fixo muda arredondamento.

---

## Correções desta revisão (09/12/2026)
Auditoria deste documento contra `PATCHES.md` e os arquivos do repositório (todos os caminhos citados existem; o `check.sh`
do SA1 fica em `ports/zeebo/check.sh`, não em `tools/`):
- A 1ª versão tratava o `njDirectDrawD8` como o maior alvo, com base só no 1º perfil. Corrigido: depois do `sqrtf` rápido
  e do cache de textura, o Chunk Simple domina, e o D8 gerado já é enxuto.
- Faltava registrar o experimento rejeitado (soft-float da libgcc por C inteiro: mais lento) e a base de comparação (4433).
- Faltava o estado real do P3 (já feito em parte) e as flags de compilação reais do SA2 (`-O2` no jogo).
- Itens do SA1 não conferidos no SA2: `-ffp-contract=off`, `-O3` por arquivo, `GL_FIXED`/`SMLAD` (hipóteses do SA1, sem medida).
- Fora deste documento, de propósito: áudio e FMV (marco Z5 do plano) e o fato de o SA2 ainda não ter `roadmap.md`/`todo.md`.

---

## Áudio: itens pendentes (09/12/2026)

Feito: BGM por `ADXT_*` -> IMedia/MP3 (`PATCHES.md`, "Áudio, primeiro caminho"). Falta, em ordem de impacto no que se ouve:
1. **Todos os MP3 do disco**: só `title`, `c_escap1`(+`_lp`), `item_get` foram convertidos. Sem MP3 a faixa fica muda (STOP). Converter as 137 (~165 MiB estimados) e checar o `_lp` de cada uma das 88 com laço; o laço é emendado só pelo aviso `DONE` (vão de emenda não medido).
2. **SFX (`sd*`, ~30 funções; 149 arquivos de stub)**: nada toca. Opção recomendada no relatório de áudio: amostras em tempo de execução num mixer (`IMediaPCM`), bancos SMLT v2 (SMPB de estágio com offset 0xFFFFFFFF ainda sem origem). Limite do aparelho: 4 objetos codificados + 4 MIDI ao mesmo tempo.
3. **Vozes** (`ADXT_StartAfs`, `event_adx*.afs`, 2678 clipes): hoje PLAYEND imediato. Converter para IMA ADPCM e tocar de buffer (pool ≤4 objetos, um deles é o MP3 da música).
4. **FMV** (`mw*`/`SFD_*`): **feito em tela cheia (10/12/2026, `PATCHES.md` "FMV: player Sofdec por software")**: pl_mpeg 320x240 + MP3 por `IMedia`, e0428 provado no zeebx (imagem, som correlação 0,988, sem vazamento). Pendente: os outros 9 filmes, japonês, fade-in, tempo real no aparelho, e os filmes de cena `.M1V` (sem imagem, `GetMvFrm` 0).
5. **`ADXT_GetTime`** vem do relógio da plataforma, não do DSP: pode divergir da posição real após pausa/stall (usado por `music_time`).
6. **`IMEDIA_EnableChannelShare(TRUE)`** não é chamado; necessário (hipótese, não testada) para mais de uma mídia ao mesmo tempo.
7. **Sem medida no aparelho**: latência, custo de CPU do IMedia/arquivo, comportamento de Pause/Resume e do `DONE` no DSP real.
8. **Clipping**: pico 32767 nas janelas de música; separar se vem do MP3 (normalização do conversor) ou do mixer do zeebx.
9. **Funções `ADXT_*` restantes ainda stub** (GetNumSmpl, GetSfreq, SetOutPan, ...): hoje não chamadas pelo jogo nesses caminhos; revisar se um caminho novo as chamar (`zeebo_stub_hit` mostra).

## SFX: estado e pendências (09/12/2026, ver `PATCHES.md` "SFX, primeiro caminho")
Feito: camada `sd*` em C (`src/zsd_zeebo.c`) com RAM de som de 2 MiB, mapa de bancos, SMLT v2/SMPB, ADPCM AICA (testado contra ffmpeg), notas MIDI → clipe WAV mono 22,05 kHz → IMedia; `sound_load_file` volta a carregar os MLT. Prova só por `--dump-audio` no zeebx.
Atualização (SMSB, ver `PATCHES.md` "sequências SMSB, status, note-off, pan"): feitos — sequências SMSB renderizadas em clipe (`sdMidiPlay`), `sdMidiGetStat/Stop/SetVol/SetPan`, CC/PC de sequência na porta (o anel `0x8005` é nota da porta 2, programa 5, dado pela sequência de preparo banco 2 nº 31), banco por CC `0x20`, note-off de laço, pan estéreo no note-on. A "rajada" de notas na carga é o jogo pedindo `0x801e` (resultados) uma vez por chamada, não reenvio por status falso.
Pendente, por ordem de impacto: (1) ouvir os efeitos e conferir pan estéreo no zeebx (L≈R no anel) e o filtro AICA; (2) volume/pan/pitch durante o clipe (`sdMidiSet*` depois do início, `sdMidiSetPitch`), envelope AEG/LFO/filtro, `sdMidiPause/Continue`; (3) sequências >1,5 s e laço segurado >1,5 s (hoje cortam); (4) mixer `IMediaPCM` próprio (polifonia sem 1 IMedia por clipe); (5) decidir o corte ±0x7fff do ADPCM contra áudio ouvido; (6) memória: RAM de som 2 MiB + 6 buffers estéreo; (7) voz (banco 3 `b03_*.mpb`, agora com o banco certo por CC `0x20`) e MPB de chefes; (8) um módulo com código diferente (`-DZSD_*`) caiu aos 0,5 s sob `--dump-audio` — investigar sensibilidade a layout; (9) nenhum efeito de sequência é tocado pelo teste de fase (só `zsd_seqtest`): achar uma fase/cena que toque `SOUND_SEQUENCE`.

## Corridas longas (10/12/2026, ver `PATCHES.md` "Corridas longas")
Feito e medido: 1500 s virtuais jogando (direita + pulo) sem falha: 6 estágios carregados (13, 21, 16, 14, 9, 18), heap sem vazamento, 21,3 disparos/s, sem queda de taxa; correção de ponteiros `0x8c5xxxxx` nos dados crus do `stgNN.prs` (loader.c) que derrubava o stg21.
Pendente/não verificado: (1) tela de resultados e anel de meta (o estágio sai de CLEAR_FADE direto ao evento 350 do menu; a sequência da história Hero não avança: `event_sequence_index` 0, evmesH1 nunca carrega; veja se o menu Story escolhe mesmo a história e se `sequence_apply_step` segue); (2) a heurística de rebase do arquivo do estágio pode reescrever um inteiro/cor `0x8c5xxxxx` (nenhum visto); só stg21 foi comparado antes/depois, os outros estágios carregam mas não foram inspecionados; (3) `kmSetUserClipping` (377 k chamadas/1450 s) sem efeito: recorte de TA ignorado (HUD/tela dividida/sombras); (4) evento 350 sem voz (nenhum `ADXT_StartAfs`); (5) o resumo do zeebx guarda só as últimas ~1000 notas: use `--serial` para linha do tempo; (6) taxa em estágio 14-20 q/s (alvo da política zquality ~21): sem medida no aparelho; (7) corridas com GPU=0 (vision com GPU=1 só em 6 quadros).


## História real Hero (10/12/2026, ver `PATCHES.md` "História real")
- **Verificado:** título→aviso sem cartão→menu→Story→Hero→evento 0 (322 s virtuais)→City Escape real (modo 4/5, demo=0) →(atalho `clear_test.txt`) resultado→emblemas→`seq/step 0x102`→Big Foot carregado.
- **Pendente:** (1) chegar ao Goal Ring jogando: o caminho real vira à direita no muro (~z 9350) e há o mini-evento do robô GUN nas escadas; o roteiro cego não passa; a repetição do pad do demo diverge (causa em aberto). Precisa de um piloto por posição/waypoints ou de uma repetição determinística. (2) Desempenho: 1 min de jogo ≈ 5 min virtuais (~11,5 passos/s); City Escape inteira (~3-5 min de jogo) custa 15-25 min virtuais, o evento 0 sozinho 5,4 min. (3) Os outros 9 filmes e as vozes AHX nos eventos da história continuam NÃO verificados. (4) Salvar de verdade (cartão virtual) não existe: o caminho é REFUSED. (5) Qualidade de render GPU=1 do evento 0 (fundo azul liso onde faltam cenários: céu/cidade, flares grandes) não investigada.

## Lógica x desenho (10/12/2026, ver `PATCHES.md` "Lógica desacoplada")
- **Feito:** passos de lógica extras sem desenho (`zc_steps`, knobs `zc_enable/zc_fixed/zc_max`, arquivo `zc.txt`): 0,19x → 0,31x (3 passos) → 0,43x (10 passos, 2,8 q/s) de velocidade de jogo; 11,4 → 6,3 → 2,8 quadros/s.
- **Pendente (o que decide o tempo real):** o passo de lógica custa ≈37 ms (orçamento 16,7 ms). Perfilar tasks/colisão/física (`task_step_all`, `collision_collide_all`, soft-float) e cortar >2x; só então 1,0x é possível. O desenho (≈23 ms) + render/flip (≈30 ms) por ciclo é o segundo custo; "pular o desenho quando atrasado" já é o que o teto faz.
- **Não verificado:** aparelho real, latência de entrada, sincronismo de eventos/FMV, demos gravados, 2 jogadores.

## Passo de lógica reduzido (10/12/2026, ver `PATCHES.md` "Custo do passo de lógica da City Escape real")
- **Feito:** o "passo de 37 ms" era 22 ms de desenho por passo (`present_step` no laço de `stage_run`): removido (exato, hash de pos/spd igual); `world_collect_near_players` com corte por bits antes do `sqrtf` (mesh 1,32 → 0,33 ms). Lógica real ≈ 8-9 ms/passo (meta <15 ms atingida). Velocidade de jogo: padrão 0,18x → 0,28x (16,7 q/s); teto 3 0,61x (11,8 q/s); teto 6 0,84x (8,2 q/s); fixo 8 0,98x (7,3 q/s).
- **Pendente:** o gargalo agora é o desenho (~65 ms fixos/quadro: `task_draw_all`, TA, soft-float). Restam na lógica: tasks nível 0 (~1,7 ms), nível 1 (~1,1), nível 2 (~0,9), `sqrtf` soft-float (iteração de Newton; trocar por raiz inteira exata mudaria bits). Decidir `zc_enable` (teto 6 = 0,84x a 8 q/s) por produto.

## Custo do quadro desenhado (10/12/2026, ver `PATCHES.md` "Custo de um quadro desenhado")
Feito: timer do applet por prazo (ciclo 60,8 → 45,7 ms), `zeebo_ta_submit` sem float (5,0 → 3,3 ms, fluxo TA idêntico). Restam ~35 ms de trabalho por quadro: terreno 12 ms (`njDirectDrawObject` no nível 1), outras tasks do nível 1 ~7 ms, nível 2 3,7 ms, submit 3,3, GL do applet 1,5, lógica 4-9. O zeebx cobra a espera de retraço na troca: um ciclo é múltiplo de 16,67 ms, então o alvo concreto é **trabalho < 33,3 ms (30 q/s)**; faltam ~3 ms. Candidatos: LOD do terreno (`ZQ_FAR_LAND` 450 = −1,8 ms, precisa de julgamento visual em movimento), lote/ordem de `put` na decodificação, D8 só se o terreno continuar >10 ms.

## Terreno D8 à mão e `.bss` −5 MiB (10/12/2026, ver `PATCHES.md` "Terreno: njDirectDrawD8/D8Clip à mão")
- **Feito:** `njDirectDrawD8` e `njDirectDrawD8Clip` em C à mão (sem a 4ª linha da matriz, sem multiplicar por w == 1, `1/|tz|` por divisão). Bit a bit igual à tradução com `ZD8_EXACT` (0 diferenças em 4000/1800 chamadas, 13 852 near clips); no modo entregue diferença < 1e-3 px. **DRAWALL 23,21 → 19,00 ms (−4,2), terreno 11,11 → 8,17 (−2,9), 23,45 → 28,45 q/s, 0,404x → 0,472x (zc off); teto 3: 14,81 q/s 0,755x; teto 6: 10,79 q/s 0,931x; disparos em 300 s 9473 → 9609.** Meta de 6 ms não atingida (−4,2 no desenho; −2,9 só no terreno).
- **Pendente (por ordem):** (1) `njDirectDraw`/`njDirectDrawClip` (ambiente/luz) têm o mesmo desperdício (4ª linha + `zasm_rsqrt`): medir quantas chamadas fazem no terreno (perfilador de PC está em ryzen) e portar com o mesmo oráculo de comparação (`ZD8_CHECK` é o modelo); (2) dobrar `sx/sy` nas linhas da matriz (−2 mul/vértice, erro ~1 ulp); (3) `njDirectClip` por cabeça (30 chamadas de float) e `zasm_xmtrx_load` (laço de 16 com contadores de depuração) por chamada; (4) conferir por visão um quadro GPU=1 do terreno (não feito; só o erro numérico foi medido); (5) o ciclo está em ~35 ms: faltam ~2 ms para o patamar de 33,3 ms (30 q/s sem zc) — `ZQ_FAR_LAND` 450 (−1,8 ms, corta o horizonte) é a alavanca conhecida, não julgada a movimento.
- **Memória (feito):** `sq_owner` (−1 MiB; só diagnóstico, `ZEEBO_SQ_OWNER`), `texbuf` 4→2 MiB (com guarda `w*h*4`), `zeebo_vram` 8→6 MiB (`kmiTXalloc` falha com 3 e anota). `.bss` 44 849 856 → 39 608 128 B. Verificado: teste de fase 300 s, demo de 1400 s (6 fases de demo), menu/Hero. **Não verificado:** chefes, Chao, 2P, textura > 1 MiB, heap do aparelho; a reação do jogo a `NOT_ENOUGH_MEMORY` (nunca ocorreu: pico de VRAM medido 3,9 MiB < 6 MiB). Não mexi em `zeebo_ram`, `ta_pos`, `sq_ring`.
- **Aviso conhecido (anterior a este trabalho):** `SA2G first bad row` na fase 21 do demo (linha do anel TA com vértice na palavra 4): aparece também na build base; sem o `ZEEBO_SQ_OWNER` o relatório não diz mais quem abriu a linha (ligar `-DZEEBO_SQ_OWNER` para investigar).
