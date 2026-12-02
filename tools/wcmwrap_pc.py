# wrap English WCM essays with real newlines (0x0a replaces a space -> same length, always fits).
# entries containing the game's literal "\n" markup are left alone (different screen).
import sys,os,json,collections
sys.path.insert(0,os.path.expanduser('~/tools'))
from wrap import tw
import wcm
W=os.path.expanduser('~/work/');LIM=1700
M=os.path.expanduser('~/mnt/eden/load/01000AE025452000/English/romfs/WCM.DAT')
tr=wcm.L();src=open(M,'rb').read();parts=src.split(b'\x00');st=collections.Counter()
for i,p in enumerate(wcm.P):
    e=tr.get(str(i))
    if e is None: continue
    if '\\n' in e: st['skip_markup']+=1;continue
    words=e.split(' ');lines=[];line=''
    for w in words:
        t=(line+' '+w) if line else w
        if line and tw(t)>LIM: lines.append(line);line=w
        else: line=t
    lines.append(line);new='\n'.join(lines).encode()
    if len(new)!=len(e.encode()): st['mismatch']+=1;continue
    assert parts[i].startswith(e.encode())
    parts[i]=new.ljust(len(parts[i]),b' ');st['wrapped']+=1
OV=json.load(open(W+'pc/wcm_over.json')) if os.path.exists(W+'pc/wcm_over.json') else {}
VER=os.environ.get('WPVER','')
if VER and os.path.exists(W+'v104/wcm_over.json'):
    for k,e in json.load(open(W+'v104/wcm_over.json')).items():
        OV[k]=e
for k,e in OV.items():
    i=int(k);words=e.split(' ');lines=[];line=''
    for w in words:
        t=(line+' '+w) if line else w
        if line and tw(t)>LIM: lines.append(line);line=w
        else: line=t
    lines.append(line);new='\n'.join(lines).encode()
    assert len(new)<=len(parts[i]),(k,len(new),len(parts[i]))
    parts[i]=new.ljust(len(parts[i]),b' ');st['over']+=1;print('over',k,len(lines),'lines')
if VER:
    # 1.0.4: the exe holds a hardcoded offset table for WCM parts -> lay English out on the 1.0.4 JP part sizes
    njp=open(os.path.expanduser('~/mnt/Winning post 10 pc/WP10_1.0.4_original/WCM.DAT'),'rb').read().split(b'\x00')
    assert len(njp)==len(parts)
    for i in range(len(parts)):
        e=parts[i].rstrip(b' ')
        if len(njp[i])==len(parts[i]): continue
        assert len(e)<=len(njp[i]),(i,len(e),len(njp[i]))
        parts[i]=e.ljust(len(njp[i]),b' '); st['resized']+=1
    src=b'\x00'.join(njp)
out=b'\x00'.join(parts);assert len(out)==len(src)
# Recovered 2026-12-01: Legends line breaks changed after v0.4 (translations/recovered/README.md); NO_RECOVERED=1 skips it
_RF=W+'recovered/wcm_recovered_%s.json'%('104' if VER else '1011')
if os.path.exists(_RF) and not os.environ.get('NO_RECOVERED'):
    _RO=json.load(open(_RF));assert len(out)==_RO['size'],('WCM size changed - recovered byte patch no longer fits',len(out),_RO['size'])
    out=bytearray(out)
    for i,c in _RO['patch']: out[i]=c
    out=bytes(out);print('recovered WCM bytes',len(_RO['patch']))
# 2026-12-01: pad with NULs, not spaces. The add-on's line-break rule (no line may start with a space) cannot break a long
# run of padding spaces, so Legends write-ups showed blank or lost page 2. Part offsets are fixed, so NUL padding is safe.
import re as _re2
out=_re2.sub(rb' {2,}(?=\x00|$)',lambda m:b'\x00'*len(m.group()),out)
os.makedirs(W+('pc_out104' if VER else 'pc_out'),exist_ok=True);open(W+('pc_out104/WCM.DAT' if VER else 'pc_out/WCM.DAT'),'wb').write(out);print(st)
