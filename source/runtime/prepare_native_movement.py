"""Generate explicit AREA 1 slices, not a full-game export.

prepare(enemy_hits=True) writes a separate WFM2 fixture for the enemy adapter;
it does not replace movement.bin used by the unreleased main scheduler.
"""
import json,struct
from stage_runner import load_stage,objects,ROOT
from compile_native_rules import compile_rules,RULE_IDS
COMBAT_IDS=(866,867,872,873,874,875)+tuple(range(1543,1568))
ENEMY_HIT_IDS=tuple(range(966,980))+(1291,1295)

def prepare(enemy_hits=False,death=False,gold=False,hurt=False,revival=False,player_death=False):
    if player_death:revival=True
    if revival:hurt=True
    if hurt:gold=True
    if gold:death=True
    if death:enemy_hits=True
    startup,old=load_stage(0)
    old.execute(startup['events'][0]);old.execute(startup['events'][1])
    # Preserve historical explicit AREA1 fixtures, including template records.
    # New scene loaders exclude CreateOnly by default; migration is separate.
    stage,core=load_stage(4,old,include_creation_records=True)
    rules=compile_rules(ROOT/'native'/'source'/'movement_rules.h',tuple(range(68,219))+tuple(range(1218,1231))+(1240,1241,1595))
    combat=compile_rules(ROOT/'native/source/combat_rules.h',COMBAT_IDS)
    hits=compile_rules(ROOT/'native/source/enemy_hit_rules.h',ENEMY_HIT_IDS) if enemy_hits else []
    # Both generated tables use the same local name in distinct translation units.
    ids={i['objectId'] for r in rules for i in r['conditions']+r['actions'] if i['type']==2 and i['objectId']<32768}
    ids.update(i['objectId'] for r in combat for i in r['conditions']+r['actions'] if i['type']==2 and i['objectId']<32768)
    ids.update(i['objectId'] for r in hits for i in r['conditions']+r['actions'] if i['type'] in (2,3,7) and i['objectId']<32768)
    if death:ids.add(4) # experience counter used by complete original rule 1301
    if gold:ids.update((6,134)) # money and original pickup silhouette
    if hurt:ids.update((12,76,77,78,79,95,96,121)) # life, body visibility, hurt silhouettes, damage counter
    if revival:ids.update((7,11)) # original potion indicator and maximum-life counter
    if player_death:ids.update((115,117)) # scroll-independent parents for original 1194
    qualifiers={c['parameters'][0]['data']['ObjectInfo']&32767 for r in rules for c in r['conditions'] if c['code']==-4 and c['parameters'][0]['data']['ObjectInfo']&32768}
    entities=[e for e in core.entities if e.definition in ids or any(q in qualifiers for q in e.qualifiers)]
    if len(entities)>64:raise ValueError('movement slice exceeds native VM capacity')
    positions=[]
    for a in stage['events'][67]['actions']:
        if a['code']!=1 or a['objectId'] not in ids:continue
        d=a['parameters'][0]['data']
        if d['PositionFlags']['Value']!=8 or d['ObjectInfoParent']!=80 or d['Direction']!=0:
            raise ValueError('movement binding needs additional semantics')
        for index,e in enumerate(entities):
            if e.definition==a['objectId']:positions.append((index,d['X'],d['Y']))
    blob=bytearray(b'WFM2' if enemy_hits else b'WFM1')
    blob+=struct.pack('<III',len(entities),len(core.collision.background),len(positions))
    def mask(shape,relative=None):
        x,y=shape.x,shape.y
        if relative is not None:x-=int(relative.x);y-=int(relative.y)
        stride=(shape.width+7)//8;pixels=b''.join(row.to_bytes(stride,'little') for row in shape.rows)
        return struct.pack('<iiiiI',x,y,shape.width,shape.height,len(pixels))+pixels
    for e in entities:
        blob+=struct.pack('<idd',e.definition,e.x,e.y)+struct.pack('<32d',*e.values)
        blob+=struct.pack('<I',len(e.qualifiers))+b''.join(struct.pack('<I',q) for q in e.qualifiers)
        blob+=mask(core.collision.shape(e),e)
        if enemy_hits:
            bounded=e.kind==7
            blob+=struct.pack('<Idddi',int(bounded),e.counter,
                              e.counter_min if bounded else 0,
                              e.counter_max if bounded else 0,e.paragraph)
    for shape in core.collision.background:blob+=mask(shape)
    for position in positions:blob+=struct.pack('<iii',*position)
    path=ROOT/'native'/'romfs'/('player-death-scene.bin' if player_death else 'grass-revival-scene.bin' if revival else 'grass-hurt-scene.bin' if hurt else 'grass-gold-scene.bin' if gold else 'grass-death-scene.bin' if death else 'enemy-hit-scene.bin' if enemy_hits else 'movement.bin');path.write_bytes(blob)
    report={'entities':len(entities),'backgrounds':len(core.collision.background),'bindings':len(positions),
            'rules':[r['index'] for r in rules],'bytes':len(blob),'source':'original AREA 1, startup equipment from scene 0',
            'combat_rules':list(COMBAT_IDS),
            'enemy_hit_rules':[r['index'] for r in hits],
            'limitations':'Movement slice only. Static collision frames/parents, provisional scheduler, no full NPC/combat/doors/audio/scene VM.'}
    (ROOT/'analysis'/('native-player-death-data.json' if player_death else 'native-grass-revival-data.json' if revival else 'native-grass-hurt-data.json' if hurt else 'native-grass-gold-data.json' if gold else 'native-grass-death-data.json' if death else 'native-enemy-hit-data.json' if enemy_hits else 'native-movement-data.json')).write_text(json.dumps(report,indent=2),encoding='utf-8')
    print('Enemy-hit scene data:' if enemy_hits else 'Movement integration data:',len(entities),'entities,',len(positions),'bindings,',len(blob),'bytes')
    return core,entities,rules,positions

if __name__=='__main__':prepare()
