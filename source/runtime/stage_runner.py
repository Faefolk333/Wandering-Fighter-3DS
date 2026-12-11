"""Audit one frame of original stage rules; unsupported events are quarantined.

No motion/animation update or presentation is claimed by this headless harness.
"""
import json
from pathlib import Path
from event_core import Entity,EventCore,UnsupportedRule
from collision import SpriteCollision
from audio_timing import build_catalog
from functools import lru_cache
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from prepare_preview import objects,scenes,metadata,DATA

@lru_cache(maxsize=1)
def audio_catalog():return build_catalog(DATA/'audio')

def qualifiers_until_sentinel(values):
    result=[]
    for value in values:
        if value==-1:break
        result.append(value)
    return tuple(result)

def compile_groups(events,core):
    """Initialize declarations once; actions may then toggle later groups."""
    stack=[];paths={}
    for event in events:
        group=next((c for c in event['conditions'] if (c['type'],c['code'])==(-1,-10)),None)
        if group:
            data=group['parameters'][0]['data'];gid=data['ID']
            core.groups[gid]=not bool(data['GroupFlags']['Value']&1)
            stack.append(gid)
        elif any((c['type'],c['code'])==(-1,-11) for c in event['conditions']):
            if not stack:raise ValueError('unbalanced original group markers')
            stack.pop()
        else:paths[event['index']]=tuple(stack)
    if stack:raise ValueError('unclosed original group')
    return paths

def make_entity(oid,x=0,y=0):
    definition=objects[str(oid)];p=definition['Properties']
    kind=definition['Header']['Type']
    if kind not in (2,3,7) and not (kind==32 and p.get('Identifier')=='XYOJ'):
        raise UnsupportedRule('unsupported created object type')
    e=Entity(oid,x=x,y=y,kind=definition['Header']['Type'])
    values=p.get('ObjectAlterableValues',{}).get('AlterableValues',[])
    e.values[:len(values)]=values
    e.qualifiers=qualifiers_until_sentinel(p.get('Qualifiers',[]))
    e.visible=bool(p.get('NewObjectFlags',{}).get('Value',0)&8)
    if kind==32:e.visible=False # Joystick2 is a non-rendered FrameObject.
    value=p.get('ObjectValue',{})
    e.counter=value.get('Initial',0)
    if e.kind==7:
        e.counter_min=value.get('Minimum',float('-inf'))
        e.counter_max=value.get('Maximum',float('inf'))
    animations=p.get('ObjectAnimations',{}).get('Animations',{})
    if animations:
        e.animation=0 if '0' in animations else int(next(iter(animations)))
        e.direction=animations[str(e.animation)]['Directions'][0]['Index']
    movements=p.get('ObjectMovements',{}).get('Movements',[])
    if movements:
        movement=movements[0]
        e.movement_type=movement['Type'];e.movement_data=movement['MovementDefinition'].copy()
        e.moving=bool(movement['Move'])
        if e.movement_type==4:
            e.speed=e.movement_data['Speed'] if e.moving else 0
            e.max_speed=e.movement_data['Speed']
            e.stopped_speed=0 if e.moving else e.max_speed
        elif e.movement_type==5 and e.moving:
            from motion import enter_node
            if e.movement_data['PathNodes']:enter_node(e,0)
    return e

def load_stage(index,previous=None,*,include_creation_records=False):
    stage=json.loads((DATA/f'ir-{index:02}.json').read_text())
    entities=[]
    for instance in scenes[index]['instances']:
        # CreateOnly is a shooting/creation template, not an initial instance.
        # Legacy native AREA1 fixtures explicitly opt into their old projection
        # until migrated; new scenes use the actual initial population.
        if instance['InstanceFlags']['Value']&8 and not include_creation_records:continue
        oid=instance['ObjectInfo'];definition=objects[str(oid)];p=definition['Properties']
        kind=definition['Header']['Type']
        if kind not in (2,3,7) and not (kind==32 and p.get('Identifier')=='XYOJ'):continue
        if p.get('ObjectFlags',{}).get('Value',0)&(1<<17):continue
        e=make_entity(oid,instance['PositionX'],instance['PositionY'])
        e.layer=instance['Layer'];e.z_order=len(entities);entities.append(e)
    core=EventCore(entities)
    if previous is not None:
        # Global alterables persist; scene position, movement and animation do
        # not. Match original named object identity rather than scene ordering.
        saved={key:values[:] for key,values in previous.global_object_values.items()}
        counters=previous.global_object_counters.copy();present_counters={}
        present={}
        for old in previous.entities:
            if not old.alive:continue
            definition=objects[str(old.definition)]
            if definition['Header']['ObjectFlags']['Value']&4:
                key=(definition['Name'],definition['Header']['Type'])
                if key in present and present[key]!=old.values:
                    raise UnsupportedRule('differing global instances need original-runtime trace')
                present[key]=old.values[:]
                saved[key]=old.values[:]
                if old.kind==7:
                    if key in present_counters and present_counters[key]!=old.counter:raise UnsupportedRule('differing global counters need original-runtime trace')
                    present_counters[key]=old.counter;counters[key]=old.counter
        core.global_object_values=saved
        core.global_object_counters=counters
        for new in entities:
            definition=objects[str(new.definition)]
            key=(definition['Name'],definition['Header']['Type'])
            if definition['Header']['ObjectFlags']['Value']&4 and key in saved:
                new.values=saved[key][:]
            if definition['Header']['ObjectFlags']['Value']&4 and new.kind==7 and key in counters:
                if not new.counter_min<=counters[key]<=new.counter_max:raise UnsupportedRule('global counter outside original bounds')
                new.counter=counters[key]
        core.globals=previous.globals[:]
        core.save_store=previous.save_store
    core.audio.catalog=audio_catalog()
    core.factory=make_entity
    from animation import resolve_animation
    core.animation_resolver=lambda oid,requested:resolve_animation(objects[str(oid)],requested)
    core.frame_index=index
    core.world_size=(stage['width'],stage['height'])
    core.collision=SpriteCollision(objects,metadata,DATA/'images')
    for instance in scenes[index]['instances']:
        definition=objects[str(instance['ObjectInfo'])]
        kind=definition['Header']['Type']
        if kind in (0,1) and definition['Properties'].get('ObstacleType')in(1,2):
            core.collision.background.append(core.collision.shape(Entity(instance['ObjectInfo'],x=instance['PositionX'],y=instance['PositionY'],kind=kind)))
    return stage,core

def audit_frame(index):
    from event_flags import event_inactive
    stage,core=load_stage(index)
    paths=compile_groups(stage['events'],core)
    executed=[];skipped=[];unsupported=[]
    for event in stage['events']:
        if event['index'] not in paths:continue
        if event_inactive(event) or any(not core.groups[g] for g in paths[event['index']]):
            skipped.append(event['index']);continue
        try:
            if core.execute(event):executed.append(event['index'])
        except UnsupportedRule as error:unsupported.append({'event':event['index'],'reason':str(error)})
    return {'stage':index,'name':stage['name'],'executed':executed,'inactive':skipped,'unsupported':unsupported,'note':'First-frame core audit only; not a gameplay-completion percentage'}

if __name__=='__main__':
    reports=[audit_frame(i) for i in (0,4)]
    output=ROOT/'analysis'/'runtime-audit.json'
    output.write_text(json.dumps(reports,ensure_ascii=False,indent=2),encoding='utf-8')
    for r in reports:print(r['name'],len(r['executed']),'executed,',len(r['inactive']),'inactive,',len(r['unsupported']),'unsupported')
