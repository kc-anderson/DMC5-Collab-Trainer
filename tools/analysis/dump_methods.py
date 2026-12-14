import ijson, json, sys
f=open('/mnt/user-data/uploads/Devil May Cry 5/il2cpp_dump.json','rb')
meth=[]; fields={}; types={}
for tname, t in ijson.kvitems(f, ''):
    ms=t.get('methods') or {}
    for mname, m in ms.items():
        fn=m.get('function','0')
        try: a=int(fn,16)
        except: continue
        if a: meth.append((a-0x140000000, tname, mname))
    fs=t.get('fields') or {}
    fl={}
    for fname, fd in fs.items():
        if fd.get('flags','') and 'Static' in fd.get('flags',''): continue
        try: fl[fname]=int(fd.get('offset_from_base','0x0'),16)
        except: pass
    if fl: fields[tname]=fl
    types[tname]={'parent':t.get('parent',''),'size':t.get('size',''),'address':t.get('address','')}
meth.sort()
json.dump(meth,open('tu8_methods.json','w'))
json.dump(fields,open('tu8_fields.json','w'))
json.dump(types,open('tu8_types.json','w'))
print(len(meth),len(fields))
