"""Native integration checks. Run with Python on Windows; uses only stdlib.

Arguments: baseline-DLL new-DLL original-v1-project output-directory
Each render runs in a fresh process to compare identical initialized engines.
"""
import ctypes as c
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

def engine(path):
    e=c.CDLL(str(Path(path).resolve()))
    e.pc_render.argtypes=[c.POINTER(c.c_float),c.c_int]
    e.pc_save.argtypes=[c.POINTER(c.c_ubyte),c.c_int]
    e.pc_load.argtypes=[c.POINTER(c.c_ubyte),c.c_int]
    e.pc_init()
    return e

def render(e, seconds):
    import math
    buf=(c.c_float*256)(); h=hashlib.sha256(); peak=0
    for pos in range(0,44100*seconds,128):
        n=min(128,44100*seconds-pos);e.pc_render(buf,n)
        h.update(bytes(buf)[:n*8])
        for x in buf[:n*2]:
            assert math.isfinite(x) and abs(x)<=1.05
            peak=max(peak,abs(x))
    return dict(hash=h.hexdigest(),peak=peak)

if len(sys.argv)>1 and sys.argv[1]=='--render':
    e=engine(sys.argv[2]);e.pc_scene(int(sys.argv[3]))
    mode=int(sys.argv[4])
    if mode:
        e.pc_direction_set(0,1);e.pc_direction_set(1,100);e.pc_direction_set(2,100)
    e.pc_play(1);r=render(e,70)
    if mode:r['stats']=[e.pc_direction_stat(i) for i in range(8)]
    print(json.dumps(r));sys.exit()

baseline,new,fixture,out=sys.argv[1:]
out=Path(out);out.mkdir(parents=True,exist_ok=True);results={}
for scene in (2,6,14):
    def audition(dll,mode=0):
        return json.loads(subprocess.check_output([sys.executable,__file__,'--render',dll,str(scene),str(mode)],text=True))
    a,b=audition(baseline),audition(new)
    assert a==b, ('disabled conductor changed original audio',scene,a,b)
    directed=audition(new,1)
    assert directed['hash']!=a['hash'] and directed['peak']>.0001
    assert sum(directed['stats'][6:])>0,'support was never suppressed'
    results[str(scene)]={'original':a,'conductor':directed}
e=engine(new)
raw=Path(fixture).read_bytes();buf=(c.c_ubyte*len(raw)).from_buffer_copy(raw)
assert struct.unpack_from('<I',raw,4)[0]==1
assert e.pc_load(buf,len(raw))==0 and e.pc_direction_get(0)==0
assert e.pc_planner_get(0)==1,'v1 legacy state changed'
e.pc_direction_set(0,1);assert e.pc_planner_get(0)==0
e.pc_direction_set(1,93);e.pc_direction_set(2,77);e.pc_direction_set(3,123456)
n=e.pc_save_size();saved=(c.c_ubyte*n)();assert e.pc_save(saved,n)==n
assert struct.unpack_from('<I',bytes(saved),4)[0]==3
e.pc_init();assert e.pc_load(saved,n)==0
assert [e.pc_direction_get(i) for i in range(4)]==[1,93,77,123456]
assert e.pc_load(saved,n-1)!=0
bad=bytearray(saved);struct.pack_into('<i',bad,len(bad)-8,0)
h=2166136261
for value in bad[16:]:h=((h^value)*16777619)&0xffffffff
struct.pack_into('<I',bad,12,h)
assert e.pc_load((c.c_ubyte*n).from_buffer_copy(bad),n)!=0
assert e.pc_direction_get(3)==123456,'failed load mutated state'
e.pc_play(1);e.pc_note(60,1);render(e,2);e.pc_note(60,0);render(e,2);e.pc_panic()
assert e.pc_playing()==0
results['projects']='v1 migration, v2 round trip, malformed state, manual held note and panic passed'
(out/'conductor-checks.json').write_text(json.dumps(results,indent=2))
print('PASS: original audio identical in three 70-second scenes; conductor active, v1/v2 projects, validation, manual notes, panic.')
