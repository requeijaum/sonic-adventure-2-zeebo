#!/usr/bin/env python3
"""key script for the real Hero story (SA2 Zeebo, zeebx). usage: gen_story.py END_S [STAGE_START_S] > teclas.txt
 16.0 s Start (0xe036 = AVK_SOFT1 = PDD_DGT_ST) skips the boot menu event 350 (needed to reach the title)
 19.5 s Start at the title -> no-card warning;  22.5 s A (select) dismisses it (drive REFUSED) -> new menu (Single)
 26.0 s A: Single -> (Story)   29.0 s A: Story -> Hero  => FLAG_SEQUENCE=1 (HERO), event 0 (Hero intro)
 then nothing until the stage starts (STAGE_START_S, default 345: event 0 ends ~351 s virtual at GPU=0); then up every 250 ms + A (jump) every 4 s"""
import sys
end=int(sys.argv[1]); st=int(sys.argv[2]) if len(sys.argv)>2 else 345
skip=len(sys.argv)>3 and sys.argv[3]=="skip"   # DEV ONLY: Start at 36 s skips event 0 (no skipping in the faithful run)
o=["16000:0xe036","19500:0xe036","22500:select","26000:select","29000:select"]
if skip: o.append("36000:0xe036")
t=st*1000;i=0
while t<end*1000:
    o.append(f"{t}:up")
    if i%16==15: o.append(f"{t+60}:select")
    i+=1;t+=250
print(",".join(o))
