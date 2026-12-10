from pathlib import Path
import FreeCAD as A,Part,json
V=A.Vector;r=Path.cwd();d=A.openDocument(str(r/'GreenGuard_Neptune3Pro_Assembly_REVIEW.FCStd'));hits=[]
objects=[o for o in d.Objects if hasattr(o,'Shape') and not o.Shape.isNull() and not o.Name.startswith(('Main_Chassis_','Sculpted_Cover_','REF_Steel_Splice'))]
for x in (-95,-78,-52,-35):
 for y in (-57,57):
  tool=Part.makeCylinder(2.5,60,V(x,y,78))
  for o in objects:
   if tool.BoundBox.intersect(o.Shape.BoundBox):
    v=tool.common(o.Shape).Volume
    if v>1e-5:hits.append({'x':x,'y':y,'obstruction':o.Name,'volume':round(v,3)})
result={'scope':'5mm straight tool shaft upward, cover removed, nominal simplified objects. No handles or hands modeled.','hits':hits}
(r/'splice_tool_access_report.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
