from pathlib import Path
import FreeCAD
import Mesh,json,hashlib
r=Path.cwd();a=[]
for p in sorted((r/'parts').glob('*.stl'))+sorted((r/'optional_joint_test').glob('*.stl')):
 m=Mesh.Mesh(str(p));row={'file':p.relative_to(r).as_posix(),'closed':m.isSolid(),'components':len(m.getSeparateComponents()),'nonmanifold':m.hasNonManifolds(),'sha256':hashlib.sha256(p.read_bytes()).hexdigest()};a.append(row)
 if not row['closed'] or row['components']!=1 or row['nonmanifold']:raise RuntimeError(row)
report={'scope':'STL topology only, not physical printability or strength.','mesh_count':len(a),'meshes':a}
(r/'mesh_validation_report.json').write_text(json.dumps(report,indent=2));print('PASS',len(a),'single closed manifold meshes')
