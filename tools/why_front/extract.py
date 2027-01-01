import re, json, sys
s=open(sys.argv[1]).read()
polys=[]
for m in re.finditer(r'\(gr_poly\s*\(pts(.*?)\)\s*\(stroke.*?\(layer "([^"]+)"\)',s,re.S):
    if m.group(2)!='F.SilkS': continue
    pts=[(float(a),float(b)) for a,b in re.findall(r'\(xy ([-\d.]+) ([-\d.]+)\)',m.group(1))]
    polys.append(pts)
json.dump(polys,open('silk.json','w'))
print(len(polys))
