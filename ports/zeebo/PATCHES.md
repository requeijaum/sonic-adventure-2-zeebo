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
