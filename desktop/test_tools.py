"""Windows native NightClaw control and project regression checks.
Usage: python desktop/test_tools.py DLL output-directory
"""
import ctypes as c
import json
import math
from pathlib import Path
import sys
e=c.CDLL(str(Path(sys.argv[1]).resolve()))
e.pc_render.argtypes=[c.POINTER(c.c_float),c.c_int]
e.pc_save.argtypes=[c.POINTER(c.c_ubyte),c.c_int]
e.pc_load.argtypes=[c.POINTER(c.c_ubyte),c.c_int]
e.pc_init()
def render(frames=4410):
    b=(c.c_float*256)()
    while frames:
        n=min(128,frames);e.pc_render(b,n)
        assert all(math.isfinite(x) and abs(x)<=1.05 for x in b[:n*2])
        frames-=n
n=e.pc_param_count();assert n==141
for group in range(e.pc_tool_group_count()):
    for col in range(12):
        p=e.pc_tool_group_param(group,col)
        assert p==-1 or 0<=p<n
mask_ids=[p for p in range(n) if e.pc_param_is_mask(p)]
assert len(mask_ids)==7
for p in range(n):
    lo,hi=e.pc_min(p),e.pc_max(p)
    e.pc_set(p,(lo+hi)//2)
for p in mask_ids:e.pc_set(p,-1)
render(128)
assert all(e.pc_get(p)==-1 for p in mask_ids),'16th pattern bit lost'
assert e.pc_pool_set(1)==-1 and e.pc_pool_set(0x90)==-1
assert e.pc_pool_set(0x91)==0
before=[e.pc_get(p) for p in range(n)]
size=e.pc_save_size();data=(c.c_ubyte*size)();assert e.pc_save(data,size)==size
e.pc_init();assert e.pc_load(data,size)==0
assert before==[e.pc_get(p) for p in range(n)] and e.pc_pool_get()==0x91
e.pc_init();e.pc_play(1);e.pc_note(60,1)
for i in range(4):
    for value in (-50,0,50):
        e.pc_macro_set(i,value);assert e.pc_macro_get(i)==value
        render();e.pc_macro_set(i,0)
for i in range(16):
    e.pc_tool_set(3,1<<i);assert e.pc_tool_state(3)==1<<i
    render();e.pc_tool_set(3,0)
for kind,value in ((0,1),(1,1),(2,127),(4,7),(5,31),(6,1)):
    e.pc_tool_set(kind,value);assert e.pc_tool_state(kind)==value
    render();e.pc_tool_set(kind,0)
for action in (0,1,2,3,5):e.pc_tool_action(action);render()
e.pc_tool_set(0,1);e.pc_tool_set(3,65535);e.pc_panic();render(128)
assert all(e.pc_tool_state(i)==0 for i in range(6))
e.pc_tool_action(4);render(128)
assert e.pc_scene_current()==2
out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
(out/'tools-checks.json').write_text(json.dumps({'parameters':n,'groups':e.pc_tool_group_count(),'pattern_lanes':len(mask_ids),'effects':16,'macros':4,'checks':'signed mask persistence, all-parameter save/load, custom scale validation, live controls, actions, panic'},indent=2))
print('PASS: all 141 parameters, 16-bit lanes, project round trip, custom scales, macros, sixteen effects, actions and release.')
