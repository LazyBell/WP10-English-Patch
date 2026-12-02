import sys,os,json,struct
sys.path.insert(0,os.path.expanduser('~/tools'))
import wmmbuild
from wmmbuild import segs,repl,SEG
from wmm import decode
from tr import look,need,L
from wrap import wrap
from wmmapply import space as _space_sw
import wrap as _wrapmod, re as _re
_wrapmod.VAR=1300
HON={'さん':'','ちゃん':'','くん':'','君':'','様':'','さま':'','たん':'','殿':''}

_GNAMES=['Himari Aokusa','Ena Yuki','Haruka Shiino','Nanaka Shirasagi','Yumiko Mizumori','Wakaba Makino','Futaba Makino','Mansaku Seibu','Moegi Tachibana','Minori Komano','Natsumi Towada','Misora Yumeno','Kanon Takimiya','Yayoi Osaka','Yue Shimakura','Hitoshi Matoba','Masaki Otori']
_GREP=[(r'\bKikka Sho\b','Kikuka Sho'),(r'\bKikka\b','Kikuka'),(r'\bfavourite','favorite'),(r'\bFavourite','Favorite'),(r'\bhonour','honor'),(r'\bHonour','Honor'),(r'\bcolour','color'),(r'\bColour','Color'),(r'\btravelling','traveling'),(r'\bSprinters Stakes','Sprinters S.'),(r'\bHopeful Stakes','Hopeful S.'),(r'\bFebruary Stakes','February S.'),(r'(?<=[a-z]) Sensei\b','-sensei'),(r'^ Sensei\b','-sensei')]
for _n in _GNAMES:
    _a,_b=_n.split(' ');_GREP.append((r'\b'+_a+' '+_b+r'\b',_b+' '+_a))
from oxfix import oxfix as _oxfix
_GREPC=[(__import__('re').compile(a),b) for a,b in _GREP]

# real-rate dollars: dialogue amounts were written at 1 yen = $0.01 (1万円 = $100); show 159 yen = $1, whole dollars
_USD_ON=True
_MUL={'K':1e3,'M':1e6,'B':1e9,' thousand':1e3,' million':1e6,' billion':1e9}
def _usdfmt(yen):
    return '$'+format(int(round(yen/159.0)),',')
def _usd(t):
    if not _USD_ON or ('$' not in t and ' yen' not in t): return t
    def f1(m):
        n=float(m.group(1).replace(',','')); u=m.group(2) or ''
        if not u and _re.fullmatch(r'[0-9]{1,3}(?:,[0-9]{3})+',m.group(1)): return m.group(0)  # already real dollars (pt5: seg_over made from dumps)
        fake=n*_MUL.get(u,1)
        if fake<1000: return m.group(0)
        return _usdfmt(fake*100)+(m.group(3) or '')
    t=_re.sub(r'\$([0-9][0-9,]*(?:\.[0-9]+)?)(K|M|B| thousand| million| billion)?\b( dollars)?',lambda m:f1(m).replace(' dollars',''),t)
    def f2(m):
        n=float(m.group(1).replace(',','')); return _usdfmt(n*_MUL[m.group(2)])
    t=_re.sub(r'([0-9][0-9,]*(?:\.[0-9]+)?)( million| billion| thousand) yen',f2,t)
    return t
def _gfix(t):
    for a,b in _GREPC: t=a.sub(b,t)
    return _usd(_oxfix(t))

# dialogue money vars hold units of 10,000 yen. Text was "{var}00 dollars" (old fake rate). Now "${var}": the add-on
# (hnum at 0x3333c) sees the '$' just before a number var and prints the real dollar amount with commas.
_DM1=_re.compile(rb'([\x20-\x7e])(\x02[\x01-\xff][\x01-\xff])\x01" ?00 dollars',_re.S)
_DM2=_re.compile(rb'\$(\x02[\x01-\xff][\x01-\xff])\x01" ?00(?! dollars)',_re.S)
_dmn=[0]
def _dlgmoney(m):
    m2=_DM1.sub(lambda x:x.group(1)+b'$'+x.group(2)+b'\x01"',m)
    m2=_DM2.sub(lambda x:b'$'+x.group(1)+b'\x01"',m2)
    if m2!=m: _dmn[0]+=1
    return m2

