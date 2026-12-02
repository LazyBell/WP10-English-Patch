# Glued segments: "but\x01\"we" shows as "butwe" in game - add the missing space (found 2026-12-01, 404 places).
import re
_JP=re.compile(rb'(?<=[ -~])([A-Za-z,.!?;:])\x01"(?=[A-Za-z(\'"])')
def joinfix(m):
    out=bytearray(); last=0; n=0
    for x in _JP.finditer(m):
        seg=m[:x.start()+1].rsplit(b'\x01"',1)[-1]
        if not re.fullmatch(rb'[ -~\n]*',seg) or len(seg)<2: continue
        out+=m[last:x.start()+1]+b' \x01"'; last=x.end(); n+=1
    out+=m[last:]
    return bytes(out),n
