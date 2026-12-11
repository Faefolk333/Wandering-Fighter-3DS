"""Full AREA2-B original tables for explicit512-slot profile; no package."""
from stage_runner import ROOT,compile_groups
from event_flags import event_inactive
from prepare_native_tutorial import initial_data
from prepare_native_tutorial_script import generate as script
from prepare_native_tutorial_display import generate as display
def generate():
    s,c,blob=initial_data(6,512);paths=compile_groups(s['events'],c)
    rules=tuple(e['index']for e in s['events']if e['index']in paths and not event_inactive(e))
    if len(c.entities)!=245 or len(rules)!=1683 or max(c.groups)!=22:raise ValueError('AREA2-B source shape')
    script(6,'area2b',rules,512);display(6,'area2b',rules)
    (ROOT/'native/romfs/area2b-initial.bin').write_bytes(blob)
    print('AREA2-B245 initial /1683 active rules /512 capacity;',len(blob),'initial bytes')
if __name__=='__main__':generate()
