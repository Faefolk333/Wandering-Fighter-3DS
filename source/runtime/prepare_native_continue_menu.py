"""Checked scene-1 menu projection and real EXE frame handle table.

Original art/events; no guessed native restart, SD reads, fade or new package.
"""
import json
from PIL import Image
from stage_runner import ROOT,DATA,objects,metadata,load_stage,compile_groups
from prepare_preview import scenes
from compile_native_rules import postfix
from frame_handles import table,resolve

RULES=(0,)+tuple(range(2,15))+tuple(range(17,41))+(43,44,46,47,48,49)+tuple(range(51,62))+(72,)

def generate():
    stage,core=load_stage(1);paths=compile_groups(stage['events'],core)
    if (stage['width'],stage['height'])!=(320,200) or resolve(28)!=1 or resolve(4)!=3 or resolve(0)!=0:raise ValueError('menu scene mapping')
    lines=['/* Checked original scene 1 bounded menu projection. */',
           'static const int menu_handles[]={'+','.join(map(str,table()))+'};',
           'static const bool menu_groups[]={'+','.join('true' if core.groups[i] else 'false' for i in range(8))+'};']
    def expr(data,name):
        values=postfix(data);lines.append(f'static const WfExprToken {name}[]={{'+','.join('{%s,%d,%d,%.17g}'%v for v in values)+'};')
        return '{'+name+',sizeof('+name+')/sizeof('+name+'[0])}'
    rules=[]
    for index in RULES:
        e=stage['events'][index]
        if e['flags']&(1<<14) or len(paths[index])>1:raise ValueError('menu scheduling shape')
        cs=[];acts=[]
        for n,c in enumerate(e['conditions']):
            t,code=c['type'],c['code'];params=c['parameters'];alt=0;comparison=0
            if c['otherFlags']&1:raise ValueError('negated menu condition')
            if (t,code) in ((-3,-1),(-1,-6),(-1,-7)):data={'Value':0}
            elif t==-4 and code in (-1,-3):data={'Value':params[0]['data']['Timer']}
            elif (t,code)==(-4,-4):data={'Value':params[0]['data']['Delay']}
            elif (t,code)==(-6,-1):data=params[0]['data']
            elif t==32 and code in (-85,-98):
                if postfix(params[0]['data'])!=[('WF_E_NUMBER',0,0,1)]:raise ValueError('menu player')
                data=params[1]['data']
            elif (t,code)==(2,-27):alt=params[0]['data']['Value'];comparison=params[1]['data']['Comparison'];data=params[1]['data']
            elif (t,code)==(7,-81):comparison=params[0]['data']['Comparison'];data=params[0]['data']
            else:raise ValueError(('unsupported menu condition',t,code))
            cs.append('{%d,%d,%d,%d,%d,%s}'%(t,code,c['objectId'],alt,comparison,expr(data,f'me{index}_c{n}')))
        for n,a in enumerate(e['actions']):
            t,code=a['type'],a['code'];params=a['parameters'];alt=0;string='NULL';data={'Value':0}
            if (t,code) in ((2,31),(2,32),(2,33)):alt=params[0]['data']['Value'];data=params[1]['data']
            elif t==7 and code in (80,81,82) or (t,code)==(2,17):data=params[0]['data']
            elif (t,code)==(-2,0):
                sample=params[0]['data'];data={'Value':sample['Handle']};alt=sample['SampleFlags']['Value']
                if alt not in (0,1):raise ValueError('menu sample flags')
            elif t==-1 and code in (6,7):data={'Value':params[0]['data']['ID']}
            elif (t,code)==(-3,2):
                if params[0]['code']!=26:raise ValueError('menu frame expression')
                data=params[0]['data'];resolve(data['Value'])
            elif (t,code) in ((32,24),(2,24),(-3,4)):pass
            elif t==33 and code in (80,81,86):
                ts=params[0]['data']['Expressions']
                if len(ts)!=1 or (ts[0]['ObjectType'],ts[0]['Num'])!=(-1,3):raise ValueError('menu INI string')
                string=json.dumps(ts[0]['Expression']['Value'])
            else:raise ValueError(('unsupported menu action',t,code))
            if t in (2,7) and code in (31,80):
                ts=data.get('Expressions',[])
                if len(ts)==1 and (ts[0]['ObjectType'],ts[0]['Num'],ts[0]['ObjectInfo'])==(33,80,2):
                    # Dedicated read action, checked single INI expression.
                    code=180 if t==7 else 131;data={'Value':0}
            acts.append('{%d,%d,%d,%d,%s,%s}'%(t,code,a['objectId'],alt,expr(data,f'me{index}_a{n}'),string))
        lines.extend([f'static const MenuCondition mc{index}[]={{'+','.join(cs)+'};',f'static const MenuAction ma{index}[]={{'+','.join(acts)+'};'])
        rules.append('{%d,%d,mc%d,%d,ma%d,%d}'%(index,paths[index][0] if paths[index] else -1,index,len(cs),index,len(acts)))
    lines.append('static const MenuRule menu_rules[]={'+','.join(rules)+'};')
    entities=[];global_ids=[]
    for e in core.entities:
        if e.kind not in (2,3,7,32):raise ValueError('menu fixture type')
        if objects[str(e.definition)]['Header']['ObjectFlags']['Value']&4:global_ids.append(e.definition)
        entities.append('{.object=%d,.alive=true,.x=%.17g,.y=%.17g,.values={%s},.animation=%d,.counter=%.17g,.counter_min=%.17g,.counter_max=%.17g,.counter_bounded=%s,.paragraph=%d}'%(e.definition,e.x,e.y,','.join(map(str,e.values)),e.animation,e.counter,e.counter_min if e.kind==7 else 0,e.counter_max if e.kind==7 else 0,'true' if e.kind==7 else 'false',e.paragraph))
    if len(entities)>64:raise ValueError('menu capacity')
    lines.extend(['static const WfVmEntity menu_entities[]={'+','.join(entities)+'};','static const int menu_global_ids[]={'+','.join(map(str,global_ids))+'};'])
    blob=bytearray();sprites=[]
    digits=objects['36']['Properties']['ObjectCounter']
    if digits['DisplayType']!=1 or any(digits[k] for k in ('IntDigitPadding','FloatWholePadding','FloatDecimalPadding','FloatPadding')):raise ValueError('continue digits')
    handles=list(digits['Frames'][:10])+[2213,2212,514,1731]
    backdrops=[]
    for instance in scenes[1]['instances']:
        definition=objects[str(instance['ObjectInfo'])]
        if definition['Header']['Type']!=1:continue
        p=definition['Properties'];h=p['Image'];m=metadata[h];x=instance['PositionX'];y=instance['PositionY']
        if x>=320 or y>=200 or x+m['Width']<=0 or y+m['Height']<=0:continue
        if definition['Header']['InkEffect']!=0 or instance['Layer']!=0:raise ValueError('menu backdrop rendering')
        if h not in handles:handles.append(h)
        backdrops.append('{%d,%d,%d}'%(h,x,y))
    if not backdrops:raise ValueError('missing original menu scenery')
    for h in handles:
        m=metadata[h]
        with Image.open(DATA/'images'/f'{h}.png') as source:im=source.convert('RGBA')
        sprites.append('{%d,%d,%d,%d,%d,%d,0}'%(h,im.width,im.height,m['HotspotX'],m['HotspotY'],len(blob)));blob+=im.tobytes()
    # 37 is the two full-size choices; 43 covers it for the first second.
    for oid in (35,37,43):
        animations=objects[str(oid)]['Properties']['ObjectAnimations']['Animations']
        for key,bank in animations.items():
            d=bank['Directions']
            if len(d)!=1 or d[0]['Index'] or d[0]['MaximumSpeed']!=50 or len(d[0]['Frames'])!=1 or d[0]['Frames'][0] not in handles:raise ValueError('menu visible animation')
    lines.extend(['static const WfGrassSprite menu_sprites[]={'+','.join(sprites)+'};','static const WfMenuBackdrop menu_backdrops[]={'+','.join(backdrops)+'};','static const int menu_digits[]={'+','.join(map(str,digits['Frames'][:10]))+'};','#define MENU_BYTES %d'%len(blob)])
    (ROOT/'native/source/continue_menu_data.h').write_text('\n'.join(lines)+'\n')
    (ROOT/'native/romfs/continue-menu.rgba').write_bytes(blob)
    report={'scene':1,'raw_handle':28,'entities':len(entities),'rules':list(RULES),'backdrops':len(backdrops),'rgba_bytes':len(blob),'limitations':'Bounded menu event projection, memory-only checkpoint reads. No SD persistence, full HUD rendering, fade, intro/map loaders or console package.'}
    (ROOT/'analysis/native-continue-menu-data.json').write_text(json.dumps(report,indent=2))
    print('Checked original continue menu:',len(entities),'entities,',len(RULES),'rules,',len(blob),'RGBA bytes; actual handle28 -> scene1; no package')

if __name__=='__main__':generate()
