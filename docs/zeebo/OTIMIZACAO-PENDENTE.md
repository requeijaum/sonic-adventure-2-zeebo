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
