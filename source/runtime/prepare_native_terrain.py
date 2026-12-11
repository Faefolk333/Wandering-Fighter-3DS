"""Audit ALL full-scene terrain/program inventories; optionally export initial data.

Independent source-instance inventory catches scenery which renders correctly
but is absent from collision data. Does not regenerate rules/art or old releases.
Coverage is structural, never a natural-campaign completion claim.
"""
import argparse,hashlib,json,re
from PIL import Image
from stage_runner import ROOT,scenes,objects,compile_groups
from event_flags import event_inactive
from prepare_native_tutorial import initial_data

def profiles():
    result={};macros={}
    for path in (ROOT/'native/source').glob('wf_*.h'):
        macros.update(re.findall(r'^#define[ \t]+(\w+)[ \t]+(\w+)[ \t]*$',path.read_text(),re.M))
    def resolve(value):
        for _ in range(8):
            if value.isdigit():
                number=int(value)
                if number not in(256,512):raise ValueError('unsupported native profile capacity')
                return number
            value=macros[value]
        raise ValueError('cyclic native capacity macro')
    for path in (ROOT/'native/source').glob('wf_*.c'):
        text=path.read_text();index=re.search(r'#define WF_SCENE_INDEX (\d+)',text)
        if index and '#include "wf_tutorial.c"'in text:
            capacity=re.search(r'#define WF_SCENE_CAPACITY (\w+)',text)
            result[int(index[1])]=(path.stem[3:],resolve(capacity[1]if capacity else'WF_VM_LARGE_MAX_ENTITIES'))
    result[28]=('tutorial',resolve('WF_VM_LARGE_MAX_ENTITIES'))
    assert set(result)==set(range(4,29))
    return result

