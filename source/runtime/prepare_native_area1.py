"""Full original AREA1 data for the shared bounded engine; no release build."""
from stage_runner import ROOT,compile_groups
from event_flags import event_inactive
from prepare_native_tutorial import initial_data
from prepare_native_tutorial_script import generate as script
from prepare_native_tutorial_display import generate as display

def generate():
    stage,core,blob=initial_data(4)
    paths=compile_groups(stage['events'],core)
    rules=tuple(e['index'] for e in stage['events'] if e['index'] in paths and not event_inactive(e))
    if len(core.entities)!=196 or len(rules)!=1615 or max(core.groups)!=19:
        raise ValueError('AREA1 source structure changed')
    script(4,'area1',rules)
    display(4,'area1',rules)
    (ROOT/'native/romfs/area1-initial.bin').write_bytes(blob)
    print('AREA1:',len(core.entities),'initial objects;',len(rules),'active events;',len(blob),'initial bytes')

if __name__=='__main__':generate()
