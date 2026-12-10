from pathlib import Path
import FreeCAD as A,Part,MeshPart
V=A.Vector;root=Path(__file__).resolve().parent;d=A.openDocument(str(root/'GreenGuard_Neptune3Pro_Assembly_REVIEW.FCStd'))
out=root/'optional_joint_test';out.mkdir(exist_ok=True)
for name,fn in [('Main_Chassis_Rear_With_Alignment_Keys','TEST_Splice_Rear'),('Main_Chassis_Front_With_Key_Sockets','TEST_Splice_Front')]:
 s=d.getObject(name).Shape.common(Part.makeBox(50,27,10,V(-90,48,68))).removeSplitter()
 print(fn,len(s.Solids),s.isValid())
 if not s.isValid() or len(s.Solids)!=1:raise RuntimeError('bad joint coupon')
 b=s.BoundBox;s.translate(V(-b.XMin,-b.YMin,-b.ZMin));mesh=MeshPart.meshFromShape(Shape=s,LinearDeflection=.08,AngularDeflection=.2,Relative=False)
 if not mesh.isSolid() or mesh.countComponents()!=1:raise RuntimeError('bad mesh')
 mesh.write(str(out/(fn+'.stl')))