_HC={'REP':{},'SUB':{},'PRE':{},'POST':{}}
if os.path.exists(os.path.expanduser('~/work/v104/hc_fix.py')):
    exec(open(os.path.expanduser('~/work/v104/hc_fix.py')).read(),_HC)
    if os.environ.get('WPVER')!='104':   # 1.0.1.1: hc_fix keys are 1.0.4 message indices -> map back
        import json as _j
        _A=_j.load(open(os.path.expanduser('~/work/v104/align.json')))
        _INV={v:k for k,v in _A['idxmap'].items()}; _SKIP=set(f'{x[0]}:{x[-1]}' for x in _A.get('new',[])+_A.get('changed',[]))|set(_A['idxmap'].keys())
        def _m104(k):
            if not isinstance(k,str) or ':' not in k: return k
            if k in _INV: return _INV[k]
            if k in _SKIP: return None
            return k
        for _t in ('REP','PRE','POST'):
            _d={}
            for _k,_v in _HC[_t].items():
                _n=_m104(_k)
                if _n is not None: _d[_n]=_v
            _HC[_t]=_d
def _hcpost(bi,k,m):
    for a,b in _HC['POST'].get(f'{bi}:{k}',[])+_HC['POST'].get('*',[]): m=_re.sub(a,b,m)
    return m
_PREDUMP={}
def _hcpre(bi,k,m):
    _PREDUMP[f'{bi}:{k}']=m.decode('latin-1')
    if os.environ.get('HCDBG') and (bi,k)==(2,27): print('HCDBG',m[:120])
    for a,b in _HC['PRE'].get(f'{bi}:{k}',[])+(_HC['PRE'].get('*',[]) if bi!=31 else []): m=_re.sub(a,b,m)
    return m

# pt5: wrap.py now counts a line-leading player-name var. If that makes a page longer than the JP page
# (some boxes have fixed line buffers -> crash, see 13:914) while the old wrap did not, keep the old wrap.
import wrap_old as _wo
def _pg(x): return [q.count(b'\n')+1 for q in _re.split(rb'\x05+|\x1bH',x) if q.strip(b'\x04\x00')]
_WSN=[0]
def _wrapsafe(mm,bi,jp):
    n=wrap(mm,bi); o=_wo.wrap(mm,bi)
    if n==o: return n
    pj,pn,po=_pg(jp),_pg(n),_pg(o)
    if len(pj)==len(pn)==len(po) and any(b>a and c<=a for a,b,c in zip(pj,pn,po)): _WSN[0]+=1; return o
    return n
def reflow(m,bi):
    # spaces around colour markers ^04~N~ ... ^02
    m=_re.sub(rb'(?<!\x02)([A-Za-z0-9,.;:!?)\'"])(\^04~\d+~\x01")(?=[A-Za-z0-9"(\'])',rb'\1 \2',m)
    m=_re.sub(rb'(?<!\x0a)(\^02\x01")(?=[A-Za-z0-9("])',rb'\1 ',m)
    m=_re.sub(rb'(\x0a(?:\x1b[HK])?\x01") +',rb'\1',m)
    m=_re.sub(rb'\x0a(?:\x1b[HK])?\x01"([.,!?])(?=\x0a|\x05)',rb'\1',m)
    if bi!=19: return m
    m=_re.sub(rb' ?\x0a(?:\x1b[HK])?\x01"(?=[a-z])',b' \x01"',m)
    return m
