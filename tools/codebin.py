import json,struct,os,sys
W=os.path.expanduser('~/work/')
E=[(ir+3,t.encode('latin-1')) for ir,t in json.load(open(W+'v104/coderel.json'))]
if os.path.exists(W+'v104/coderel_wordwrap.json_DISABLED'):
    for x in json.load(open(W+'v104/coderel_wordwrap.json_DISABLED')):
        E.append((x[0],x[1].encode('latin-1')) if isinstance(x[1],str) else (x[0],bytes(x[1])))
# Recovered 2026-12-01 (see translations/recovered/README.md); NO_RECOVERED=1 skips it
_RF=W+'recovered/code_recovered_104.json'
if os.path.exists(_RF) and not os.environ.get('NO_RECOVERED'):
    _RO=json.load(open(_RF,encoding='utf8'));_RS={int(a,16):t.encode('latin-1') for a,t in _RO['set']};_RD={int(a,16) for a in _RO['drop']}
    _have={r for r,b in E}
    E=[(r,_RS.get(r,b)) for r,b in E if r not in _RD]+[(r,b) for r,b in _RS.items() if r not in _have]
    print('recovered code strings',len(_RS),'drops',len(_RD))
# hand-added code strings: [instruction address, text, note] (translations/v104/coderel_manual.json)
if os.path.exists(W+'v104/coderel_manual.json'):
    _M=json.load(open(W+'v104/coderel_manual.json',encoding='utf8')); _have={r for r,b in E}
    for x in _M:
        if x[0]+3 not in _have: E.append((x[0]+3,x[1].encode('latin-1')))
    print('manual code strings',len(_M))
out=b'WPCR'+struct.pack('<I',len(E))+b''.join(struct.pack('<IH',r,len(b))+b for r,b in E)
open(sys.argv[1],'wb').write(out); print(len(E),len(out))
