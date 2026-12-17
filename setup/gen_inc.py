import os, sys, re, importlib.util
def load(path):
    spec = importlib.util.spec_from_file_location("m", path); m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m); return m
def cesc(s):
    out=[]; prev_hex=False
    for ch in s:
        b=ch.encode('utf-8')
        if len(b)>1 or ord(ch)<0x20:
            out.append(''.join('\\x%02X'%x for x in b)); prev_hex=True; continue
        if prev_hex and ch in '0123456789abcdefABCDEF': out.append('" "')
        prev_hex=False
        out.append({'\\':'\\\\','"':'\\"'}.get(ch,ch))
    return '"'+''.join(out)+'"'
m=load(sys.argv[1]); out=sys.argv[2]; title=sys.argv[3]
fmt=re.compile(r'%[-+ #0]*\d*(?:\.\d+)?(?:ll|l|h)?[sdiuxXfcp%]')
lines=[f"// {title}: Turkce kaynak metin -> en, de, fr, es, pt, ru, zh (UTF-8). Uretildi: i18n/{os.path.basename(sys.argv[1])}","static const LangEntry kLangTable[] = {"]
bad=0
for k,v in m.T.items():
    assert len(v)==7,(k,len(v))
    fk=fmt.findall(k)
    for t in v:
        if fmt.findall(t)!=fk: print("FORMAT MISMATCH",k,t); bad+=1
    lines.append("    {"+cesc(k)+", {"+", ".join(cesc(t) for t in v)+"}},")
lines.append("};")
open(out,'w',encoding='ascii').write("\n".join(lines)+"\n")
print(len(m.T),"entries, format errors:",bad)
