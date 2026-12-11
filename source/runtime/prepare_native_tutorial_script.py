"""Original tutorial projections plus opt-in1562-rule source-model execution."""
from pathlib import Path
from PIL import Image
from stage_runner import ROOT,DATA,objects,metadata,load_stage,make_entity,compile_groups,audio_catalog
from compile_native_rules import postfix
import random
RULES=(1,18,21,22,1166,*range(1198,1253),*range(1255,1262),*range(1270,1274),1292,1595,1597)
GAMEPLAY_RULES=tuple(sorted(set(RULES)|set(range(23,937))|set(range(1262,1268))|set(range(1274,1282))))
# Explicit acquisition/lifetime and post-animation command-reset boundary.
# Combat, random gold rewards, launches, camera and enemy AI remain outside it.
INTERACTION_RULES=tuple(sorted(set(GAMEPLAY_RULES)|set(range(939,1045))|
    set(range(1045,1076))|{1098,1099,1106,1107,1112,1113,1127,1128,1131}|
    set(range(1136,1170))|{1190}|set(range(1510,1535))|set(range(1562,1575))))
VIEW_RULES=tuple(sorted(set(INTERACTION_RULES)|{1096,1097,1189,1191,1192,1193}|set(range(1492,1508))))
COMBAT_RULES=tuple(sorted(set(VIEW_RULES)|set(range(2,16))|set(range(1076,1096))|
    {1100,1101,1102,1103,1104,1105,1108,1109,1110,1111}|set(range(1114,1127))|
    {1129,1130,1132,1133,1134,1135}|set(range(1170,1189))|{1194,1195}|
    set(range(1284,1306))|set(range(1537,1560))|set(range(1579,1583))|
    set(range(1585,1589))|{1591,1593,1594,1596}))
FULL_RULES=tuple(sorted(set(COMBAT_RULES)|set(range(1308,1314))|set(range(1316,1490))))

def script_postfix(data):
    """Local extension for source sprite-top expression; generic VM unchanged."""
    if not any((t['ObjectType'],t['Num'])in((2,9),(-1,1))for t in data.get('Expressions',[])):return postfix(data)
    tokens=data['Expressions'];position=0;precedence={2:1,4:1,6:2,8:2};names={2:'WF_E_ADD',4:'WF_E_SUB',6:'WF_E_MUL',8:'WF_E_DIV'}
    def atom():
        nonlocal position
        token=tokens[position];position+=1;kind,code=token['ObjectType'],token['Num']
        if (kind,code)==(-1,0):return [('WF_E_NUMBER',0,0,token['Expression']['Value'])]
        if kind==-1 and code in(-1,1):
            result=parse(0)
            if (tokens[position]['ObjectType'],tokens[position]['Num'])!=(-1,-2):raise ValueError('tutorial expression parentheses')
            position+=1;return result+([('101',0,0,0)]if code==1 else[])
        if kind==2 and code in(1,9,11,16):return [({1:'WF_E_Y',9:'100',11:'WF_E_X',16:'WF_E_ALT'}[code],token['ObjectInfo'],token['Expression']['Value']if code==16 else 0,0)]
        if(kind,code)==(7,80):return [('WF_E_COUNTER',token['ObjectInfo'],0,0)]
        raise ValueError(('tutorial expression',kind,code))
    def parse(minimum):
        nonlocal position
        result=atom()
        while position<len(tokens)and tokens[position]['ObjectType']==0 and tokens[position]['Num']in precedence and precedence[tokens[position]['Num']]>=minimum:
            code=tokens[position]['Num'];position+=1;result+=parse(precedence[code]+1);result.append((names[code],0,0,0))
        return result
    result=parse(0)
    if position!=len(tokens):raise ValueError('tutorial expression tail')
    return result

