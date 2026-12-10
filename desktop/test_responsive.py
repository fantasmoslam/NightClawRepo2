"""Windows native activity-aware conductor integration; no third-party modules.
Usage: python test_responsive.py baseline-DLL new-DLL output-directory
"""
import ctypes as c
import hashlib
import json
from pathlib import Path
import subprocess
import sys

def engine(path):
    e=c.CDLL(str(Path(path).resolve()))
    e.pc_render.argtypes=[c.POINTER(c.c_float),c.c_int]
    e.pc_init();e.pc_scene(2);e.pc_set(e.pc_global_id(0),160)
    return e

def render(e,seconds):
    import math
    b=(c.c_float*256)();h=hashlib.sha256()
    for pos in range(0,44100*seconds,128):
        n=min(128,44100*seconds-pos);e.pc_render(b,n)
        assert all(math.isfinite(v) and abs(v)<=1.05 for v in b[:2*n])
        h.update(bytes(b)[:n*8])
    return h.hexdigest()

if sys.argv[1]=='--muted-lead':
    e=engine(sys.argv[2]);e.pc_set(e.pc_track_param(2,0),0)
    if int(sys.argv[3]):
        e.pc_direction_set(0,1);e.pc_direction_set(4,0);e.pc_direction_set(1,100)
    e.pc_play(1);print(render(e,5));sys.exit()

old,new,out=sys.argv[1:];out=Path(out);out.mkdir(parents=True,exist_ok=True)
def run(dll,on):
    return subprocess.check_output([sys.executable,__file__,'--muted-lead',dll,str(on)],text=True).strip()
assert run(old,0)==run(new,1),'resting Lead must not thin supporting sequences'
e=engine(new);e.pc_direction_set(0,1);e.pc_direction_set(4,0);e.pc_direction_set(1,100);e.pc_play(1)
render(e,7)
assert e.pc_direction_stat(8) in (1,2),'sequence foreground window reached'
e.pc_note(60,1);notes=e.pc_direction_stat(10)
for second in range(8):
    render(e,1)
    assert e.pc_direction_stat(0)==0,'held manual Lead lost foreground'
    assert e.pc_direction_stat(9)&1,'held Lead lost active state'
assert e.pc_direction_stat(10)==notes+1,'held note was retriggered'
e.pc_note(60,0);render(e,2)
# Muted parts must yield even if their last note or phrase is still in memory.
for track in (1,2,3):e.pc_set(e.pc_track_param(track,0),0)
render(e,2)
assert e.pc_direction_stat(9)==0,'muted voice still claims foreground'
assert e.pc_direction_stat(0)==3,'empty foreground did not yield'
e.pc_scene(2)
assert all(e.pc_direction_stat(i)==0 for i in (10,11,12)),'scene carried old note history'
# Manual Lead does not cancel the intentional final breathing window.
e.pc_set(e.pc_track_param(2,0),80);e.pc_note(60,1)
for second in range(65):
    render(e,1)
    if e.pc_direction_stat(8)==4:
        assert e.pc_direction_stat(0)==4
        break
else:raise AssertionError('closing window not reached')
e.pc_panic();assert e.pc_playing()==0
(out/'responsive-checks.json').write_text(json.dumps({
    'muted_lead_support':'matches original PCM at full separation',
    'manual_lead':'eight-second hold preserves foreground without retrigger',
    'muted_parts':'yield immediately after level applies',
    'scene_change':'clears activity history',
    'closing_space':'preserved during manual Lead',
},indent=2))
print('PASS: resting foreground, manual held Lead, muted parts, scene reset, closing space.')
