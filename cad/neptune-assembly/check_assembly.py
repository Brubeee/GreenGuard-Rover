from pathlib import Path
import FreeCAD as A,json
root=Path(__file__).resolve().parent;d=A.openDocument(str(root/'GreenGuard_Neptune3Pro_Assembly_REVIEW.FCStd'))
new=['Main_Chassis_Rear_With_Alignment_Keys','Main_Chassis_Front_With_Key_Sockets','Sculpted_Cover_Rear','Sculpted_Cover_Front']
obj=[o for o in d.Objects if hasattr(o,'Shape') and not o.Shape.isNull()];hits=[];seen=set()
for nm in new:
 a=d.getObject(nm)
 for b in obj:
  if a.Name==b.Name or b.Name.startswith('REF_Steel_Splice_'):continue
  pair=tuple(sorted((a.Name,b.Name)))
  if pair in seen:continue
  seen.add(pair)
  if a.Shape.BoundBox.intersect(b.Shape.BoundBox):
   v=a.Shape.common(b.Shape).Volume
   if v>1e-4:hits.append({'a':a.Name,'b':b.Name,'volume_mm3':round(v,5)})
report={'scope':'Static intersections between new parts and existing simplified references and printed parts; no kinematics or physical fit.','hits':hits}
(root/'assembly_interference_report.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
