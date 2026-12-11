"""All original AREA4 A/B/C programs/art, shared512-slot profiles; no package."""
from stage_runner import ROOT,compile_groups
from event_flags import event_inactive
from prepare_native_tutorial import initial_data
from prepare_native_tutorial_script import generate as script
from prepare_native_tutorial_display import generate as display

PROFILES=((8,'area4a',1920,270,22,1657),(9,'area4b',1280,257,22,1656),(10,'area4c',1920,267,23,1675))
def generate():
    for index,name,width,initial,groups,active in PROFILES:
        s,c,blob=initial_data(index,512);paths=compile_groups(s['events'],c)
        rules=tuple(e['index']for e in s['events']if e['index']in paths and not event_inactive(e))
        if (s['width'],s['height'],len(c.entities),len(rules),max(c.groups)+1)!=(width,800,initial,active,groups):raise ValueError(name+' source shape changed')
        script(index,name,rules,512);display(index,name,rules)
        (ROOT/'native/romfs'/f'{name}-initial.bin').write_bytes(blob)
        print(name,initial,'initial /',active,'active /512 capacity;',len(blob),'initial bytes',flush=True)
if __name__=='__main__':generate()
