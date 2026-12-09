# Otimizações pendentes (a resolver em breve)

Registro de itens de desempenho já identificados e medidos, mas ainda **não implementados**. Cada item diz de onde vem
a evidência, o que mudar, como provar que não quebrou e o que fica de fora. Quando um item for feito, mova-o para
`ports/zeebo/PATCHES.md` com a medição e marque aqui como feito (com o hash do commit).

Última atualização: 09/12/2026. Origem da evidência: perfil de PC por amostragem no zeebx (`PATCHES.md`, seção
"Perfil real da fase") e comparação com o SA1 (`~/projects/sonic-adventure-zeebo`).

---

## P1 — `njDirectDrawD8` (e família `njDirectDraw*`) em ponto fixo / ASM ARM1136

**Estado:** pendente. Prioridade alta (o maior alvo medido).

**Evidência (zeebx, City Escape, modo 5)**
- Soft-float da libgcc = **81% das instruções amostradas**: `__aeabi_fadd` 26,8%, `__mulsf3` 24,3%, `__divsf3` 15,6%,
  `__nesf2` 5,6%, comparações ~7%.
- Chamadores (LR): `njDirectDrawD8` 27,9 M de 91,6 M de amostras, `sqrtf` 26,8 M, `njDirectDrawD8Clip` 4,2 M.
- Os kernels Chunk Easy escritos à mão ficaram em 0,13% (por isso não deram ganho; ver `PATCHES.md`).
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
- Ordem sugerida: (1) `njDirectDrawD8`, (2) `njDirectDrawD8Clip`, (3) variantes lit (`njDirectClipLit`), (4) `sqrtf`.

**Gates de aceitação (todos)**
1. **Oráculo SH-4** (QEMU com os `.o` reais, `ports/zeebo/tests/sh4/`): novo caso por função, tolerância declarada. O
   ponto fixo muda arredondamento; documentar a diferença máxima em ulps e **não** relaxar além da tolerância atual
   (32 ulps) sem justificar. Rodar os casos um de cada vez (rodadas paralelas dividem `/tmp/sh4oracle` no ryzen).
2. **Imagem:** mesmo quadro TA antes/depois (hash de quadro e `glReadPixels` em ≥ 8 quadros); a diferença de pixels
   tem de ser 0 ou explicada (x/y de tela com arredondamento, como no caso do Chunk).
3. **`tools/novfp.sh`: 0 instruções VFP** no ELF (o ARM11 do Zeebo não tem VFP).
4. **Medição:** disparos de timer em 300 s virtuais no zeebx (hoje referência de commit anterior) e perfil de PC antes/
   depois; reportar a fatia do soft-float.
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

## P3 — `zeebo_ta_decode` (~9–10% das instruções) e `tw_index`

**Estado:** pendente (do perfil). Decodificação de textura para hash/cache; já houve ganho (`8a67aa2`, +15%). Próximo:
upload só por carimbo da VRAM e decodificação preguiçosa.

## P4 — Demais kernels Chunk (Simple/VNNF/VNX/SHV...)

**Estado:** em andamento fora do caminho quente. Só vale depois do P1: no perfil atual a família Chunk Easy é 0,13% e
`njCnkSimpleVertexVNNF`/`njCnkSimpleTexture` aparecem em ~8–10 M amostras no segundo perfil. Rever a prioridade com o perfil novo.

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
7. **Compilação:** `-O3` só nos arquivos quentes e `-Os` no resto; sem `-ffast-math`; manter `-ffp-contract=off`,
   `-fno-strict-aliasing`, `-fwrapv`, `-mfloat-abi=soft`.

## Processo (como acelerar o desenvolvimento)
8. **Build 453 s -> 41 s:** `gen_traps` lê o ELF direto, `gen_ovl` com dicionário e cache por conteúdo (inclui o hash do
   compressor), `flock`, `-MMD`. Ciclo 2 do PDCA (`pdca-build.md`): `make all` como pré-requisito, cortar cópias de 100 MB,
   cache por hash de `full.o`, variantes como alvos que compartilham objetos, `lld` no lugar do `ld`. O SA2 tem 865 objetos
   e 68 overlays: o cache por conteúdo vale a pena.
9. **Gate de regressão por hash de quadro** (`hash_ref.sh`, `frame_hash.sh`, `check.sh`, `hash_gate.sh`): toda otimização do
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
