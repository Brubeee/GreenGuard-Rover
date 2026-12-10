from pathlib import Path
import json,hashlib
import FreeCAD as A,Part,Mesh
V=A.Vector;root=Path(__file__).resolve().parent;d=A.openDocument(str(root/'GreenGuard_Neptune3Pro_Assembly_REVIEW.FCStd'))
rear=d.getObject('Main_Chassis_Rear_With_Alignment_Keys').Shape;front=d.getObject('Main_Chassis_Front_With_Key_Sockets').Shape
objects=[o for o in d.Objects if hasattr(o,'Shape') and not o.Shape.isNull()]
excluded=['Main_Chassis_Rear_With_Alignment_Keys','Main_Chassis_Front_With_Key_Sockets','REF_Steel_Splice_Left','REF_Steel_Splice_Right']
targets=[o for o in objects if o.Name not in excluded]
hits=[]
for x in (-95,-78,-52,-35):
 for y in (-57,57):
  # Fictitious simple vertical through-bolt + 7mm washer/head and nut.
  vols=[('shaft',Part.makeCylinder(1.55,16,V(x,y,64))),('top_washer_or_nut',Part.makeCylinder(3.5,4,V(x,y,76))),('bottom_washer_or_head',Part.makeCylinder(3.5,4,V(x,y,64)))]
  for kind,shape in vols:
   for o in targets:
    if shape.BoundBox.intersect(o.Shape.BoundBox):
     v=shape.common(o.Shape).Volume
     if v>1e-5:hits.append({'x':x,'y':y,'part':o.Name,'kind':kind,'overlap':round(v,4)})
  for bname,b in [('front',front),('rear',rear)]:
   sh=vols[0][1]
   if sh.BoundBox.intersect(b.BoundBox):
    v=sh.common(b).Volume
    if v>1e-5:hits.append({'x':x,'y':y,'part':bname,'kind':'shaft','overlap':round(v,4)})
# Plate collision with purchased or printed models in nominal assembly.
for name in ('REF_Steel_Splice_Left','REF_Steel_Splice_Right'):
 p=d.getObject(name).Shape
 for o in targets:
  if p.BoundBox.intersect(o.Shape.BoundBox):
   v=p.common(o.Shape).Volume
   if v>1e-5:hits.append({'plate':name,'part':o.Name,'kind':'plate','overlap':round(v,4)})
res={'scope':'Simplified candidate bolt and washer envelopes vs static references; not actual hardware, screwdriver access, continuous movement or strength.','hits':hits}
(root/'splice_clearance_report.json').write_text(json.dumps(res,indent=2));print(json.dumps(res,indent=2))
