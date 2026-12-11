"""Full original AREA3 program/art for the shared512-slot profile; no package."""
from stage_runner import ROOT,compile_groups
from event_flags import event_inactive
from prepare_native_tutorial import initial_data
from prepare_native_tutorial_script import generate as script
from prepare_native_tutorial_display import generate as display
def generate():
    s,c,blob=initial_data(7,512);paths=compile_groups(s['events'],c)
    rules=tuple(e['index']for e in s['events']if e['index']in paths and not event_inactive(e))
    if len(c.entities)!=225 or len(rules)!=1698 or max(c.groups)!=23:raise ValueError('AREA3 source shape changed')
    script(7,'area3',rules,512);display(7,'area3',rules)
    (ROOT/'native/romfs/area3-initial.bin').write_bytes(blob)
    print('AREA3:225 initial /1698 active /512 capacity;',len(blob),'initial bytes')
if __name__=='__main__':generate()
