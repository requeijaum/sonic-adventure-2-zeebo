# Censo ARM do código C do SA2 (Zeebo, ARM1136J-S, soft-float)

Medido em 08/12/2026 com `tools/zeebo/arm_census.py` (nada é escrito na árvore). Pergunta: quanto do C do
SA2 já passa por um GCC ARM sem VFP, antes de qualquer porte? Isto mede a superfície do port, não roda nada.

## Método
`arm-none-eabi-gcc` 14.2.1, `-mcpu=arm1136j-s -mfloat-abi=soft -std=gnu17 -ffreestanding -nostdinc
-fpack-struct=4 -fno-strict-aliasing -fwrapv -DNONMATCHING`, sem `-DDREAMCAST` (o lado SHC/GCC genérico), includes da
rota (`sdk/include`, `src`, `modules`, `.`). Os corpos gerados a partir do disco (`build/gen`, 442 MB, vêm de
`make dc` no Ryzen e ficam fora do git) entram por `SA2_GEN`. As intrínsecas do SH-4 que `machine.h` e `ninja.h` só
definem sob `DREAMCAST` vêm de `ports/zeebo/include/zeebo_prelude.h` (force-include) sobre o back end de software do
SH4ZAM (`tools/sh4zam`, o mesmo commit que o `make dc` busca), sem copiar código dele.

    SA2_GEN=<build/gen> SA2_PRELUDE=ports/zeebo/include/zeebo_prelude.h \
      python3 tools/zeebo/arm_census.py OUT.json -j 4          # só parse: ~16 s
    SA2_OBJ=<dir> ...                                           # compila -O0 para objetos: ~80 s

## Correção (mesmo dia): o 3178 acima era do caminho errado
O primeiro censo rodou **sem** `-DDREAMCAST`: o código cai no lado SHC das guardas e os corpos `#pragma inline_asm`
(`#ifdef DREAMCAST`) nem eram lidos, então o número era inflado. O caminho que o port Zeebo deve seguir é o do
port de Dreamcast (`DREAMCAST`+`NONMATCHING`, SH4ZAM, ganchos de `engine/dc`) com as peças de SH-4 trocadas. Por isso agora o censo
define `DREAMCAST` e `ZEEBO` e põe `ports/zeebo/include` na frente do `sdk/include`, com **cabeçalhos-sombra**
(`machine.h`, `zam.h`) no lugar dos que usam instruções SH-4: a árvore do jogo não é tocada.
Resultado nesse caminho: **3089 de 3186 `.c` passam; 97 falham, todos por assembly SH-4** (lista em `ASM-BACKLOG.md`).
Os números da tabela abaixo são do censo antigo e ficam como histórico.

## Resultado (censo antigo, sem DREAMCAST)
| passo | arquivos que passam (de 3186 `.c`) |
|---|---:|
| só `-I` da rota, sem corpos gerados | 1210 |
| + corpos gerados do disco (`build/gen`) | 2621 |
| + prelúdio ARM (intrínsecas e libm de SH4ZAM) | **3178 (99,7%)** |

Falham 8, todos por motivos pequenos e distintos: `port_pad`/`port_wide_x` (o `port.h` é de `engine/dc`, falta o do
Zeebo, 6 arquivos), `ZAM_INLINE` (`njMemScalar.c`) e um `static_assert` de tamanho negativo em `src/main.c:98`
(`matrix_stack_storage`, que depende do alinhamento de `NJS_MATRIX`).

Os 3178 compilam para objetos ARM. **0 instruções VFP** em todos (`objdump -d`, 3178 objetos).

## Símbolos não resolvidos (união dos 3178 objetos, `nm`)
789 nomes sem definição em nenhum objeto, por grupo:

| grupo | nomes | o que é |
|---|---:|---|
| `chao_clip_*` / `chao_*` | 241 / 117 | não investigado; fora de `.c` (dados ou `.src` de Chao) |
| `nj*` | 152 | corpos `#pragma inline_asm` e `.src` do Ninja: **a superfície real de asm** |
| `__aeabi_*` | 26 | helpers de soft-float do libgcc (já existem no toolchain) |
| `_X_BGN/_END/...` | 22 | símbolos do linker script (a base relativa/overlay do Z1) |
| `sy*` 21, `gd*` 10, `pd*` 4, `mw*` 7, `km*` 2 | 44 | SDK de sistema, GD-ROM, maple, Sofdec |
| `MPVA*`, `DCTAFZ*`, `UTY_*` | 23 | asm do Sofdec e do runtime |
| outros | ~190 | `matrix_*`, `collision_mesh_*`, `look_*`, libc (`memmove`, `longjmp`)... em parte `.src` |

## O que isto não diz
- Parse e compilação em -O0 não é link nem execução. Sem `-DDREAMCAST` os corpos `#pragma inline_asm` ficam sem
  definição para o GCC (por isso os 152 `nj*`): são o trabalho de verdade, e a contagem de arquivos mostra só que a
  parte em C não esbarra no compilador.
- Os números são da união da árvore inteira, sem separar os 68 programas (nomes iguais em overlays diferentes contam uma vez).
- Os `chao_*` não foram rastreados até a origem.
- As intrínsecas do prelúdio são stubs (máscara de interrupção, prefetch, TAS): cada uma esconde uma decisão a tomar.
- O SH4ZAM em software no ARM1136 vai custar caro em soft-float: é o gargalo a medir, não um resultado.