def run(write=False):
    reports=[];native_masks=[];native_profiles=[]
    for index,(name,capacity)in sorted(profiles().items()):
        stage,core,blob=initial_data(index,capacity);paths=compile_groups(stage['events'],core)
        initial=[];creation_records=0;disabled_initial=0
        for i in scenes[index]['instances']:
            d=objects[str(i['ObjectInfo'])];p=d['Properties'];kind=d['Header']['Type']
            if kind in(0,1):continue
            if kind not in(2,3,7)and not(kind==32 and p.get('Identifier')=='XYOJ'):raise ValueError((index,'unimplemented initial object type',kind))
            if i['InstanceFlags']['Value']&8:creation_records+=1;continue
            if p.get('ObjectFlags',{}).get('Value',0)&(1<<17):disabled_initial+=1;continue
            initial.append((i['ObjectInfo'],i['PositionX'],i['PositionY'],i['Layer']))
        if initial!=[(e.definition,e.x,e.y,e.layer)for e in core.entities]:raise ValueError((index,'initial instance omitted/reordered'))
        terrain=[];decorations=0;offset=len(native_masks)
        for i in scenes[index]['instances']:
            d=objects[str(i['ObjectInfo'])];p=d['Properties']
            if d['Header']['Type']not in(0,1):continue
            kind=p['ObstacleType']
            if kind==0:decorations+=1;continue
            if kind not in(1,2):raise ValueError((index,'unimplemented terrain type',kind))
            if i['Layer']!=0:raise ValueError((index,'collision layer requires separate policy'))
            terrain.append(dict(object=i['ObjectInfo'],x=i['PositionX'],y=i['PositionY'],obstacle=kind))
            # Independent source/Pillow oracle: do not call SpriteCollision.
            if d['Header']['Type']==0:
                if p['Shape']['ShapeType']!=2 or p['CollisionType']!=1:raise ValueError('unimplemented quick collision shape')
                w,h=p['Width'],p['Height'];h=min(h,6)if kind==2 else h
                rows=[(1<<w)-1]*h
            else:
                with Image.open(ROOT/'extracted/images'/f"{p['Image']}.png")as im:
                    im=im.convert('RGBA');w,h=im.size;h=min(h,6)if kind==2 else h
                    rows=[sum((1<<x)for x in range(w)if p['CollisionType']==1 or im.getpixel((x,y))[3]>=128)for y in range(h)]
            actual=core.collision.background[len(terrain)-1]
            if(actual.x,actual.y,actual.width,actual.height,tuple(actual.rows))!=(i['PositionX'],i['PositionY'],w,h,tuple(rows)):raise ValueError((index,'source-mask mismatch',i['ObjectInfo']))
            if not any(rows):raise ValueError((index,'empty collision surface',i['ObjectInfo']))
            value=2166136261
            for row in rows:
                for byte in row.to_bytes((w+7)//8,'little'):value=((value^byte)*16777619)&0xffffffff
            native_masks.append('{%d,%d,%d,%d,%du,%d}'%(actual.x,actual.y,w,h,value,kind))
        if len(terrain)!=len(core.collision.background):raise ValueError((index,'missing collision scenery'))
        active=[e['index']for e in stage['events']if e['index']in paths and not event_inactive(e)]
        if any(len(paths[rid])>1 for rid in active):raise ValueError((index,'unimplemented nested group gating'))
        header=(ROOT/'native/source'/f'{name}_script_data.h').read_text()
        groups=header.split('static const bool script_initial_groups[]={',1)[1].split('};',1)[0].split(',')
        if groups!=['true'if core.groups[g]else'false'for g in range(max(core.groups)+1)]:raise ValueError((index,'source group defaults missing'))
        body=header.split('static const ScriptRule full_rules[]={',1)[1].split('};',1)[0]
        compiled=list(map(int,re.findall(r'\{(\d+),',body)))
        if compiled!=active:raise ValueError((index,'active source rule omitted/duplicated/reordered'))
        definitions=header.split('static const ScriptObject script_objects[]={',1)[1].split('};',1)[0]
        ids=set(map(int,re.findall(r'\{(\d+),(?:2|3|7|32),',definitions)))
        required={e.definition for e in core.entities}
        for e in stage['events']:
            if e['index']not in active:continue
            for a in e['actions']:
                if(a['type'],a['code'])in((-5,0),(2,29),(2,30)):required.add(a['parameters'][0]['data']['ObjectInfo'])
        if required!=ids:raise ValueError((index,'missing/extraneous runtime definition',sorted(required-ids),sorted(ids-required)))
        target=ROOT/'native/romfs'/f'{name}-initial.bin'
        old=target.read_bytes();changed=old!=blob
        if write and changed:target.write_bytes(blob)
        if target.read_bytes()!=blob:raise ValueError((index,'staged initial data omits source terrain; rerun --write'))
        solid=sum(t['obstacle']==1 for t in terrain);platforms=len(terrain)-solid
        native_profiles.append('{"%s",%d,%d,%d,%d,%d,%d}'%(name,index,stage['width'],stage['height'],capacity,offset,len(terrain)))
        reports.append(dict(scene=index,name=name,solids=solid,platforms=platforms,decorations=decorations,
                            active_rules=len(active),runtime_definitions=len(ids),initial_objects=len(core.entities),
                            creation_only_records=creation_records,disabled_start_records=disabled_initial,
                            changed=changed,bytes=len(blob),sha256=hashlib.sha256(blob).hexdigest(),terrain=terrain))
        print(f'{name}: {solid} solids +{platforms} platforms; {len(active)} source rules /{len(ids)} definitions OK',flush=True)
    report=dict(profiles=reports,platforms=sum(r['platforms']for r in reports),
                solid_backdrops=sum(r['solids']for r in reports),active_rules=sum(r['active_rules']for r in reports),
                limitations='Structural source inventories and generated data, not event semantics/AI/every route/EXE/hardware parity.')
    (ROOT/'analysis/native-terrain-coverage.json').write_text(json.dumps(report,indent=2)+'\n')
    (ROOT/'native/tests/terrain_inventory_data.h').write_text('/* Generated independent original-instance/Pillow terrain oracle. */\nstatic const ExpectedTerrain terrain_expected[]={'+','.join(native_masks)+'};\nstatic const TerrainProfile terrain_profiles[]={'+','.join(native_profiles)+'};\n')
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--write',action='store_true');args=parser.parse_args();run(args.write)
