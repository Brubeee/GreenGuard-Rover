from pathlib import Path
import FreeCAD as A,Part,MeshPart
V=A.Vector;r=Path.cwd();d=A.openDocument(str(r/'GreenGuard_Neptune3Pro_Assembly_REVIEW.FCStd'))
for n in ('Printed_Mast_Lower_16mm','Printed_Mast_Upper_And_Phone_Carrier'):
 s=d.getObject(n).Shape.common(Part.makeBox(30,30,35,V(-50,-15,245))).removeSplitter()
 assert s.isValid() and len(s.Solids)==1
 s.rotate(V(0,0,0),V(0,1,0),90);b=s.BoundBox;s.translate(V(-b.XMin,-b.YMin,-b.ZMin))
 m=MeshPart.meshFromShape(Shape=s,LinearDeflection=.08,AngularDeflection=.2,Relative=False);assert m.isSolid() and m.countComponents()==1
 m.write(str(r/'optional_joint_test'/('TEST_'+n+'.stl')))
 print(n,round(b.XLength,2),round(b.YLength,2),round(b.ZLength,2))