def _isvar(b): return b'\x02' in b or b'\x01C' in b
_VS=[True]
def space(m,texts):
    ms=list(SEG.finditer(m)); out=list(texts); prevtxt=None
    for i,x in enumerate(ms):
        t=out[i]
        prev=m[(ms[i-1].end() if i else 0):x.start()]
        nxt=m[x.end():(ms[i+1].start() if i+1<len(ms) else len(m))]
        brk=any(c in prev for c in (b'\x0a',b'\x05',b'\x04'))
        if (i and ms[i-1].group(0)[2:3]==b'\x0a') or x.group(0)[2:3]==b'\x0a': brk=True
        _lb=max(prev.rfind(b'\x0a'),prev.rfind(b'\x05'),prev.rfind(b'\x04'));_tail=prev[_lb+1:] if _lb>=0 else prev
        if t:
            if (not brk or (_VS[0] and bool(_re.search(rb'\x02[^\x02][\xc8\xca\x91d]|\x01C',_tail)))) and (_isvar(prev) if not _VS[0] else bool(_re.search(rb'\x02[^\x02][\xc8\xca\x91d]|\x01C',_tail))) and (t[0].isalnum() or t[0] in '("') and not __import__('re').match(r'(st|nd|rd|th)\b',t): t=' '+t
            elif not brk and prevtxt and prevtxt[-1] in '.!?,:;' and t[0].isalnum(): t=' '+t
            cut=min([j for j in (nxt.find(b'\x0a'),nxt.find(b'\x05')) if j>=0] or [len(nxt)])
            if _isvar(nxt[:cut]) and (t[-1].isalnum() or t[-1] in ',.:;!?)"'): t=t+' '
            t=_re.sub(r'([.!?])([A-Z])',r'\1 \2',t)
            out[i]=t
        if brk: prevtxt=None
        cur=t if t is not None else None
        if cur: prevtxt=cur
    return out
W=os.path.expanduser('~/work/')
TBL_RVA=0x3851600   # u64 bank file offsets in PC exe .data
VER=os.environ.get('WPVER','')   # '' = 1.0.1.1, '104' = 1.0.4.0
if VER=='104': TBL_RVA=0x3868620
def loadf(path,bankfile):
    d=open(path,'rb').read();B=json.load(open(bankfile));banks=[]
    for pos,cnt,size in B:
        bank=d[pos:pos+size];t=struct.unpack('<%dI'%cnt,bank[4:4+4*cnt])
        banks.append((pos,[bank[t[k]:(t[k+1] if k+1<cnt else size)] for k in range(cnt)]))
    return banks