def generate(scene_index=28,output_name='tutorial',full_rules=None,capacity=256):
    stage,core=load_stage(scene_index);paths=compile_groups(stage['events'],core)
    selected_rules=FULL_RULES if full_rules is None else tuple(full_rules)
    if capacity not in(256,512)or not selected_rules or max(selected_rules)>=2304 or min(selected_rules)<0 or max(core.groups)>=64 or len(core.entities)>capacity:
        raise ValueError('bounded scene event/group/population capacity')
    lines=['/* Generated opt-in tutorial source models; not EXE/hardware/game parity. */','#include "wf_shared_masks.h"'];rules=[];registry=[];sprites=[];seen=set()
    ids={e.definition for e in core.entities}
    for rid in selected_rules:
        for a in stage['events'][rid]['actions']:
            if (a['type'],a['code'])in((-5,0),(2,29),(2,30)):ids.add(a['parameters'][0]['data']['ObjectInfo'])
    def image(handle):
        if handle in seen:return
        seen.add(handle)
        with Image.open(DATA/'images'/f'{handle}.png')as im:
            w,h=im.size
        stride=(w+7)//8
        name=f'ts_image{handle}'
        m=metadata[handle];sprites.append('{%d,%d,%d,%d,%d,%d,%d,%s_mask,%s_box,%d}'%(handle,w,h,m['HotspotX'],m['HotspotY'],m['ActionPointX'],m['ActionPointY'],name,name,stride))
    for oid in sorted(ids):
        e=make_entity(oid);p=objects[str(oid)]['Properties'];bank=[];name=f'ts_object{oid}'
        movement='{.moving=true}'
        if e.movement_type not in(0,4,5):raise ValueError('tutorial movement type')
        if e.movement_type==4:
            if e.movement_data.get('Decelerate',0):raise ValueError('tutorial ball deceleration')
            movement='{.type=4,.direction=%d,.speed=%d,.max_speed=%d,.stopped_speed=%d,.moving=%s}'%(e.direction,e.speed,e.max_speed,e.stopped_speed,'true'if e.moving else'false')
        elif e.movement_type==5:
            nodes=[];data=e.movement_data
            for n in data['PathNodes']:
                if n['Pause']:raise ValueError('tutorial path pause')
                nodes.append('{'+','.join(str(n[k])for k in('Speed','Direction','Dx','Dy','Cos','Sin','Length'))+'}')
            if not nodes:raise ValueError('tutorial empty path')
            lines.append(f'static const WfPathNode {name}_nodes[]={{'+','.join(nodes)+'};')
            movement='{.type=5,.node=-1,.path_direction=1,.nodes=%s_nodes,.node_count=%d,.moving=%s,.loop=%s,.reverse=%s,.reposition=%s}'%(name,len(nodes),*('true'if v else'false'for v in(e.moving,data['Loop'],data['Reverse'],data['Reposition'])))
        for key,a in p.get('ObjectAnimations',{}).get('Animations',{}).items():
            directions=[]
            for d in a['Directions']:
                if not d['Frames']:continue
                if not 0<=d['RepeatFrame']<len(d['Frames']):raise ValueError('tutorial animation repeat')
                dn=f'{name}_{key}_{d["Index"]}'
                for im in d['Frames']:image(im)
                lines.append(f'static const int {dn}_images[]={{'+','.join(map(str,d['Frames']))+'};')
                directions.append('{%d,%d,%d,%d,%s_images,%d}'%(d['Index'],d['MaximumSpeed'],d['Repeat'],d['RepeatFrame'],dn,len(d['Frames'])))
            bn=f'{name}_{key}';lines.append(f'static const WfAnimationDirection {bn}_dirs[]={{'+','.join(directions)+'};')
            bank.append('{%d,%s_dirs,%d}'%(int(key),bn,len(directions)))
        if bank:lines.append(f'static const WfAnimation {name}_bank[]={{'+','.join(bank)+'};')
        prototype='{.object=%d,.alive=true,.animation=%d,.counter=%.17g,.counter_min=%.17g,.counter_max=%.17g,.counter_bounded=%s,.values={%s},.qualifiers={%s},.qualifier_count=%d}'%(
            oid,e.animation,e.counter,e.counter_min if e.kind==7 else 0,e.counter_max if e.kind==7 else 0,'true'if e.kind==7 else 'false',','.join(map(str,e.values)),','.join(map(str,e.qualifiers))or'0',len(e.qualifiers))
        registry.append('{%d,%d,%s,%d,%d,%s,%s,%d,%s,%s,%s}'%(oid,e.kind,'true'if e.visible else'false',e.direction,len(p.get('ObjectParagraphs',{}).get('Paragraphs',[])),'true'if p.get('NewObjectFlags',{}).get('Value',0)&4 else'false',name+'_bank'if bank else'NULL',len(bank),prototype,movement,'true'if p.get('ObjectFlags',{}).get('Value',0)&2048 else'false'))
    def expr(data,name):
        values=script_postfix(data)
        if not 1<=len(values)<=32:raise ValueError('tutorial expression capacity')
        lines.append(f'static const WfExprToken {name}[]={{'+','.join('{%s,%d,%d,%.17g}'%v for v in values)+'};')
        return '{'+name+','+str(len(values))+'}'
    for rid in selected_rules:
        e=stage['events'][rid];conditions=[];actions=[]
        if len(paths[rid])>1 or e['flags']&16384:raise ValueError('tutorial group/flags')
        for index,i in enumerate(e['conditions']):
            t,k=i['type'],i['code'];p=i['parameters'];alt=comparison=0;extra=[0]*4;v={'Value':0}
            if (t,k)in ((-3,-1),(-1,-6),(-1,-7),(-1,-1)):pass
            elif t==-4 and k in (-1,-2,-3):v={'Value':p[0]['data']['Timer']}
            elif (t,k)==(-4,-4):v={'Value':p[0]['data']['Delay']}
            elif (t,k)==(2,-27):alt=p[0]['data']['Value'];v=p[1]['data'];comparison=v['Comparison']
            elif (t,k)==(7,-81):v=p[0]['data'];comparison=v['Comparison']
            elif t in (2,7) and k in (-16,-17,-22,-15):v=p[0]['data'];comparison=v['Comparison']
            elif (t,k)==(2,-21):pass
            elif (t,k)==(2,-14):alt=p[0]['data']['ObjectInfo']
            elif (t,k)==(2,-4):alt=p[0]['data']['ObjectInfo']
            elif (t,k)==(2,-23):pass
            elif (t,k)==(2,-13):pass
            elif (t,k)==(2,-1):v=p[0]['data'];comparison=v['Comparison']
            elif (t,k)in((2,-2),(2,-3)):v=p[0]['data']
            elif (t,k)==(2,-32):v=p[0]['data'];comparison=v['Comparison']
            elif(t,k)==(2,-34):pass
            elif(t,k)==(2,-8):v=p[0]['data'];extra[0]=int(p[0]['code']!=22)
            elif (t,k)==(2,-30):extra=[p[0]['data'][key]for key in ('X1','Y1','X2','Y2')];v=p[1]['data'];comparison=v['Comparison']
            elif t==-6 and k in(-1,-2):v=p[0]['data']
            elif t==32 and k in(-85,-87,-98):
                if postfix(p[0]['data'])!=[('WF_E_NUMBER',0,0,1)]:raise ValueError('tutorial input player')
                v=p[1]['data']
            elif (t,k)==(-1,-8):alt=p[0]['data']['Value'];v=p[1]['data'];comparison=v['Comparison']
            elif t==-2 and k in(-1,-2):v={'Value':p[0]['data']['Handle']}
            else:raise ValueError(('tutorial condition',t,k))
            if i['otherFlags']&1 and (t,k)not in((2,-4),(2,-23),(2,-27),(2,-1),(2,-2),(2,-3),(2,-32),(-6,-1),(-6,-2),(32,-98)):raise ValueError('tutorial unsupported negation')
            conditions.append('{%d,%d,%d,%d,%d,%s,%s,{%s}}'%(t,k,i['objectId'],alt,comparison,'true'if i['otherFlags']&1 else'false',expr(v,f'tc{rid}_{index}'),','.join(map(str,extra))))
        for index,i in enumerate(e['actions']):
            t,k=i['type'],i['code'];p=i['parameters'];alt=0;extra=[0]*4;v={'Value':0}
            if t==2 and k in(31,32,33):alt=p[0]['data']['Value'];v=p[1]['data']
            elif t==2 and k in(2,3,6,23):
                v=p[0]['data']
                if k==23 and p[0]['code']!=22:
                    value=v['Value']
                    if not -(1<<31)<=value<=0xffffffff or not(value&0xffffffff):raise ValueError('scene direction mask')
                    mask=value&0xffffffff;extra[0]=mask if mask<(1<<31)else mask-(1<<32);v={'Value':(mask&-mask).bit_length()-1}
            elif (t,k)==(2,28):v={'Value':p[0]['data']['Timer']}
            elif (t,k)in((2,1),(2,14),(-3,7)):
                d=p[0]['data']
                if d['PositionFlags']['Value']not in(8,10)or d['Direction']or d['Layer']or d['Slope']or d['Angle']:raise ValueError('tutorial position flags')
                extra=[d['ObjectInfoParent'],d['X'],d['Y'],d['PositionFlags']['Value']]
            elif t==-3 and k in (8,9):v=p[0]['data']
            elif t==7 and k in (80,81,82)or(t,k)in((2,17),(3,84)):v=p[0]['data']
            elif (t,k)in((-1,6),(-1,7)):v={'Value':p[0]['data']['ID']}
            elif (t,k)==(-3,2):v=p[0]['data']
            elif (t,k)==(-2,0):v={'Value':p[0]['data']['Handle']};alt=p[0]['data']['SampleFlags']['Value']
            elif (t,k)==(-2,5):
                if postfix(p[1]['data'])!=[('WF_E_NUMBER',0,0,0)]:raise ValueError('tutorial music repeat')
                v={'Value':p[0]['data']['Handle']}
            elif(t,k)==(-2,2):v={'Value':p[0]['data']['Handle']}
            elif(t,k)in((-2,1),(-2,3)):pass
            elif(t,k)==(2,29):
                d=p[0]['data']
                if d['ShootFlags']['Value']!=2 or any(d[key]for key in('X','Y','Slope','Angle','Layer'))or d['ObjectInfoParent']!=i['objectId']:raise ValueError('tutorial shot flags')
                alt=d['ObjectInfo'];extra=[d['Direction'],d['ShootSpeed'],0,0]
            elif(t,k)==(2,30):
                d=p[0]['data'];target=p[1]['data']
                if d['ShootFlags']['Value']!=6 or any(d[key]for key in('X','Y','Slope','Angle','Layer'))or d['ObjectInfoParent']!=i['objectId']:raise ValueError('scene aimed shot flags')
                if target['PositionFlags']['Value']!=8 or any(target[key]for key in('Direction','Layer','Slope','Angle')):raise ValueError('scene aimed target flags')
                alt=d['ObjectInfo'];extra=[d['ShootSpeed'],target['ObjectInfoParent'],target['X'],target['Y']]
            elif(t,k)==(-6,0):pass
            elif(t,k)==(2,38):
                d=p[0]['data'];extra=[d['Value1'],d['Value2'],0,0]
                if extra[0]not in(0,1):raise ValueError('scene unsupported dynamic ink')
            elif (t,k)==(-5,0):
                d=p[0]['data']
                if d['CreateFlags']['Value']not in(8,10) or d['Direction']or d['Layer']or d['Slope']or d['Angle']:raise ValueError('tutorial creation flags')
                alt=d['ObjectInfo'];extra=[d['ObjectInfoParent'],d['X'],d['Y'],d['CreateFlags']['Value']]
            elif (t,k)in ((2,4),(2,5),(2,15),(2,16),(2,26),(2,27),(2,24),(2,81),(2,82),(3,26),(3,27),(7,26),(7,27),(7,24),(32,24),(-3,4),(-3,6)):pass
            else:raise ValueError(('tutorial action',t,k))
            actions.append('{%d,%d,%d,%d,%s,{%s}}'%(t,k,i['objectId'],alt,expr(v,f'ta{rid}_{index}'),','.join(map(str,extra))))
        cn=f't_conditions{rid}';an=f't_actions{rid}';lines.append(f'static const ScriptCondition {cn}[]={{'+','.join(conditions)+'};');lines.append(f'static const ScriptAction {an}[]={{'+','.join(actions)+'};')
        rules.append((rid,'{%d,%d,%s,%d,%s,%d}'%(rid,paths[rid][0]if paths[rid]else-1,cn,len(conditions),an,len(actions))))
    lines += ['static const ScriptObject script_objects[]={'+','.join(registry)+'};',
              'static const ScriptSprite script_sprites[]={'+','.join(sprites)+'};',
              'static const ScriptRule script_rules[]={'+','.join(row for rid,row in rules if rid in RULES)+'};',
              'static const ScriptRule gameplay_rules[]={'+','.join(row for rid,row in rules if rid in GAMEPLAY_RULES)+'};',
              'static const ScriptRule interaction_rules[]={'+','.join(row for rid,row in rules if rid in INTERACTION_RULES)+'};',
              'static const ScriptRule view_rules[]={'+','.join(row for rid,row in rules if rid in VIEW_RULES)+'};',
              'static const ScriptRule combat_rules[]={'+','.join(row for rid,row in rules if rid in COMBAT_RULES)+'};',
              'static const ScriptRule full_rules[]={'+','.join(row for rid,row in rules)+'};',
              'static const uint32_t tutorial_rng_seed[]={'+','.join(map(str,random.Random(0).getstate()[1][:-1]))+'};',
              'static const int script_contact_rules[]={'+','.join(str(rid)for rid in RULES if any((c['type'],c['code'])==(2,-14)for c in stage['events'][rid]['conditions']))+'};',
              'static const int script_initial_objects[]={'+','.join(str(e.definition)for e in core.entities)+'};',
              'static const bool script_initial_groups[]={'+','.join('true'if core.groups[g]else'false'for g in range(max(core.groups)+1))+'};']
    durations=[]
    for key,item in sorted(audio_catalog().items()):
        if not key.startswith('sound-'):continue
        numerator,denominator=item['duration_ms_numerator'],item['duration_ms_denominator']
        if numerator<=0 or denominator<=0:raise ValueError('tutorial sound duration')
        durations.append('{%d,%d}'%(int(key.split('-')[1]),(numerator+denominator-1)//denominator))
    lines.append('static const ScriptSound tutorial_sounds[]={'+','.join(durations)+'};')
    music=[]
    for key,item in sorted(audio_catalog().items()):
        if key.startswith('music-'):
            n,d=item['duration_ms_numerator'],item['duration_ms_denominator']
            if n<=0 or d<=0:raise ValueError('scene music duration')
            music.append('{%d,%d}'%(int(key.split('-')[1]),(n+d-1)//d))
    lines.append('static const ScriptSound script_music[]={'+','.join(music)+'};')
    import os
    text='\n'.join(lines)+'\n'
    if os.environ.get('WF_GENERATE_LOCAL_TABLES')=='1':
        # Fresh personal builds have no previously generated profiles/banks.
        # Emit all local programs first, then share the complete union once.
        (ROOT/f'native/source/{output_name}_script_data.h').write_text(text)
    else:
        from prepare_native_shared_expressions import transform
        from prepare_native_shared_rules import generate as shared_rules
        text,expressions=transform(text)
        shared_rules(migrate=True,overrides={ROOT/f'native/source/{output_name}_script_data.h':text},expr_additions=expressions)
        from prepare_native_shared_masks import generate as shared_masks
        shared_masks()
    print(scene_index,len(selected_rules),'full source-model rules;',len(registry),'definitions,',len(sprites),'image banks; no package/game parity claim')

if __name__=='__main__':generate()
