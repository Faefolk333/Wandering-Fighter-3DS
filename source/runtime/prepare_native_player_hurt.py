"""Checked AREA 1 grass -> hero injury projection. No console packaging.

Helpers use single-frame original silhouettes; full event scheduling, death,
revival, hardware sound and the other enemy families are not implemented here.
"""
import json
from PIL import Image
from stage_runner import ROOT,DATA,objects,metadata
from compile_native_rules import compile_rules,postfix
from prepare_native_movement import prepare

HURT_RULES=tuple(range(897,907))+tuple(range(908,921))+(1288,1289)

def generate():
    events=json.loads((DATA/'ir-04.json').read_text())['events']
    compile_rules(ROOT/'native/source/player_hurt_rules.h',HURT_RULES)
    def gate(c,oid,slot,value,comparison=0):
        return (c['type'],c['code'],c['objectId'],c['otherFlags']&1)==(2,-27,oid,0) and c['parameters'][0]['data']['Value']==slot and c['parameters'][1]['data']['Comparison']==comparison and postfix(c['parameters'][1]['data'])==[('WF_E_NUMBER',0,0,value)]
    def timer(c,delay):
        return (c['type'],c['code'],c['otherFlags']&1)==(-4,-4,0) and c['parameters'][0]['data']['Delay']==delay
    e=events[907];c,a=e['conditions'],e['actions']
    if e['flags']&(1<<14) or len(c)!=3 or len(a)!=1 or not timer(c[0],500) or not gate(c[1],82,0,1) or not gate(c[2],82,2,1):raise ValueError('injury immunity timer')
    a=a[0]
    if (a['type'],a['code'],a['objectId'],a['parameters'][0]['data']['Value'])!=(2,33,82,3) or postfix(a['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,1)]:raise ValueError('immunity decrement')
    startup=next(a for a in events[18]['actions'] if a['objectId']==12)
    if (startup['type'],startup['code'])!=(7,80) or postfix(startup['parameters'][0]['data'])!=[('WF_E_NUMBER',0,0,20)]:raise ValueError('original area health initialization')
    lines=['/* Checked original hero injury helper masks and visibility rules. */','#define HURT_INITIAL_LIFE 20','#define HURT_IMMUNITY_DELAY 500']
    # Visibility flags are mirrored by original 897..906; original 35..50
    # subsequently show/hide each visible body part with separate timers.
    for part,oid in enumerate((76,77,78,79)):
        base=35+part*4
        for offset,delay,value,code in ((0,None,0,27),(1,20,1,27),(2,50,1,26),(3,None,2,26)):
            e=events[base+offset];c,a=e['conditions'],e['actions']
            if e['flags']&(1<<14) or len(c)!=(2 if delay else 1) or not gate(c[-1],oid,0,value) or (delay and not timer(c[0],delay)) or len(a)!=1 or (a[0]['type'],a[0]['code'],a[0]['objectId'])!=(2,code,oid) or a[0]['parameters']:raise ValueError('hero blink rules')
    selectors=[]
    for index in tuple(range(51,62))+(64,65,66):
        e=events[index];c=e['conditions'][0]
        if (c['type'],c['code'],c['objectId'],c['parameters'][0]['data']['Value'],c['parameters'][1]['data']['Comparison'])!=(2,-27,80,1,0):raise ValueError('hurt helper selector')
        state=postfix(c['parameters'][1]['data'])
        if len(state)!=1 or state[0][0]!='WF_E_NUMBER':raise ValueError('helper state constant')
        animations=[]
        for oid in (95,96):
            a=next(a for a in e['actions'] if a['objectId']==oid)
            if a['code']!=17:raise ValueError('helper animation action')
            animations.append(a['parameters'][0]['data']['Value'])
        if animations[0]!=animations[1] or animations[0] not in (12,13):raise ValueError('helper animation selector')
        selectors.append((state[0][3],animations[0]))
    if dict(selectors)!={0:12,1:12,4:13,9:12,11:12,5:12,7:12,6:13,10:12,12:12,8:12}:raise ValueError('helper state mapping')
    # This projection keeps the current mask in unknown states, like the
    # original selector rules; it does not invent a default transition.
    lines.append('static const int hurt_selectors[][2]={'+','.join('{%d,%d}'%s for s in dict(selectors).items())+'};')
    masks=bytearray();rows=[]
    for oid in (95,96):
        animations=objects[str(oid)]['Properties']['ObjectAnimations']['Animations']
        if set(animations)!={'12','13'}:raise ValueError('hurt helper bank')
        for aid in (12,13):
            ds=animations[str(aid)]['Directions']
            if len(ds)!=1 or ds[0]['Index']!=0 or len(ds[0]['Frames'])!=1 or ds[0]['Repeat']!=0:raise ValueError('helper not single infinite frame')
            h=ds[0]['Frames'][0];m=metadata[h]
            with Image.open(DATA/'images'/f'{h}.png') as src:im=src.convert('RGBA')
            if im.size!=(m['Width'],m['Height']):raise ValueError('helper dimensions')
            stride=(im.width+7)//8;bits=bytearray(stride*im.height);alpha=im.getchannel('A')
            for y in range(im.height):
                for x in range(im.width):
                    if alpha.getpixel((x,y))>=128:bits[y*stride+x//8]|=1<<(x%8)
            rows.append('{%d,%d,%d,%d,%d,%d,%d,%d}'%(oid,aid,im.width,im.height,-m['HotspotX'],-m['HotspotY'],stride,len(masks)))
            masks.extend(bits)
    lines.append('static const uint8_t hurt_pixels[]={'+','.join(map(str,masks))+'};')
    lines.append('static const int hurt_shapes[][8]={'+','.join(rows)+'};')
    (ROOT/'native/source/player_hurt_data.h').write_text('\n'.join(lines)+'\n')
    prepare(hurt=True)
    print('Checked original grass injury, life=20, helper silhouettes, immunity/knockback and body blink; no death/revival or full scheduler parity')

if __name__=='__main__':generate()
