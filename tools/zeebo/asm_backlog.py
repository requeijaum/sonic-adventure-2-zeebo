#!/usr/bin/env python3
"""Write docs/zeebo/ASM-BACKLOG.md from an arm_census.py run: the sources that still hold SH-4
assembly (they fail to compile for ARM), their #pragma inline_asm bodies and asm lines, sorted by
size and tagged by kind, with what ports/zeebo/replaced.txt already covers.

    python3 tools/zeebo/asm_backlog.py CENSUS.json
"""
import collections
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DRAW = re.compile(r"njCnk|njDraw|njLtSrcs|njSprite|njQuad|njDCalc|njDirect|njTextureSet|njPolygon|njLine|njPtcl")


def kind(path):
    if path.startswith(("sdk/shinobi", "sdk/sofdec")):
        return "sistema/Sofdec"
    return "desenho/luz" if DRAW.search(os.path.basename(path)) else "matematica/logica"


def main(argv):
    rows = json.load(open(argv[0]))
    rep = os.path.join(ROOT, "ports/zeebo/replaced.txt")
    done = [l.strip() for l in open(rep) if l.strip() and not l.startswith("#")] if os.path.exists(rep) else []
    fails = sorted(r["file"] for r in rows if not r["ok"])
    out = []
    for f in fails:
        t = open(os.path.join(ROOT, f), errors="replace").read()
        bodies = re.findall(r"#pragma inline_asm\((\w+)\)\n[^\n]*\n\{(.*?)\n\}", t, re.S)
        out.append(dict(file=f, bodies=[b[0] for b in bodies], lines=sum(b[1].count("\n") for b in bodies), kind=kind(f)))
    by = collections.defaultdict(list)
    for o in out:
        by[o["kind"]].append(o)
    md = ["# Backlog de assembly SH-4 para o ARM (Zeebo)", "",
          "Gerado por `tools/zeebo/asm_backlog.py` sobre um censo de `tools/zeebo/arm_census.py`. No build de Dreamcast o GNU as monta",
          "os corpos `#pragma inline_asm` para SH-4; no ARM cada um precisa de um corpo em C (`ports/zeebo/src`, com o original",
          "listado em `ports/zeebo/replaced.txt`). Os `.src` (assembler separado) não entram aqui.", "",
          "**Já substituídos em C: %d arquivos.** Ainda falham **%d arquivos, %d corpos, %d linhas de asm.**" % (
              len(done), len(out), sum(len(o["bodies"]) for o in out), sum(o["lines"] for o in out)), "",
          "| tipo | arquivos | corpos | linhas de asm |", "|---|---:|---:|---:|"]
    for k, v in sorted(by.items()):
        md.append("| %s | %d | %d | %d |" % (k, len(v), sum(len(o["bodies"]) for o in v), sum(o["lines"] for o in v)))
    md += ["", "`desenho/luz` é o que a rota B do plano substitui (compilador de chunk para VBO), sem traduzir linha a linha.",
           "`matematica/logica` é traduzido para C. `sistema/Sofdec` vira stub ou decodificador do host.", "",
           "| arquivo | tipo | corpos | linhas | nomes |", "|---|---|---:|---:|---|"]
    for o in sorted(out, key=lambda o: (o["kind"], -o["lines"])):
        nm = ", ".join(o["bodies"][:4]) + (" ..." if len(o["bodies"]) > 4 else "") if o["bodies"] else "-"
        md.append("| `%s` | %s | %d | %d | %s |" % (o["file"], o["kind"], len(o["bodies"]), o["lines"], nm))
    if done:
        md += ["", "Substituídos (`ports/zeebo/replaced.txt`): " + ", ".join("`%s`" % os.path.basename(d) for d in done)]
    open(os.path.join(ROOT, "docs/zeebo/ASM-BACKLOG.md"), "w", encoding="utf-8").write("\n".join(md) + "\n")
    print(md[6])


if __name__ == "__main__":
    main(sys.argv[1:])
