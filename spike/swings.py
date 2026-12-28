import json,sys,glob,statistics as S,collections
def load(p):
    R=[]
    for f in glob.glob(p):
        for l in open(f):
            r=json.loads(l); r['f']=f; R.append(r)
    return R
for name,p in(('AC','sw-ac*.jsonl'),('Leyline','sw-ley[1-9].jsonl')):
    R=load(p); print('==',name,'files',len(set(r['f'] for r in R)))
    for mine in(True,False):
        G=collections.defaultdict(list)
        for r in R:
            if r.get('mine')==mine and r.get('foe'): G[(r['level'],r['foe'][0],r['foe'][1])].append(r)
        for k in sorted(G):
            v=G[k]; n=len(v)
            if n<15: continue
            hit=[x['damage'] for x in v if not x['miss'] and not x['crit'] and x['victimState']==1]
            gaps=[]
            for f in set(x['f'] for x in v):
                t=sorted(x['ts'] for x in v if x['f']==f); gaps+=[b-a for a,b in zip(t,t[1:]) if b-a<5000]
            print(('player hits' if mine else 'is hit by  '),f'L{k[0]} vs {k[1]} L{k[2]}: n {n:3} miss {sum(x["miss"] for x in v)/n:4.0%} crit {sum(x["crit"] for x in v)/n:4.0%} other {sum(x["victimState"] not in(0,1) for x in v)/n:4.0%}  hit {S.mean(hit) if hit else 0:5.2f} ({min(hit,default=0)}-{max(hit,default=0)})  every {S.median(gaps) if gaps else 0:.0f} ms')
    F=collections.defaultdict(list)
    for r in R:
        if 'took' in r: F[(r['level'],r['foe'][0],r['foe'][1])].append(r['took']/1000)
    print('fights',{str(k):(len(v),round(S.mean(v),1)) for k,v in sorted(F.items()) if len(v)>3})
