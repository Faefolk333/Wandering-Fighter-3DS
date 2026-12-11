"""Strict original frontend/options/new-game and full between-stage projection."""
import json
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from local_fonts import load_font
from stage_runner import ROOT,DATA,load_stage,compile_groups,objects,metadata,scenes,make_entity
from compile_native_rules import postfix
from frame_handles import resolve
from event_flags import event_inactive
RULES={0:(0,1,2,13,14),32:(0,1,2,3,14),33:(1,2,3,4,5,7,18),
       35:tuple(range(10))+tuple(range(11,20))+(21,32),
       29:(0,1,2)+tuple(range(4,17))+tuple(range(18,25))+(35,),
       30:tuple(range(4))+tuple(range(5,22))+tuple(range(24,190))+(192,193)+tuple(range(195,199))+(200,201)+tuple(range(203,214))+(224,225),
       34:tuple(range(7))+(17,18)}
_between_stage,_between_core=load_stage(2)
_between_paths=compile_groups(_between_stage['events'],_between_core)
RULES[2]=tuple(e['index'] for e in _between_stage['events'] if e['index'] in _between_paths and not event_inactive(e))
if len(RULES[2])!=79:raise ValueError('between-stage source structure')
_ending_stage,_ending_core=load_stage(31)
_ending_paths=compile_groups(_ending_stage['events'],_ending_core)
RULES[31]=tuple(e['index']for e in _ending_stage['events']if e['index']in _ending_paths and not event_inactive(e))
if(len(_ending_core.entities),len(RULES[31]),max(_ending_core.groups)+1)!= (13,39,7):raise ValueError('ending source structure')

