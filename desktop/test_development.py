"""Compare whole passages against the 0.3 director and validate development.
Usage: python test_development.py old-DLL new-DLL v2-project output-directory
"""
import ctypes as c
import json
import math
from pathlib import Path
import struct
import subprocess
import sys

def engine(path):
    e=c.CDLL(str(Path(path).resolve()))
    e.pc_render.argtypes=[c.POINTER(c.c_float),c.c_int]
    e.pc_load.argtypes=[c.POINTER(c.c_ubyte),c.c_int]
    e.pc_init()
    return e

if sys.argv[1]=='--passage':
    e=engine(sys.argv[2]);new=int(sys.argv[3]);e.pc_scene(int(sys.argv[4]))
    e.pc_set(e.pc_global_id(0),160);e.pc_direction_set(0,1);e.pc_play(1)
    b=(c.c_float*2048)();metrics=[]
    for sec in range(96):
        left=44100
        while left:
            n=min(left,1024);e.pc_render(b,n);left-=n
            assert all(math.isfinite(x) and abs(x)<=1.05 for x in b[:2*n])
        if new:metrics.append([e.pc_direction_stat(i) for i in (13,14,15,16,17,18)])
    print(json.dumps({'notes':[e.pc_direction_stat(i) for i in (10,11,12)],'metrics':metrics}))
    sys.exit()

old,new,fixture,out=sys.argv[1:];results={}
for scene in (2,6,14):
    def passage(path,isnew):
        return json.loads(subprocess.check_output([sys.executable,__file__,'--passage',path,str(isnew),str(scene)],text=True))
    a,b=passage(old,0),passage(new,1)
    assert {m[0] for m in b['metrics']}==set(range(8)),'all sections must run'
    assert b['metrics'][-1][3]>0,'no developed patterns or motifs'
    assert max(m[1] for m in b['metrics'])>min(m[1] for m in b['metrics'])+10,'no activity contrast'
    results[str(scene)]={'old_notes':a['notes'],'new_notes':b['notes'],'new_variations':b['metrics'][-1][3],'drum_hits':b['metrics'][-1][5]}
    print(scene,results[str(scene)])
assert sum(sum(r['new_notes']) for r in results.values())>sum(sum(r['old_notes']) for r in results.values()),'new director is still thinning overall'
e=engine(new);raw=Path(fixture).read_bytes();assert struct.unpack_from('<I',raw,4)[0]==2
assert e.pc_load((c.c_ubyte*len(raw)).from_buffer_copy(raw),len(raw))==0
assert e.pc_direction_get(4)==70,'old project development default'
e.pc_direction_set(4,91)
e.pc_save.argtypes=[c.POINTER(c.c_ubyte),c.c_int]
size=e.pc_save_size();saved=(c.c_ubyte*size)();assert e.pc_save(saved,size)==size
assert struct.unpack_from('<I',bytes(saved),4)[0]==3
e.pc_init();assert e.pc_load(saved,size)==0 and e.pc_direction_get(4)==91,'Development not persisted' 
out=Path(out);out.mkdir(parents=True,exist_ok=True)
(out/'development-checks.json').write_text(json.dumps(results,indent=2))
print('PASS: positive activity and variation across full passages, section contrasts, v2 migration.')


