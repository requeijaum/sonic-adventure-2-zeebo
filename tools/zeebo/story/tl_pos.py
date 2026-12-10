import re,sys
d={}
for l in open(sys.argv[1]):
    m=re.match(r'\[\s*(\d+) ms\] SA2G (player [xyz]|player spd.x\*100|stage clock sec|stage rings|player action/work) (\S+)',l)
    if m:
        t,k,v=m.groups(); v=int(v,16)
        if v>=2**31: v-=2**32
        d.setdefault(t,{})[k]=v
for t,r in d.items():
    if 'player x' in r: print(t,'clk',r.get('stage clock sec'),'xyz',r['player x'],r['player y'],r['player z'],'spd',r['player spd.x*100'],'rings',r.get('stage rings'),'act',hex(r.get('player action/work',0)))