def generate():
    lines=['/* Checked original frontend/options/new-game/ending. Generated; no package. */'];rules=[];templates=[];initials=[];groups=[];visual=[];backdrops=[];sprites=[];motions=[];counters=[];rgba=bytearray();seen=set()
    def template(e,scene,creatable=False):
        row='{%d,{.object=%d,.alive=true,.x=%.17g,.y=%.17g,.animation=%d,.counter=%.17g,.counter_min=%.17g,.counter_max=%.17g,.counter_bounded=%s,.paragraph=%d'%(scene,e.definition,e.x,e.y,e.animation,e.counter,e.counter_min if e.kind==7 else 0,e.counter_max if e.kind==7 else 0,'true'if e.kind==7 else'false',e.paragraph)
        if e.qualifiers:row+=',.qualifiers={'+','.join(map(str,e.qualifiers))+'},.qualifier_count=%d'%len(e.qualifiers)
        local=bool(objects[str(e.definition)]['Properties'].get('ObjectFlags',{}).get('Value',0)&2048)
        return row+'},%s,%d,%s,%s}'%('true'if e.visible or e.kind==32 else'false',e.direction,'true'if creatable else'false','true'if local else'false')
    def expr(data,name):
        raw=data.get('Expressions',[])
        if len(raw)==1 and (raw[0]['ObjectType'],raw[0]['Num'])==(-1,24):tokens=[('FRONT_E_GLOBAL',0,raw[0]['Expression']['Value'],0)]
        elif len(raw)==1 and (raw[0]['ObjectType'],raw[0]['Num'])==(33,80):
            if raw[0]['ObjectInfo'] not in (1091,54):raise ValueError('frontend INI identity')
            tokens=[('FRONT_E_INI',raw[0]['ObjectInfo'],0,0)]
        else:tokens=postfix(data)
        if not tokens or any(t[0] not in ('WF_E_NUMBER','WF_E_ALT','WF_E_COUNTER','FRONT_E_GLOBAL','FRONT_E_INI','WF_E_ADD','WF_E_SUB','WF_E_MUL','WF_E_DIV') for t in tokens):raise ValueError('frontend expression')
        lines.append(f'static const WfExprToken {name}[]={{'+','.join('{%s,%d,%d,%.17g}'%t for t in tokens)+'};')
        return '{'+name+',sizeof('+name+')/sizeof('+name+'[0])}'
    def string(data):
        t=data['Expressions']
        if len(t)!=1 or (t[0]['ObjectType'],t[0]['Num'])!=(-1,3):raise ValueError('frontend string')
        return json.dumps(t[0]['Expression']['Value'])
    def image(handle,im=None):
        if handle in seen:return
        seen.add(handle)
        if im is None:
            im=Image.open(DATA/'images'/f'{handle}.png').convert('RGBA');m=metadata[handle];hx,hy=m['HotspotX'],m['HotspotY']
        else:hx=hy=0
        offset=len(rgba);rgba.extend(im.tobytes());sprites.append('{%d,%d,%d,%d,%d,%d,0}'%(handle,*im.size,hx,hy,offset))
    fonts={f['Handle']:f for f in json.loads((DATA/'fonts.json').read_text())}
    headers={h['index']:h for h in json.loads((DATA/'frame-headers.json').read_text())}
    for scene,ids in RULES.items():
        s,c=load_stage(scene);paths=compile_groups(s['events'],c)
        if len(c.entities)>64 or any(not 0<=index<256 for index in ids):raise ValueError('frontend bounded capacity')
        if headers[scene]['background']!=[0,0,0] or headers[scene]['flags']!=0:raise ValueError('frontend background/persistence flags')
        if (s['width'],s['height'])!=((320,800)if scene==31 else(320,200))or max(c.groups,default=0)>=16:raise ValueError('frontend viewport/group bounds')
        gs=[c.groups.get(n,True) for n in range(16)];groups.append('{%d,%d,%d,%d,{%s}}'%(scene,s['width'],s['height'],len(c.entities),','.join('true' if v else 'false' for v in gs)))
        for index in ids:
            e=s['events'][index];cs=[];acts=[]
            if len(paths[index])>1 or any(not 0<=g<16 for g in paths[index]) or e['flags']&16384:raise ValueError('frontend scheduling')
            for n,a in enumerate(e['conditions']):
                t,k=a['type'],a['code'];p=a['parameters'];alt=op=0;v={'Value':0}
                if a['otherFlags']&1:raise ValueError('frontend negation')
                if (t,k) in ((-3,-1),(-1,-7),(-1,-1),(2,-21)):pass
                elif t==-4 and k in (-1,-3):v={'Value':p[0]['data']['Timer']}
                elif (t,k)==(-4,-4):v={'Value':p[0]['data']['Delay']}
                elif (t,k)==(-2,-2):v={'Value':p[0]['data']['Handle']}
                elif (t,k)==(-6,-1):v=p[0]['data']
                elif (t,k)==(-1,-8):alt=p[0]['data']['Value'];op=p[1]['data']['Comparison'];v=p[1]['data']
                elif (t,k)==(2,-15):op=p[0]['data']['Comparison'];v=p[0]['data']
                elif (t,k)==(2,-27):alt=p[0]['data']['Value'];op=p[1]['data']['Comparison'];v=p[1]['data']
                elif (t,k)==(7,-81):op=p[0]['data']['Comparison'];v=p[0]['data']
                elif t==32 and k in (-85,-98):
                    if postfix(p[0]['data'])!=[('WF_E_NUMBER',0,0,1)]:raise ValueError('frontend player')
                    v=p[1]['data']
                else:raise ValueError(('frontend condition',t,k))
                cs.append('{%d,%d,%d,%d,%d,%s}'%(t,k,a['objectId'],alt,op,expr(v,f'fc{scene}_{index}_{n}')))
            for n,a in enumerate(e['actions']):
                t,k=a['type'],a['code'];p=a['parameters'];alt=pos_y=0;name='NULL';v={'Value':0}
                if (t,k) in ((2,31),(2,32),(2,33),(-1,3)):alt=p[0]['data']['Value'];v=p[1]['data']
                elif t==7 and k in (80,81,82) or (t,k) in ((2,17),(3,84)):v=p[0]['data']
                elif (t,k)in((2,1),(-3,7),(-5,0)):
                    position=p[0]['data']
                    flags='CreateFlags'if t==-5 else'PositionFlags'
                    if position[flags]['Value']!=8 or position['Layer'] or position['Direction'] or position['Slope'] or position['Angle']:raise ValueError('frontend position flags')
                    alt=position['ObjectInfoParent'];pos_y=position['Y'];v={'Value':position['X']}
                    if t==-5:name=str(position['ObjectInfo']) # Separate target identity, not its parent.
                elif (t,k)==(2,23):
                    mask=p[0]['data']['Value']
                    if mask<=0 or mask&(mask-1):raise ValueError('frontend single direction')
                    v={'Value':mask.bit_length()-1}
                elif t==-1 and k in (6,7):v={'Value':p[0]['data']['ID']}
                elif t==-2 and k in (0,5):
                    v={'Value':p[0]['data']['Handle']};alt=p[0]['data']['SampleFlags']['Value']
                    if alt not in (0,1):raise ValueError('frontend sample flags')
                    if k==5 and postfix(p[1]['data'])!=[('WF_E_NUMBER',0,0,0)]:raise ValueError('frontend music loop')
                elif (t,k)==(-3,2):
                    if p[0]['code']!=26:raise ValueError('frontend destination')
                    v=p[0]['data'];resolve(v['Value'])
                elif t==33 and k in (80,81,86):name=string(p[0]['data'])
                elif (t,k)==(33,87):name=string(p[0]['data']);v=p[1]['data']
                elif (t,k) in ((-6,0),(-3,4),(-2,3),(2,4),(2,5),(2,24),(2,26),(2,27),(2,81),(3,26),(3,27),(7,24),(7,26),(7,27),(32,24)):pass
                else:raise ValueError(('frontend action',t,k))
                created=int(name)if t==-5 else-1
                acts.append('{%d,%d,%d,%d,%s,%s,%d,%d}'%(t,k,a['objectId'],alt,expr(v,f'fa{scene}_{index}_{n}'),'NULL'if t==-5 else name,pos_y,created))
            lines.extend([f'static const FrontCondition fc{scene}_{index}[]={{'+','.join(cs)+'};',f'static const FrontAction fa{scene}_{index}[]={{'+','.join(acts)+'};'])
            rules.append('{%d,%d,%d,fc%d_%d,%d,fa%d_%d,%d}'%(scene,index,paths[index][0] if paths[index] else -1,scene,index,len(cs),scene,index,len(acts)))
        created_ids={a['parameters'][0]['data']['ObjectInfo']for index in ids for a in s['events'][index]['actions']if(a['type'],a['code'])==(-5,0)}
        initials.extend(template(e,scene)for e in c.entities)
        for oid in sorted({e.definition for e in c.entities}|created_ids):
            e=make_entity(oid)
            if oid in created_ids and(e.movement_type or scene!=31):raise ValueError('frontend creation profile/movement')
            d=objects[str(e.definition)];p=d['Properties']
            if (d['Header']['InkEffect'],d['Header']['InkEffectParam'])!=(0,0):raise ValueError('frontend ink effect')
            if any(e.values) or len(e.qualifiers)>8 or not e.visible and e.kind!=32:raise ValueError('frontend entity defaults')
            templates.append(template(e,scene,e.definition in created_ids))
            if e.kind==2:
                name=f'fv{scene}_{e.definition}';banks=[];default=None
                for key,bank in p['ObjectAnimations']['Animations'].items():
                    directions=[]
                    for dr in bank['Directions']:
                        if dr['MinimumSpeed']!=dr['MaximumSpeed'] or not dr['Frames'] or not 0<=dr['RepeatFrame']<len(dr['Frames']):raise ValueError('frontend animation shape')
                        dn=f'{name}_{key}_{dr["Index"]}'
                        for im in dr['Frames']:image(im)
                        if default is None:default=dr['Frames'][0]
                        lines.append(f'static const int {dn}_frames[]={{'+','.join(map(str,dr['Frames']))+'};')
                        directions.append('{%d,%d,%d,%d,%s_frames,%d}'%(dr['Index'],dr['MaximumSpeed'],dr['Repeat'],dr['RepeatFrame'],dn,len(dr['Frames'])))
                    bn=f'{name}_{key}';lines.append(f'static const WfAnimationDirection {bn}_dirs[]={{'+','.join(directions)+'};');banks.append('{%d,%s_dirs,%d}'%(int(key),bn,len(directions)))
                lines.append(f'static const WfAnimation {name}_bank[]={{'+','.join(banks)+'};')
                visual.append('{%d,%d,%d,%s_bank,%d,0}'%(scene,e.definition,default,name,len(banks)))
            elif e.kind==3:
                box=p['ObjectParagraphs']
                if not box['Paragraphs']:raise ValueError('frontend paragraphs')
                for paragraph_index,paragraph in enumerate(box['Paragraphs']):
                    f=fonts[paragraph['FontHandle']];family=f['Name'].split('\0')[0]
                    recipes={'Franklin Gothic Demi':'framd.ttf','Franklin Gothic Demi Cond':'FRAMDCN.TTF','Arial':'arial.ttf','MS Sans Serif':'micross.ttf'}
                    if family not in recipes or f['Weight']!=400 or f['Italic'] or f['Underline'] or paragraph['ParagraphFlags']['Value'] or f['Height']>=0:raise ValueError('frontend font')
                    if scene==2:
                        if (family,f['Height'])!=('Franklin Gothic Demi',-11):raise ValueError('between-stage font')
                    elif scene!=30 and (family,f['Height'],len(box['Paragraphs']))!=('Franklin Gothic Demi',-19,1):raise ValueError('frontend control font')
                    im=Image.new('RGBA',(box['Width'],box['Height']));font=load_font(recipes[family],-f['Height'])
                    draw=ImageDraw.Draw(im);value=paragraph['Value'].replace('\r\n','\n')
                    if scene==30 and e.definition!=1073:
                        # Word wrapping and original line spacing approximation;
                        # named font assets, not Windows DrawText/GDI parity.
                        wrapped=[]
                        for line in value.split('\n'):
                            current=''
                            for word in line.split(' '):
                                trial=(current+' '+word) if current else word
                                if current and draw.textlength(trial,font=font)>box['Width']:wrapped.append(current);current=word
                                else:current=trial
                            wrapped.append(current)
                        value='\n'.join(wrapped)
                    # The menu's explicit nine source lines map to nine cursor
                    # positions 14px apart. Approximate font widths must not
                    # introduce an extra DEFAULT GOLDS line and shift all rows.
                    draw.text((0,0),value,font=font,fill=tuple(map(int,paragraph['Color'].split(',')[1:]))+(255,),anchor='la')
                    handle=60000+e.definition*64+paragraph_index if scene==2 else 20000+e.definition if scene!=30 else 40000+e.definition*32+paragraph_index
                    image(handle,im);visual.append('{%d,%d,%d,NULL,0,%d}'%(scene,e.definition,handle,paragraph_index))
            elif e.kind==7:
                # Original intro counter is anchored bottom-right at y=-19;
                # its digits grow upward, entirely outside the viewport.
                digits=p['ObjectCounter']
                if (scene,e.definition)==(34,12) and digits['DisplayType']==4 and e.y+digits['Height']<=0:continue # original off-screen health bar
                if digits['DisplayType'] not in (1,4) or len(digits['Frames'])<11 or any(digits[k] for k in ('IntDigitPadding','FloatWholePadding','FloatDecimalPadding','FloatPadding','BarDirection')):raise ValueError('frontend counter style')
                frames=digits['Frames'][:11] if digits['DisplayType']==1 else digits['Frames']
                for im in frames:image(im)
                name=f'fg{scene}_{e.definition}'
                lines.append(f'static const int {name}[]={{'+','.join(map(str,frames))+'};')
                counters.append('{%d,%d,%s,%d,%d}'%(scene,e.definition,name,len(frames),digits['DisplayType']))
            elif e.kind!=32:raise ValueError('frontend object')
            if e.movement_type:
                if e.movement_type!=5:raise ValueError('frontend movement')
                path=e.movement_data;nodes=path['PathNodes'];name=f'fp{scene}_{e.definition}'
                if not nodes or any(n['Pause'] for n in nodes):raise ValueError('frontend path shape')
                lines.append(f'static const WfPathNode {name}[]={{'+','.join('{%d,%d,%d,%d,%d,%d,%d}'%(n['Speed'],n['Direction'],n['Dx'],n['Dy'],n['Cos'],n['Sin'],n['Length']) for n in nodes)+'};')
                motions.append('{%d,%d,%s,%d,%s,%s,%s,%s}'%(scene,e.definition,name,len(nodes),'true' if path['Loop'] else 'false','true' if path['Reposition'] else 'false','true' if e.moving else 'false','true'if path['Reverse']else'false'))
        for instance in scenes[scene]['instances']:
            d=objects[str(instance['ObjectInfo'])]
            if d['Header']['Type']==1:
                if (d['Header']['InkEffect'],d['Header']['InkEffectParam'])!=(0,0):raise ValueError('frontend backdrop ink')
                im=d['Properties']['Image'];image(im);backdrops.append('{%d,%d,%d,%d}'%(scene,im,instance['PositionX'],instance['PositionY']))
    lines.extend(['static const FrontRule front_rules[]={'+','.join(rules)+'};','static const FrontTemplate front_entities[]={'+','.join(initials)+'};','static const FrontTemplate front_definitions[]={'+','.join(templates)+'};','static const FrontScene front_scenes[]={'+','.join(groups)+'};','static const FrontVisual front_visuals[]={'+','.join(visual)+'};','static const FrontCounter front_counters[]={'+','.join(counters)+'};','static const FrontPath front_paths[]={'+','.join(motions)+'};','static const WfFrontBackdrop front_backdrops[]={'+','.join(backdrops)+'};','static const WfGrassSprite front_sprites[]={'+','.join(sprites)+'};','#define FRONT_BYTES %d'%len(rgba)])
    (ROOT/'native/source/frontend_data.h').write_text('\n'.join(lines)+'\n');(ROOT/'native/romfs/frontend.rgba').write_bytes(rgba)
    print('Checked frontend:',sum(map(len,RULES.values())),'rules,',len(templates),'scene-local templates,',len(sprites),'images,',len(rgba),'RGBA bytes; separate tutorial/AREA1 contexts, no package')
if __name__=='__main__':generate()
