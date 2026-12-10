from pathlib import Path
import json, hashlib, math
import FreeCAD as A, Part, MeshPart, Import
V=A.Vector;root=Path(__file__).resolve().parent;out=root/'parts';out.mkdir(exist_ok=True)
d=A.openDocument(str(root/'baseline/R5_Mast_Assembly.FCStd'))
body=d.getObject('Main_Chassis_Integrated_Walls_Mast_And_Pivot').Shape
lid=d.getObject('Single_Sculpted_Removable_Cover').Shape
seam=-65.0
def box(x,y,z,dx,dy,dz):return Part.makeBox(dx,dy,dz,V(x,y,z))
def cyl(r,h,x,y,z,axis=V(0,0,1)):return Part.makeCylinder(r,h,V(x,y,z),axis)
def cutall(s,cs):
 for c in cs:s=s.cut(c)
 return s.removeSplitter()
rear=body.common(box(-200,-160,0,135,320,250)).removeSplitter()
front=body.common(box(-65,-160,0,265,320,250)).removeSplitter()
# Two integral locating tongues. Thick metal strips carry the bridging load;
# keys are for alignment and contact, not relied on as the only joint.
for y in (-68,68):
 tongue=box(-66,y-4.8,71.6,11,9.6,2.8)
 pocket=box(-65.05,y-5.0,71.4,10.25,10,3.2)
 rear=rear.fuse(tongue).removeSplitter();front=front.cut(pocket).removeSplitter()
holes=[(-95,y) for y in (-57,57)]+[(-78,y) for y in (-57,57)]+[(-52,y) for y in (-57,57)]+[(-35,y) for y in (-57,57)]
for x,y in holes:
 cutter=cyl(1.7,20,x,y,65)
 rear=rear.cut(cutter).removeSplitter();front=front.cut(cutter).removeSplitter()
# Roof halves are independently attached to R5 flange using original M3 screws.
rear_lid=lid.common(box(-200,-160,0,200,320,250)).removeSplitter()
front_lid=lid.common(box(0,-160,0,200,320,250)).removeSplitter()
for n in ['Main_Chassis_Integrated_Walls_Mast_And_Pivot','Single_Sculpted_Removable_Cover']:d.removeObject(n)
new=[]
for n,s in [('Main_Chassis_Rear_With_Alignment_Keys',rear),('Main_Chassis_Front_With_Key_Sockets',front),('Sculpted_Cover_Rear',rear_lid),('Sculpted_Cover_Front',front_lid)]:
 if not s.isValid() or len(s.Solids)!=1:raise RuntimeError((n,'invalid or disconnected',len(s.Solids)))
 o=d.addObject('PartDesign::Feature',n);o.Label=n.replace('_',' ');o.Shape=s;new.append(o)
plates=[]
for y in (-57,57):
 plate=box(-105,y-8,67,80,16,3)
 plate=cutall(plate,[cyl(1.7,5,x,y,66) for x in (-95,-78,-52,-35)])
 o=d.addObject('PartDesign::Feature','REF_Steel_Splice_'+('Left' if y<0 else 'Right'));o.addProperty('App::PropertyBool','IsReference');o.IsReference=True;o.Label='REFERENCE ONLY - steel splice strip, purchased/fabricated';o.Shape=plate;plates.append(o)
d.recompute()
# Parts remain separate in assembled document. The reference plates are not STL files.
items=[(new[0],((0,0,1),45)),(new[1],None),(new[2],((1,0,0),180)),(new[3],((1,0,0),180)),
       (d.getObject('Front_Rocker_With_Metal_Bracket_Platforms'),((0,0,1),45)),
       (d.getObject('Mast_Removable_Clamp_Jaw'),None),
       (d.getObject('Printed_Mast_Lower_16mm'),((0,1,0),90)),
       (d.getObject('Printed_Mast_Upper_And_Phone_Carrier'),((0,1,0),90)),
       (d.getObject('Printed_Phone_Adjustable_Jaw'),None)]
records=[]
for o,rot in items:
 s=o.Shape.copy()
 if rot:s.rotate(V(0,0,0),V(*rot[0]),rot[1])
 b=s.BoundBox; dims=[round(b.XLength,3),round(b.YLength,3),round(b.ZLength,3)]
 s.translate(V(-b.XMin,-b.YMin,-b.ZMin))
 mesh=MeshPart.meshFromShape(Shape=s,LinearDeflection=.1,AngularDeflection=.2,Relative=False)
 if not mesh.isSolid() or mesh.countComponents()!=1:raise RuntimeError('invalid mesh '+o.Name)
 path=out/(o.Name+'.stl');mesh.write(str(path))
 records.append({'name':o.Name,'dims_mm':dims,'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'within_225x225x280':dims[0]<=225 and dims[1]<=225 and dims[2]<=280})
 if not records[-1]['within_225x225x280']:raise RuntimeError('bed fail '+str(records[-1]))
d.saveAs(str(root/'GreenGuard_Neptune3Pro_Assembly_REVIEW.FCStd'))
Import.export([o for o in d.Objects if hasattr(o,'Shape') and not o.Shape.isNull()],str(root/'GreenGuard_Neptune3Pro_Assembly_REVIEW.step'))
report={'parts':records,'body_pair_intersection_mm3':rear.common(front).Volume,'roof_pair_intersection_mm3':rear_lid.common(front_lid).Volume,
 'plate_body_intersection_mm3':[[p.Name,round(p.Shape.common(rear).Volume,5),round(p.Shape.common(front).Volume,5)] for p in plates],
 'scope':'Nominal solid and mesh checks only. These do not prove printability, strength, fastener access, or physical fit.'}
(root/'initial_geometry_report.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
