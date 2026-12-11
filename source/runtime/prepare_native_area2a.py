"""Full AREA2-A original data, shared source-model engine; no release build."""
from stage_runner import ROOT,compile_groups
from event_flags import event_inactive
from prepare_native_tutorial import initial_data
from prepare_native_tutorial_script import generate as script
from prepare_native_tutorial_display import generate as display

def generate():
    stage,core,blob=initial_data(5,capacity=512)
    paths=compile_groups(stage['events'],core)
    rules=tuple(e['index']for e in stage['events']if e['index']in paths and not event_inactive(e))
    if len(core.entities)!=238 or len(rules)!=1637 or max(core.groups)!=20:raise ValueError('AREA2-A source structure changed')
    script(5,'area2a',rules,capacity=512);display(5,'area2a',rules)
    (ROOT/'native/romfs/area2a-initial.bin').write_bytes(blob)
    print('AREA2-A:',len(core.entities),'initial objects;',len(rules),'active events;',len(blob),'initial bytes')

if __name__=='__main__':generate()
