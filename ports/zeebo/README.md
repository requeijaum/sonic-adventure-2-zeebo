# ports/zeebo: o port do SA2 para o Zeebo

Estado (08/12/2026): **Z1 em andamento.** O que já existe, e o que cada pasta é:

| caminho | o que é |
|---|---|
| `hello/` | applet de bring-up `sa2z.mod` (BREW 4, ARM1136J-S soft-float). Roda os autotestes do código portado e 600 quadros num timer |
| `include/` | cabeçalhos-sombra (`machine.h`, `zam.h`) e o prelúdio: trocam as intrínsecas SH-4 sem tocar a árvore do jogo |
| `src/` | corpos em C das rotinas que eram assembly SH-4 (ver `PATCHES.md`) e os ganchos do engine (`port_zeebo.c`) |
| `replaced.txt`, `engine_dc.txt` | fontes que saem do build / arquivos de `engine/dc` que entram |
| `tests/` | testes no host dos corpos em C (PRS contra o decodificador da árvore, sombreamento de cor) |
| `tools/` | `gen_mif.py` (manifesto do applet, do port SA1) e `gen_selftest.py` |

## Construir e rodar o applet
Precisa de `arm-none-eabi-gcc`, de `wine` e do SDK do Zeebo em `../zeebo_demoscene/vendor` (ou `VENDOR=` / `local.mk`).

    make -C ports/zeebo          # build/zeebo/sa2z.mod + sa2z.mif
    make -C ports/zeebo novfp    # zero instruções VFP nos objetos
    make -C ports/zeebo run      # zeebx run por 12 s, mostra as linhas SA2Z

Resultado medido (zeebx, HLE): `SA2Z selftest prs=0 float=0 div=0` (0 = passou: o `prs_decompress` portado decodifica um fluxo de
753 bytes com o FNV esperado, ponto flutuante em software e divisão de 64 bits pelo libgcc) e `frames=600 ms=9600` (timer de 16 ms,
600 quadros). O console real não foi testado.

O que isto prova é o encanamento (compilador, ld com `elf2mod.x`, `elf2mod.exe`, `.mif`, carga no zeebx) e que código da árvore compilado
para ARM executa lá. Não é o jogo: o residente ainda não linka (faltam ~240 símbolos, ver `docs/zeebo/LINK-CENSUS.md`).
