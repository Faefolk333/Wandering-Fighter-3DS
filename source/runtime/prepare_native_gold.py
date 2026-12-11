"""Original gold pickup 1094, gold-only 1098 and floating-display definitions.

RNG follows inspected Chowdren crossrand, not proven original EXE seed/order.
"""
import json
from PIL import Image
from stage_runner import ROOT,DATA,objects,metadata,make_entity
from compile_native_rules import postfix,compile_rules
from prepare_native_movement import prepare

def generate():
    events=json.loads((DATA/'ir-04.json').read_text())['events'];e=events[1094]
    c,a=e['conditions'],e['actions']
    if e['flags']&(1<<14) or len(c)!=2 or len(a)!=6:raise ValueError('gold rule shape')
    if (c[0]['type'],c[0]['code'],c[0]['objectId'],c[0]['parameters'][0]['data']['ObjectInfo'],c[0]['otherFlags']&1)!=(2,-14,134,129,0):raise ValueError('gold contact')
    if (c[1]['type'],c[1]['code'],c[1]['objectId'],c[1]['otherFlags']&1)!=(2,-27,129,0) or c[1]['parameters'][0]['data']['Value']!=1 or c[1]['parameters'][1]['data']['Comparison']!=1 or postfix(c[1]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,0)]:raise ValueError('gold gate B != 0')
    if [(x['type'],x['code'],x['objectId']) for x in a]!=[(-5,0,0),(7,80,127),(7,81,6),(-5,0,0),(2,24,129),(-2,0,0)]:raise ValueError('gold action order')
    for action,oid,x in ((a[0],127,0),(a[3],128,10)):
        p=action['parameters'][0]['data']
        if (p['CreateFlags']['Value'],p['ObjectInfoParent'],p['ObjectInfo'],p['X'],p['Y'],p['Direction'],p['Slope'],p['Angle'])!=(8,77,oid,x,-24,0,0,0):raise ValueError('gold birth position')
    if postfix(a[1]['parameters'][0]['data'])!=[('WF_E_ALT',129,25,0)]:raise ValueError('gold amount source')
    tokens=a[2]['parameters'][0]['data']['Expressions']
    if len(tokens)!=1 or (tokens[0]['ObjectType'],tokens[0]['Num'],tokens[0]['ObjectInfo'])!=(7,80,127):raise ValueError('money add source')
    sample=a[5]['parameters'][0]['data']
    if (sample['Handle'],sample['SampleFlags']['Value'])!=(4,1):raise ValueError('pickup sample')
    value_action=events[1098]['actions'][0]
    tokens=value_action['parameters'][1]['data']['Expressions']
    if (value_action['type'],value_action['code'],value_action['objectId'],value_action['parameters'][0]['data']['Value'])!=(2,31,129,25) or [(t['ObjectType'],t['Num'],t['Expression'].get('Value')) for t in tokens]!=[(-1,1,None),(-1,0,5),(-1,-2,None),(0,2,None),(-1,0,1)]:raise ValueError('gold Random(5)+1')
    # Checked silhouette projection: crouch/crouch-attack states use 13.
    for index,state,animation in ((53,4,13),(58,6,13),(51,0,12),(52,1,12),(56,5,12),(59,10,12),(60,12,12)):
        event=events[index];condition=event['conditions'][0]
        action=next(a for a in event['actions'] if a['objectId']==134)
        if condition['objectId']!=80 or condition['parameters'][0]['data']['Value']!=1 or postfix(condition['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,state)] or action['code']!=17 or action['parameters'][0]['data']['Value']!=animation:raise ValueError('pickup silhouette selector')
    counter=objects['127']['Properties']['ObjectCounter'];value=objects['127']['Properties']['ObjectValue']
    if counter['DisplayType']!=1 or counter['IntDigitPadding'] or (value['Minimum'],value['Maximum'])!=(0,9999):raise ValueError('floating counter format')
    digits=counter['Frames'][:10];handles=set(digits)
    for aid in ('12','13'):handles.update(objects['134']['Properties']['ObjectAnimations']['Animations'][aid]['Directions'][0]['Frames'])
    handles.update(objects['128']['Properties']['ObjectAnimations']['Animations']['0']['Directions'][0]['Frames'])
    handles.update(objects['130']['Properties']['ObjectAnimations']['Animations']['0']['Directions'][0]['Frames'])
    lines=['/* Checked original gold pickup/amount and display assets. */',
           'static const int gold_digits[]={'+','.join(map(str,digits))+'};']
    for index,gate in ((982,0),(983,1)):
        event=events[index];c,a=event['conditions'],event['actions']
        if len(c)!=3 or len(a)!=1 or (c[0]['type'],c[0]['code'],c[0]['parameters'][0]['data']['Delay'])!=(-4,-4,70):raise ValueError('item timer')
        for condition,oid,slot,v in ((c[1],82,0,1),(c[2],32770,1,gate)):
            if (condition['type'],condition['code'],condition['objectId'])!=(2,-27,oid) or condition['otherFlags']&1 or condition['parameters'][0]['data']['Value']!=slot or condition['parameters'][1]['data']['Comparison']!=0 or postfix(condition['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,v)]:raise ValueError('item timer selection')
        if (a[0]['type'],a[0]['code'],a[0]['objectId'],a[0]['parameters'][0]['data']['Value'])!=(2,32,32770,2) or postfix(a[0]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,1)]:raise ValueError('item timer increment')
    compile_rules(ROOT/'native/source/gold_rules.h',tuple(range(984,991))+(995,996,998))
    compile_rules(ROOT/'native/source/gold_solid_rules.h',(999,))
    # Checked gold-only projection of shared item lifetime rules, not a made-up TTL.
    for index,delay,slot,comparison,value,action in ((991,300,1,0,3,32),(992,30,4,5,9,27),(993,50,4,5,9,26),(994,None,4,5,12,24)):
        event=events[index];c,a=event['conditions'],event['actions']
        if event['flags']&(1<<14) or len(a)!=1 or len(c)!=(3 if index==991 else 2 if delay else 1):raise ValueError('item lifetime shape')
        if delay and (c[0]['type'],c[0]['code'],c[0]['parameters'][0]['data']['Delay'])!=(-4,-4,delay):raise ValueError('item lifetime timer')
        if index==991:
            mode=c[1]
            if (mode['type'],mode['code'],mode['objectId'],mode['parameters'][0]['data']['Value'],mode['parameters'][1]['data']['Comparison'])!=(2,-27,82,0,0) or postfix(mode['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,1)] or mode['otherFlags']&1:raise ValueError('item lifetime mode')
        gate=c[-1]
        if (gate['type'],gate['code'],gate['objectId'],gate['parameters'][0]['data']['Value'],gate['parameters'][1]['data']['Comparison'])!=(2,-27,32770,slot,comparison) or gate['otherFlags']&1 or postfix(gate['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,value)]:raise ValueError('item lifetime gate')
        if (a[0]['type'],a[0]['code'],a[0]['objectId'])!=(2,action,32770):raise ValueError('item lifetime action')
        if index==991 and (a[0]['parameters'][0]['data']['Value']!=4 or postfix(a[0]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,1)]):raise ValueError('item age increment')
        if index!=991 and a[0]['parameters']:raise ValueError('unexpected lifetime action parameters')
    c,a=events[1207]['conditions'],events[1207]['actions']
    if events[1207]['flags']&(1<<14) or len(c)!=1 or len(a)!=1 or (c[0]['type'],c[0]['code'],c[0]['objectId'],c[0]['otherFlags']&1)!=(7,-22,127,0) or postfix(c[0]['parameters'][0]['data'])!=[('WF_E_NUMBER',0,0,0)] or (a[0]['type'],a[0]['code'],a[0]['objectId'])!=(7,24,127):raise ValueError('reward window destruction')
    def alt_gate(index,oid,value,comparison):
        event=events[index];c=event['conditions']
        if event['flags']&(1<<14) or len(c)!=1 or (c[0]['type'],c[0]['code'],c[0]['objectId'],c[0]['otherFlags']&1)!=(2,-27,oid,0) or c[0]['parameters'][0]['data']['Value']!=0 or c[0]['parameters'][1]['data']['Comparison']!=comparison or postfix(c[0]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,value)]:raise ValueError('reward gate')
        return event['actions']
    a=alt_gate(1093,82,1,5)
    if [(x['type'],x['code'],x['objectId'],len(x['parameters'])) for x in a]!=[(7,24,127,0),(2,24,128,0)]:raise ValueError('reward mode cleanup')
    a=alt_gate(1097,128,4,0)
    if [(x['type'],x['code'],x['objectId']) for x in a]!=[(2,24,128),(2,29,128),(2,26,130)]:raise ValueError('reward expiry actions')
    p=a[1]['parameters'][0]['data']
    if (p['ShootFlags']['Value'],p['ObjectInfoParent'],p['ObjectInfo'],p['X'],p['Y'],p['Direction'],p['ShootSpeed'],p['Slope'],p['Angle'])!=(2,128,130,0,0,65536,100,0,0):raise ValueError('reward shot')
    c,a=events[1095]['conditions'],events[1095]['actions']
    if len(c)!=1 or len(a)!=2 or (c[0]['type'],c[0]['code'],c[0]['objectId'],c[0]['parameters'][0]['data']['ObjectInfo'],c[0]['otherFlags']&1)!=(2,-14,130,127,0) or [(x['type'],x['code'],x['objectId']) for x in a]!=[(7,24,127),(2,31,130)] or a[1]['parameters'][0]['data']['Value']!=0 or postfix(a[1]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,4)]:raise ValueError('reward shot contact')
    c,a=events[1099]['conditions'],events[1099]['actions']
    if len(c)!=1 or len(a)!=1 or (c[0]['type'],c[0]['code'],c[0]['parameters'][0]['data']['Delay'])!=(-4,-4,300) or (a[0]['type'],a[0]['code'],a[0]['objectId'],a[0]['parameters'][0]['data']['Value'])!=(2,32,128,0) or postfix(a[0]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,1)]:raise ValueError('reward timer')
    hide=events[1098]['actions'][1]
    if (hide['type'],hide['code'],hide['objectId'],len(hide['parameters']))!=(2,26,130,0):raise ValueError('controller hide projection')
    for oid,h in ((128,12),(130,67)):
        animations=objects[str(oid)]['Properties']['ObjectAnimations']['Animations']
        if set(animations)!={'0'} or len(animations['0']['Directions'])!=1:raise ValueError('reward animation bank')
        d=animations['0']['Directions'][0]
        if (d['Index'],d['MaximumSpeed'],d['Repeat'],d['RepeatFrame'],d['Frames'])!=(0,50,1,0,[h]):raise ValueError('reward animation identity')
        lines.append(f'static const int gold_images_{oid}[]={{'+str(h)+'};')
        lines.append(f'static const WfAnimationDirection gold_dirs_{oid}[]={{'+f'{{0,50,1,0,gold_images_{oid},1}}'+'};')
        lines.append(f'static const WfAnimation gold_bank_{oid}[]={{'+f'{{0,gold_dirs_{oid},1}}'+'};')
    if metadata[12]['ActionPointX']!=metadata[12]['HotspotX'] or metadata[12]['ActionPointY']!=metadata[12]['HotspotY']:raise ValueError('reward launch origin')
    pixels=bytearray();masks=bytearray();rows=[];offsets={}
    for h in sorted(handles):
        m=metadata[h]
        with Image.open(DATA/'images'/f'{h}.png') as source:im=source.convert('RGBA')
        offsets[h]=len(masks)
        rows.append('{%d,%d,%d,%d,%d,%d,%d}'%(h,im.width,im.height,m['HotspotX'],m['HotspotY'],len(pixels),len(masks)))
        stride=(im.width+7)//8;bits=bytearray(stride*im.height);alpha=im.getchannel('A')
        for y in range(im.height):
            for x in range(im.width):
                if alpha.getpixel((x,y))>=128:bits[y*stride+x//8]|=1<<(x%8)
        masks.extend(bits);pixels.extend(im.tobytes())
    lines.append('static const WfGrassSprite gold_sprites[]={'+','.join(rows)+'};')
    lines.append('static const uint8_t gold_masks[]={'+','.join(map(str,masks))+'};')
    lines.append('static const uint8_t gold_counter_box[64*8]={'+','.join(['255']*(64*8))+'};')
    for oid in (127,128):
        entity=make_entity(oid);p=entity.movement_data;nodes=p['PathNodes']
        if entity.movement_type!=5 or len(nodes)!=1 or nodes[0]['Pause'] or not p['Loop'] or p['Reverse'] or p['Reposition']:raise ValueError('floating path shape')
        n=nodes[0]
        if (n['Speed'],n['Direction'],n['Dx'],n['Dy'],n['Cos'],n['Sin'],n['Length'])!=(5,8,0,-66 if oid==127 else -37,0,-16384,66 if oid==127 else 37):raise ValueError('floating path identity')
        lines.append(f'static const WfPathNode gold_node_{oid}={{'+','.join(map(str,(n['Speed'],n['Direction'],n['Dx'],n['Dy'],n['Cos'],n['Sin'],n['Length'])))+'};')
        lines.append(f'static const WfMotion gold_motion_{oid}={{.type=5,.node=-1,.path_direction=1,.moving=true,.loop=true,.nodes=&gold_node_{oid},.node_count=1}};')
        qualifiers=','.join(map(str,entity.qualifiers))
        if oid==127:
            fields='.counter_bounded=true,.counter_min=0,.counter_max=9999'
        else:
            h=objects['128']['Properties']['ObjectAnimations']['Animations']['0']['Directions'][0]['Frames'][0];m=metadata[h]
            fields='.mask={0,0,%d,%d,gold_masks+%d,%d},.mask_offset_x=%d,.mask_offset_y=%d'%(m['Width'],m['Height'],offsets[h],(m['Width']+7)//8,-m['HotspotX'],-m['HotspotY'])
            lines.append(f'#define GOLD_SYMBOL_IMAGE {h}')
        lines.append(f'static const WfVmEntity gold_template_{oid}={{.object={oid},.alive=true,.qualifiers={{'+qualifiers+'},.qualifier_count=%d,%s};'%(len(entity.qualifiers),fields))
    for aid in ('12','13'):
        h=objects['134']['Properties']['ObjectAnimations']['Animations'][aid]['Directions'][0]['Frames'][0]
        lines.append(f'#define GOLD_COLLECTOR_{aid} {h}')
    m=metadata[67]
    controller=make_entity(130)
    if controller.qualifiers or any(controller.values):raise ValueError('controller initial state')
    flags=objects['130']['Properties']['ObjectFlags']['Value']
    if flags&((1<<13)|(1<<15)) or flags&(1<<11):raise ValueError('controller far-field/scroll policy')
    lines.append('static const WfVmEntity gold_template_130={.object=130,.alive=true,.mask={0,0,%d,%d,gold_masks+%d,%d},.mask_offset_x=%d,.mask_offset_y=%d};'%(m['Width'],m['Height'],offsets[67],(m['Width']+7)//8,-m['HotspotX'],-m['HotspotY']))
    lines.append('static const WfMotion gold_motion_130={.type=4,.node=-1,.path_direction=1,.moving=true,.projectile=true,.direction=16,.speed=100,.max_speed=100};')
    lines.append(f'#define GOLD_BYTES {len(pixels)}')
    (ROOT/'native/source/gold_data.h').write_text('\n'.join(lines)+'\n')
    (ROOT/'native/romfs/gold.rgba').write_bytes(pixels)
    prepare(gold=True)
    print('Checked gold pickup, 10 digit images, symbol and collector masks;',len(pixels),'RGBA bytes')
if __name__=='__main__':generate()