def rstrip0(m): return m.rstrip(b'\0')
def main():
    sw=loadf(W+'WMM.DAT',W+'wmm_banks.json'); pc=loadf(W+('v104/WMM_jp.DAT' if VER else 'pc/WMM_jp.DAT'),W+('v104/pc_banks.json' if VER else 'pc/pc_banks.json'))
    _IM=json.load(open(W+'v104/align.json'))['idxmap'] if VER else {}
    def RM(b,k):
        v=_IM.get(f'{b}:{k}'); return (int(v.split(':')[0]),int(v.split(':')[1])) if v else (b,k)
    sd=L('segdict.json',{});ctx=L('ctx.json',{});tr=L('wmm_tr.json',{});b5=L('b5dict.json',{});b5c=L('pc/b5c_dict.json',{})
    for k,v in L('pc/segdict_pc.json',{}).items(): sd.setdefault(k,v)
    edits={};full=0;mapped=0;unm=0
    import glob as _g
    SEGO={};DUMP={};MISS={}
    SEGJP=json.load(open(W+'pc/seg_jp_over.json',encoding='utf8')) if os.path.exists(W+'pc/seg_jp_over.json') else {}
    for f_ in sorted(_g.glob(W+'pc/seg_over/*.txt')):
        for ln in open(f_,encoding='utf8'):
            ln=ln.rstrip('\n')
            if not ln.strip() or ln.startswith('#') or '|' not in ln: continue
            key,txt=ln.split('|',1);b_,k_=key.split(':')
            SEGO[RM(int(b_),int(k_))]=[x.strip(' ') if False else x for x in txt.split(' ¦ ')]
    if not VER:   # 1.0.1.1: also apply the 1.0.4 seg overrides, keys mapped back to 1.0.1.1 indices
        _A=json.load(open(W+'v104/align.json')); _INV={v:k for k,v in _A['idxmap'].items()}; _SKIP=set(f'{x[0]}:{x[-1]}' for x in _A.get('new',[])+_A.get('changed',[]))|set(_A['idxmap'].keys())
        for f_ in sorted(_g.glob(W+'v104/seg_over/*.txt')):
            for ln in open(f_,encoding='utf8'):
                ln=ln.rstrip('\n')
                if not ln.strip() or ln.startswith('#') or '|' not in ln: continue
                key,txt=ln.split('|',1)
                if key in _INV: key=_INV[key]
                elif key in _SKIP: continue
                b_,k_=key.split(':'); SEGO[(int(b_),int(k_))]=txt.split(' ¦ ')
    if VER:
        for f_ in sorted(_g.glob(W+'v104/seg_over/*.txt')):
            for ln in open(f_,encoding='utf8'):
                ln=ln.rstrip('\n')
                if not ln.strip() or ln.startswith('#') or '|' not in ln: continue
                key,txt=ln.split('|',1);b_,k_=key.split(':')
                SEGO[(int(b_),int(k_))]=txt.split(' ¦ ')
    for bi,(pos,msgs) in enumerate(pc):
        swidx={}
        for k,m in enumerate(sw[bi][1]): swidx.setdefault(rstrip0(m),k)
        for k,m in enumerate(msgs):
            sk=swidx.get(rstrip0(m))
            if sk is None: unm+=1; sk=-1
            else: mapped+=1
            comm=bi==5 and (sk if sk>=0 else k)<722
            ss=segs(m);key=f'{bi}:{sk}'
            if not comm and sk>=0 and key in tr and len(tr[key])==len(ss): texts=tr[key]
            else:
                texts=[];ok=True
                for s in (decode(x) for x in ss):
                    if not need(s): texts.append(None);continue
                    v=(b5c.get(s) if comm else b5.get(s)) if bi==5 else look(sd,ctx,bi,sk,s)
                    if v is None and s in HON: v=HON[s]
                    if v is None and bi!=5 and s in sd: v=sd[s]
                    if v is None:
                        MISS.setdefault(f'{bi}:{k}',[]).append(s); ok=False;texts.append(None);continue
                    texts.append(v)
                if (not ok and (bi,k) not in SEGO) or (ok and all(t is None for t in texts)): continue
            if SEGJP:
                _js=[decode(x) for x in ss]
                if len(_js)==len(texts): texts=[(SEGJP[j] if (t is not None and j in SEGJP) else t) for t,j in zip(texts,_js)]
            if bi in (8,9):
                texts=[(_re.sub(r'^ - (?=[A-Za-z~])',': ',t) if isinstance(t,str) else t) for t in texts]
            if (bi,k) in SEGO:
                so=SEGO[(bi,k)]
                if len(so)==len(texts): texts=[(None if (t is None and x=='') else x) for t,x in zip(texts,so)]
                else: print('SEGO count mismatch',bi,k,len(so),len(texts))
            _USDX={(15,66),(20,20),(36,871),(38,522),(38,903),(38,904),(38,905),(39,393)}  # real US dollars in the JP text
            globals()['_USD_ON']=(bi,k) not in _USDX
            if (bi,k)==(20,20): texts=[(_re.sub(r' \(about \$[0-9.]+[KM]\)','',t) if isinstance(t,str) else t) for t in texts]
            _hk=f'{bi}:{k}'
            if _hk in _HC['REP']:
                _r_=_HC['REP'][_hk]
                texts=_HC['SIBFIX'](texts) if _r_=='SIB' else [(_r_.get(t,t) if isinstance(t,str) else t) for t in texts]
            for _a,_b in _HC['SUB'].get(bi,[])+_HC['SUB'].get('*',[]): texts=[(t.replace(_a,_b) if isinstance(t,str) else t) for t in texts]
            texts=[(_gfix(t) if isinstance(t,str) else t) for t in texts]
            globals()['_USD_ON']=True
            DUMP[f'{bi}:{k}']=texts
            _VS[0]=bi!=31
            if (bi,k) in ((35,130),(35,131),(35,132),(35,133)): edits[(bi,k)]=_hcpost(bi,k,wrap(_hcpre(bi,k,reflow(_dlgmoney(repl(m,space(m,texts))),bi)),'note' if k<132 else 'nowrap'));full+=1
            else: edits[(bi,k)]=_hcpost(bi,k,_wrapsafe(_hcpre(bi,k,reflow(_dlgmoney(repl(m,space(m,texts))),bi)),bi,m));full+=1
    _LD=_re.compile(rb'((?:^|\x05|\n)(?:\x1b[HK])?\x01") - ([a-z])')
    for _k in list(edits):
        _m=edits[_k];_m2=_LD.sub(lambda x:x.group(1)+x.group(2).upper(),_m)
        if _m2!=_m: edits[_k]=_m2
    _VB=rb'(?:was|is|are|were|has|have|had|won|wins|will|can|could|would|should|did|does|seems|seemed|looks|looked|showed|shows|ran|runs|took|takes|got|gets|made|makes|became|becomes|may|might|must|also|still|already|just|really|finally|always|never|came|comes|went|goes|finished|beat|beats|lost|loses|kept|keeps|left|leaves|gave|gives|scored|earned|earns|ranked|reached|set|stands|stood|needs|wants|wanted|likes|loves|hates|knows|tried|tries|managed|hit|broke|took)'
    _DV1=_re.compile(rb'(\x02..|\^02|\x01C....)\x01" - (?:it|they|he|she) (?=' + _VB + rb'\b)',_re.S)
    _DV2=_re.compile(rb'(\x02..|\^02|\x01C....)\x01" - (?=' + _VB + rb'\b)',_re.S)
    _DV3=_re.compile(rb'(\x02..|\x01C....)\x01" - its ',_re.S)
    for _k in list(edits):
        if _k[0] in (20,):continue
        _m=edits[_k];_m2=_DV1.sub(lambda x:x.group(1)+b'\x01" ',_m);_m2=_DV2.sub(lambda x:x.group(1)+b'\x01" ',_m2);_m2=_DV3.sub(lambda x:x.group(1)+b"\x01\"'s ",_m2)
        if _m2!=_m: edits[_k]=_m2
    _DV4=_re.compile(rb"(\x02..|\^02|\x01C....)\x01\" - (?=(?:I|I'll|I'm|I'd|I've|let's|you|we|we'll|if|so|please|it's|that's|it'll|it'd|you've|glad|thanks|maybe|shall|when|how|what|thank)\b)",_re.S)
    for _k in list(edits):
        if _k[0] in (20,):continue
        _m=edits[_k];_m2=_DV4.sub(lambda x:x.group(1)+b'\x01", ',_m)
        if _m2!=_m: edits[_k]=_m2

    _DV5=_re.compile(rb'(\x02..|\^02|\x01C....)\x01" - (?=([a-z\']+))',_re.S)
    _V5=set(b"came comes went goes got gets gave gives took takes made makes ran runs won wins lost loses beat beats has had is was are were will would can could should may might must seems seemed looks looked showed shows keeps kept became becomes joined entered retired returned grew grows leads led stood stands sat says said told tells taught teaches asked asks wants wanted needs needed likes liked loves loved knows knew thinks thought feels felt hopes hoped tries tried brought brings bought buys sold sells called calls visited visits arrived arrives finished finishes started starts".split())
    def _dv5f(x):
        w=x.group(2)
        if w in _V5 or (w.endswith(b'ed') and len(w)>3): return x.group(1)+b'\x01" '
        return x.group(1)+b'\x01", '
    for _k in list(edits):
        if _k[0] in (20,):continue
        _m=edits[_k];_m2=_DV5.sub(_dv5f,_m)
        if _m2!=_m: edits[_k]=_m2
    _SNS=_re.compile(rb'(\x02..)\x01" ?Sensei(?=[ ,.!?\n])',_re.S)
    for _k in list(edits):
        _m=edits[_k];_m2=_SNS.sub(lambda x:x.group(1)+b'\x01"-sensei',_m)
        if _m2!=_m: edits[_k]=_m2
    import gl_build
    GL=gl_build.load()
    if VER and os.path.exists(W+'v104/gl_en.txt'):
        for ln in open(W+'v104/gl_en.txt',encoding='utf8'):
            ln=ln.rstrip('\n')
            if ln.strip() and not ln.startswith('#') and '|' in ln: k,e=ln.split('|',1);GL[int(k)]=e.strip()
    for k,e in GL.items():
        edits[(20,k)]=wrap(gl_build.build(pc[20][1][k],e),20)
    for (b_,k_),e in gl_build.load_over().items():
        b_,k_=RM(b_,k_)
        edits[(b_,k_)]=wrap(gl_build.build(pc[b_][1][k_],e),b_)
    import glob as _g2
    for f_ in sorted(_g2.glob(W+('v104/msg_over/*.txt' if VER else 'pc/msg_over_1011/*.txt'))):
        if True:
            for ln in open(f_,encoding='utf8'):
                ln=ln.rstrip('\n')
                if not ln.strip() or ln.startswith('#') or '|' not in ln: continue
                k,e=ln.split('|',1);b_,k_=map(int,k.split(':'))
                edits[(b_,k_)]=wrap(gl_build.build(pc[b_][1][k_],_oxfix(e.strip())),b_)
    for b_,k_,o_,n_ in json.load(open(W+'pc/msg_fix.json')):
        o_=o_.encode('latin-1');n_=n_.encode('latin-1')
        if b_<0:
            hit=0
            for bb,(pp,mm) in enumerate(pc):
                for kk in range(len(mm)):
                    m_=edits.get((bb,kk),mm[kk])
                    if o_ in m_: edits[(bb,kk)]=m_.replace(o_,n_);hit+=1
            assert hit,o_
            continue
        b_,k_=RM(b_,k_)
        m_=edits.get((b_,k_),pc[b_][1][k_])
        if o_ not in m_: print('MSGFIX miss',b_,k_,o_[:30]);continue
        edits[(b_,k_)]=m_.replace(o_,n_)
    TT={k.encode():v.encode() for k,v in json.load(open(W+'pc/gl/titles.json')).items()}
    for k in range(len(pc[20][1])):
        m=edits.get((20,k),pc[20][1][k])
        if b'\x02\x1d\xc8' not in m: continue
        m2=_re.sub(rb'\[([a-z]+)\]',lambda x:b'['+TT.get(x.group(1),x.group(1))+b']',m)
        if m2!=m: edits[(20,k)]=m2
    # pt5 TXFIX: phrase fixes that may span line breaks / text segments (applied before help fitting)
    _SEP=rb'(?:[ ]|\n(?:\x1bH)?\x01"|\x01")+'
    _TXN=[0]*len(_HC.get('TXFIX',[]))
    for _i,(_kk,_o,_n) in enumerate(_HC.get('TXFIX',[])):
        _rx=_re.compile(_SEP.join(_re.escape(w.encode('latin-1')) for w in _o.split(' ')))
        _keys=[k_ for k_ in edits if (_kk=='*' or f'{k_[0]}:{k_[1]}'==_kk or (_kk.endswith(':') and k_[0]==int(_kk[:-1])))]
        for k_ in _keys:
            _m2,_c=_rx.subn(lambda x,_n=_n:_n.encode('latin-1'),edits[k_])
            if _c: edits[k_]=_m2; _TXN[_i]+=_c
    print('TXFIX misses:',[_HC['TXFIX'][i][1][:40] for i,c in enumerate(_TXN) if not c])
    # help pages (bank 19): fit into the 8-line help box at the narrower help width
    import helpfit, collections as _col
    _HS=_col.Counter(); _HM=[]
    for k in range(len(pc[19][1])):
        if (19,k) not in edits or not helpfit.is_help(pc[19][1][k]): continue
        r,how=helpfit.fit(edits[(19,k)]); _HS[how]+=1; edits[(19,k)]=r
        if how=='MANUAL': _HM.append((k,helpfit.nlines(r)))
    if 'P5RW' in _HC: print('PT5 misses:',[ (i,r[0],r[1][:40]) for i,r in enumerate(_HC['P5RW']) if i not in _HC['P5HIT']])
    print('help pages fit:',dict(_HS),'still too long:',_HM)
    if VER: json.dump(MISS,open(W+'v104/missing.json','w'),ensure_ascii=False,indent=0)
    json.dump(_PREDUMP,open(W+('v104/prewrap.json' if VER else 'pc/prewrap.json'),'w'))
    json.dump(DUMP,open(W+('v104/texts_dump.json' if VER else 'pc/texts_dump.json'),'w'),ensure_ascii=False)
    _YN=_re.compile(rb'([0-9][0-9,]*(?:\.[0-9]+)?) (million|billion|thousand) yen')
    for _k in list(edits):
        _m=edits[_k];_m2=_YN.sub(lambda x:('$'+format(int(round(float(x.group(1).replace(b',',b''))*{b'thousand':1e3,b'million':1e6,b'billion':1e9}[x.group(2)]/159.0)),',')).encode(),_m)
        if _m2!=_m: edits[_k]=_m2
    out=bytearray();newpos=[]
    _GM={bytes.fromhex(a):bytes.fromhex(b) for a,b in json.load(open(W+'pc/gloss_map.json')).items()} if os.path.exists(W+'pc/gloss_map.json') else {}
    _GR=_re.compile(rb'\x02([\x10-\x19][\x64-\xff])')
    _gn=[0]
    def _gmap(m):
        def f(x):
            v=_GM.get(x.group(1))
            if v is None: return x.group(0)
            _gn[0]+=1;return b'\x02'+v
        return _GR.sub(f,m)
    # bank 31 corner bubble: hand-fitted <=4-line rewrites (fit31/*.json), matched on final text
    import fit31chk as _fc, fit31 as _f3
    _FINAL=[(b,o.encode('latin-1'),n.encode('latin-1')) for b,o,n in json.load(open(W+'pc/final_fix.json'))] if os.path.exists(W+'pc/final_fix.json') else []; _fin=[0]  # post-gloss byte fixes (bank-wide)
    _T,_FF=_fc.merged(); _F31=sorted(((r.encode('latin-1'),_f3.untok(v)) for r,(x,v) in _FF.items()),key=lambda t:-len(t[0])); _f31n=[0]
    _FD={}
    from joinfix import joinfix as _joinfix
    _RF=W+'recovered/wmm_recovered_%s.json'%('104' if VER else '1011')
    _REC={k:v.encode('latin-1') for k,v in json.load(open(_RF,encoding='utf8')).items()} if os.path.exists(_RF) and not os.environ.get('NO_RECOVERED') else {}
    print('recovered dialogue messages',len(_REC))
    for bi,(pos,msgs) in enumerate(pc):
        newpos.append(len(out));cnt=len(msgs);body=bytearray();offs=[]
        for k,m in enumerate(msgs):
            m=edits.get((bi,k),m)
            if _GM: m=_gmap(m)
            m=_re.sub(rb'(\x02[\x01-\x7f][\xc8\xc9\xca]\x01")(?=[a-z])',rb'\1 ',m)  # name var glued to next word ("{horse}has")
            for _b,_o,_n in _FINAL:
                if _b==bi and _o in m: m=m.replace(_o,_n); _fin[0]+=1
            if bi==7: m=_re.sub(rb'([.!?])(?=\x05)',rb'\1 ',m)  # composed race comments: keep a space between joined sentences
            if bi==31 and _F31:
                for _o,_n in _F31:
                    if _o in m: m=m.replace(_o,_n); _f31n[0]+=1
            m=_re.sub(rb'(\x02[\x01-\x7f]\xc8\x01")Its ',rb"\1's ",m)  # "{horse}Its distance..." -> "{horse}'s distance..."
            m=m.replace(b'\x02\x1e\xc8\x01"Let\'s not lose to \n',b'\x01"Let\'s not lose to \x02\x1e\xc8\x01".\n')
            for _a,_b in _HC.get('FINALRX',[]): m=_re.sub(_a,_b,m)
            if 'FINALFN' in _HC: m=_HC['FINALFN'](bi,k,m)
            if _REC: m=_REC.get(f'{bi}:{k}',m)   # recovered 2026-12-01 final messages (translations/recovered/README.md)
            m=_joinfix(m)[0]   # add the missing space where two text pieces are glued ("butwe")
            m=_re.sub(rb'(\^04~8~\x02D\xc8\^02\x01") has won\n(\^04~8~\x02\x1e\xc8\^02\x01")',rb'\1 went to\n\2',m)   # race-first win news: "<race> has won <horse>" -> "<race> went to <horse>" (same length, so a byte patch of an installed WMM.DAT stays valid)
            for _a,_b in ((b'\x01" To live up to \n\x01"\'s hopes, let\'s keep going, ',b'\x01" is counting on us,\n\x01"so let\'s keep on going, '),   # 2026-12-01: name was missing before "'s hopes" / "'s best"
                          (b'\x01"\'s hopes, let\'s keep going, ',b'\x01"Let\'s keep on going strong, '),
                          (b'\x01" To get a jockey who brings out \n\x01"\'s best, let\'s check regularly, ',b'\x01" needs a jockey who brings out\n\x01"its best - let\'s check regularly, '),
                          (b'\x01" To get a jockey who brings out \n\x01"\'s best, let\'s keep checking, ',b'\x01" needs a jockey who brings out\n\x01"its best - let\'s keep checking, ')):
                m=m.replace(_a,_b)
            for _a,_b in ((b'\x02\x1e\xc8\x01" \x02D\xc8\x01" won\n\x01"that!\n',b'\x02\x1e\xc8\x01" won \n\x01"the \x02D\xc8\x01"!\n'),   # "<horse> <race> won that!" -> "<horse> won the <race>!"
                          (b'\x01" last week\n\x02D\xc8\x01" won that',b'\x01" won the \n\x02D\xc8\x01" last week'),
                          (b'\x01"It\'s a small field.\n\x1bH\x01"The race tendency should settle down',b'\x01"Small field: tendency steady'+b'\x1bH'*16),
                          (b'\x01"Currently, \x02\x1e\xc8\x01" \x02\x18n\x01"plan is "\n\x01C\x02)\x00\x00\x01" ".\n\x01"Which training policy?\n\x01"We\'ll follow your policy for the rest of the year. Note Speed, Style\n\x01"and Power Focus risk building fatigue.',
                           b'\x01"Current plan for \x02\x1e\xc8\x01": "\x01C\x02)\x00\x00\x01"".\n\x01"Which training policy? It applies for the rest of the year.\n\x01"Note: Speed, Style and Power Focus can build up fatigue.'+b'\x1bH'*12),   # training-policy bubble: 5th line cut off
                          (b'\x01"Then \x02\x1e\xc8\x01" \x02\x18n\x01"plan to " \x01C\x06)\x00\x00\x01" ".',b'\x01"OK, \x02\x1e\xc8\x01"\'s plan is now "\x01C\x06)\x00\x00\x01"".'+b'\x1bH')):   # race-preview bubble overflowed (5 lines); \x1bH = no-op padding
                m=m.replace(_a,_b)
            _FD[f'{bi}:{k}']=m.decode('latin-1')
            offs.append(4+4*cnt+len(body));body+=m
        out+=struct.pack('<I',cnt)+struct.pack('<%dI'%cnt,*offs)+body
        while len(out)%0x40: out+=b'\0'
    json.dump(_FD,open(W+('v104/final_'+os.environ.get('FDTAG','cur')+'.json' if VER else 'pc/final_'+os.environ.get('FDTAG','cur')+'.json'),'w'))
    print('wrapsafe kept old wrap',_WSN[0])
    print('dialogue money msgs',_dmn[0]);print('gloss links remapped',_gn[0],'bubble rewrites',_f31n[0],'/',len(_F31),'final fixes',_fin[0],'/',len(_FINAL));os.makedirs(W+('pc_out104' if VER else 'pc_out'),exist_ok=True);open(W+('pc_out104/WMM.DAT' if VER else 'pc_out/WMM.DAT'),'wb').write(out)
    exe=open(W+'v104/WP10_2026.exe','rb').read() if VER else open(os.path.expanduser('~/mnt/Desktop/WINNING POST 10 TRANSLATION/Winning post 10 pc 1.01/Winning Post 10 2026/WP10_2026.exe'),'rb').read()
    TFO=0x3866c20 if VER else 0x384f800; mp={p:n for (p,_),n in zip(pc,newpos)}; recs=[]; i=0
    while True:
        v=struct.unpack_from('<Q',exe,TFO+8*i)[0]
        if v not in mp: break
        recs.append((TBL_RVA+8*i,struct.pack('<Q',mp[v]).hex())); i+=1
    print('table entries',i)
    json.dump(recs,open(W+('v104/wmm_tbl.json' if VER else 'pc/wmm_tbl.json'),'w'))
    tot=sum(len(m) for _,ms in pc for m in ms)
    print('msgs',tot and sum(len(ms) for _,ms in pc),'mapped',mapped,'unmapped',unm,'translated',full,'size',len(out))
if __name__=="__main__": main()
