"""All initial tutorial objects/masks, explicit partial event-core projection.

No source scheduler, animation, renderer or console package is replaced.
Unsupported rules are listed, never silently treated as implemented.
"""
import json,struct
from stage_runner import ROOT,load_stage,compile_groups,objects
from collision import Shape
from event_flags import event_inactive
from compile_native_rules import compile_rules

def initial_data(scene_index,capacity=256):
    s,c=load_stage(scene_index)
    if capacity not in(256,512)or not 0<len(c.entities)<=capacity:raise ValueError('large scene population capacity')
    blob=bytearray(struct.pack('<4siiiII',b'WFL1',scene_index,s['width'],s['height'],len(c.entities),len(c.collision.background)))
    def mask(shape,entity=None):
        x,y=shape.x,shape.y
        if entity is not None:x-=int(entity.x);y-=int(entity.y)
        data=b''.join(row.to_bytes((shape.width+7)//8,'little')for row in shape.rows)
        return struct.pack('<iiiiI',x,y,shape.width,shape.height,len(data))+data
    for e in c.entities:
        blob+=struct.pack('<iII2d32dI',e.definition,e.kind,int(e.visible),e.x,e.y,*e.values,len(e.qualifiers))
        blob+=b''.join(struct.pack('<I',q)for q in e.qualifiers)
        bounded=e.kind==7
        blob+=struct.pack('<I3d3i',int(bounded),e.counter,e.counter_min if bounded else 0,
                          e.counter_max if bounded else 0,e.paragraph,e.animation,e.frame)
        blob+=mask(c.collision.shape(e) if e.kind!=32 else Shape(int(e.x),int(e.y),0,0,()),e)
    for shape in c.collision.background:blob+=mask(shape)
    return s,c,blob

def generate():
    s,c,blob=initial_data(28);paths=compile_groups(s['events'],c)
    if len(c.entities)!=189 or (s['width'],s['height'])!=(640,800):raise ValueError('tutorial source structure changed')
    supported=[];pending=[]
    for e in s['events']:
        if e['index'] not in paths or event_inactive(e):continue
        try:
            if any((i['type'],i['code'])==(2,-14)for i in e['conditions']):raise ValueError('contact trigger needs scene collision scheduler')
            compile_rules(rule_ids=(e['index'],),scene_index=28,emit=False,stage=s)
            supported.append(e['index'])
        except (ValueError,KeyError) as error:pending.append({'id':e['index'],'reason':str(error)})
    destination=ROOT/'native/tests/tutorial_core_rules.h'
    compile_rules(destination,supported,28,stage=s)
    (ROOT/'native/romfs/tutorial-initial.bin').write_bytes(blob)
    report={'scene':28,'entities':len(c.entities),'backgrounds':len(c.collision.background),
            'bytes':len(blob),'core_rule_ids':supported,'pending_rules':pending,
            'limitations':'Initial masks and explicit event-core slice only. Not a loaded main scene or complete tutorial: groups, motions, animation/mask updates, scripted creation, collision dispatch, presentation and audio remain pending.'}
    (ROOT/'analysis/native-tutorial-data.json').write_text(json.dumps(report,indent=2)+'\n')
    print(len(c.entities),'initial entities,',len(c.collision.background),'original solid backdrops,',len(blob),'bytes;',len(supported),'core rules,',len(pending),'explicitly pending; no package')
    return s,c,supported

if __name__=='__main__':generate()
