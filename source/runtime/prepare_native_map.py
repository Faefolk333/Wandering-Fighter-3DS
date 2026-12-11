"""Validated original scene3 projection, original imagery, checked text fonts.

Text uses local FreeType rendering of original named fonts, not EXE/GDI parity.
No scene cheat, credits grant, native package or original save-file writes.
"""
import json,math
from pathlib import Path
from PIL import Image,ImageFont,ImageDraw
from local_fonts import load_font
from stage_runner import ROOT,DATA,objects,metadata,load_stage,compile_groups,make_entity
from prepare_preview import scenes
from compile_native_rules import postfix
from frame_handles import resolve

RULES=(1,)+tuple(range(2,14))+tuple(range(17,27))+tuple(range(29,41))+tuple(range(42,51))+(63,)

def number(data):
    tokens=postfix(data)
    if len(tokens)!=1 or tokens[0][:3]!=('WF_E_NUMBER',0,0) or not math.isfinite(tokens[0][3]):raise ValueError('map nonconstant operand')
    return tokens[0][3]

def generate():
    s,c=load_stage(3);paths=compile_groups(s['events'],c)
    if (s['width'],s['height'])!=(640,400) or resolve(4)!=3 or len(c.entities)!=22:raise ValueError('map scene')
    creation=[i for i in scenes[3]['instances'] if i['InstanceFlags']['Value']&8]
    if len(creation)!=1 or creation[0]['ObjectInfo']!=74:raise ValueError('map creation records')
    lines=['/* Original map scene3; CreateOnly74 is a shot template, not a live instance. */']
    rows=[]
    for index in RULES:
        e=s['events'][index];conditions=[];actions=[]
        if e['flags']&(1<<14) or len(paths[index])>1:raise ValueError('map event/group shape')
        for a in e['conditions']:
            t,code,oid=a['type'],a['code'],a['objectId'];p=a['parameters'];alt=cmp=0;v=0
            if a['otherFlags']&1:raise ValueError('negated map predicate')
            if (t,code) in ((-3,-1),(-1,-1)):pass
            elif (t,code)==(-2,-2):v=p[0]['data']['Handle']
            elif (t,code) in ((-6,-1),(2,-2)):v=number(p[0]['data'])
            elif t==-4 and code in (-1,-4):v=p[0]['data']['Timer' if code==-1 else 'Delay']
            elif (t,code)==(2,-27):alt=number(p[0]['data']);cmp=p[1]['data']['Comparison'];v=number(p[1]['data'])
            elif (t,code)==(2,-32):cmp=p[0]['data']['Comparison'];v=number(p[0]['data'])
            elif (t,code)==(2,-14):v=p[0]['data']['ObjectInfo']
            elif t==32 and code==-85:
                if number(p[0]['data'])!=1:raise ValueError('map input player')
                v=number(p[1]['data'])
            else:raise ValueError(('map predicate',t,code))
            conditions.append('{%d,%d,%d,%d,%d,%.17g}'%(t,code,oid,alt,cmp,v))
        for a in e['actions']:
            t,code,oid=a['type'],a['code'],a['objectId'];p=a['parameters'];alt=v=x=y=flags=speed=direction=0;parent=target=-1
            if t in (2,32,3) and code in (24,26,27):pass
            elif t==2 and code in (31,32):alt=number(p[0]['data']);v=number(p[1]['data'])
            elif (t,code)==(3,84):v=number(p[0]['data'])
            elif (t,code)==(2,23):
                mask=number(p[0]['data']);dirs=[i for i in range(32) if int(mask)&(1<<i)]
                if len(dirs)!=1:raise ValueError('map randomized direction')
                direction=dirs[0]
            elif t==-1 and code==7:v=p[0]['data']['ID']
            elif (t,code)==(-3,2):v=number(p[0]['data']);resolve(int(v))
            elif (t,code)==(-3,4):pass
            elif (t,code)==(-2,5):
                if number(p[1]['data'])!=0 or p[0]['data']['SampleFlags']['Value']!=0:raise ValueError('map music loop')
                v=p[0]['data']['Handle']
            elif (t,code) in ((2,1),(-3,7)):
                d=p[0]['data'];parent=d['ObjectInfoParent'];x=d['X'];y=d['Y'];flags=d['PositionFlags']['Value']
                if flags!=8 or d['Direction'] or d['Slope'] or d['Angle'] or d['Layer']:raise ValueError('map position')
            elif (t,code)==(2,30):
                d=p[0]['data'];aim=p[1]['data'];flags=d['ShootFlags']['Value'];speed=d['ShootSpeed'];target=d['ObjectInfo'];parent=aim['ObjectInfoParent']
                if (flags,speed,target,d['ObjectInfoParent'],d['X'],d['Y'],aim['PositionFlags']['Value'],aim['X'],aim['Y'],d['Slope'],d['Angle'])!=(6,18,74,72,0,0,8,0,0,0,0):raise ValueError('map targeted shot')
            else:raise ValueError(('map action',t,code))
            actions.append('{%d,%d,%d,%d,%.17g,%d,%d,%d,%d,%d,%d,%d}'%(t,code,oid,alt,v,x,y,parent,target,flags,speed,direction))
        lines.extend([f'static const MapCondition map_c{index}[]={{'+','.join(conditions)+'};',f'static const MapAction map_a{index}[]={{'+','.join(actions)+'};'])
        rows.append('{%d,%d,map_c%d,%d,map_a%d,%d}'%(index,paths[index][0] if paths[index] else -1,index,len(conditions),index,len(actions)))
    lines.append('static const MapRule map_rules[]={'+','.join(rows)+'};')
    lines.append('static const bool map_groups[]={'+','.join('true' if c.groups[i] else 'false' for i in range(9))+'};')
    rgba=bytearray();bits=bytearray();sprites=[];sprite_ids=set();meta=[]
    def add_image(h,im=None):
        if h in sprite_ids:return
        if im is None:
            with Image.open(DATA/'images'/f'{h}.png') as source:im=source.convert('RGBA')
            m=metadata[h];hx,hy,ax,ay=[m[k] for k in ('HotspotX','HotspotY','ActionPointX','ActionPointY')]
            if im.size!=(m['Width'],m['Height']):raise ValueError('map image dimensions')
        else:hx=hy=ax=ay=0
        stride=(im.width+7)//8;mask=bytearray(stride*im.height);alpha=im.getchannel('A')
        for y in range(im.height):
            for x in range(im.width):
                if alpha.getpixel((x,y))>=128:mask[y*stride+x//8]|=1<<(x%8)
        sprites.append('{{%d,%d,%d,%d,%d,%d,%d},%d,%d}'%(h,im.width,im.height,hx,hy,len(rgba),len(bits),ax,ay));sprite_ids.add(h);rgba.extend(im.tobytes());bits.extend(mask)
    for oid in [e.definition for e in c.entities if e.kind==2]+[74]:
        p=objects[str(oid)]['Properties'];h=objects[str(oid)]['Header'];banks=[]
        if make_entity(oid).movement_type or make_entity(oid).qualifiers:raise ValueError('map default movement/qualifiers')
        for key,bank in p['ObjectAnimations']['Animations'].items():
            ds=[]
            for d in bank['Directions']:
                if d['MinimumSpeed']!=d['MaximumSpeed'] or d['RepeatFrame']:raise ValueError('map animation')
                name=f'map_frames_{oid}_{key}_{d["Index"]}';lines.append(f'static const int {name}[]={{'+','.join(map(str,d['Frames']))+'};')
                ds.append('{%d,%d,%d,%d,%s,%d}'%(d['Index'],d['MaximumSpeed'],d['Repeat'],d['RepeatFrame'],name,len(d['Frames'])))
                for image in d['Frames']:add_image(image)
            name=f'map_dirs_{oid}_{key}';lines.append(f'static const WfAnimationDirection {name}[]={{'+','.join(ds)+'};');banks.append('{%s,%s,%d}'%(key,name,len(ds)))
        name=f'map_bank_{oid}';lines.append(f'static const WfAnimation {name}[]={{'+','.join(banks)+'};')
        from presentation import ink_alpha
        opacity=ink_alpha(h['InkEffect'],h['InkEffectParam'])
        meta.append('{%d,%s,%d,%s,%d}'%(oid,name,len(banks),'true' if p['ObjectFlags']['Value']&(1<<11) else 'false',opacity))
    # Original text content/size/font names; rasterization is explicitly NOT
    # claimed as bit-identical to the PC EXE's GDI text rendering.
    fonts={f['Handle']:f for f in json.loads((DATA/'fonts.json').read_text())};texts=[]
    font_files={'Arial':'arialbd.ttf','Franklin Gothic Demi':'framd.ttf'}
    for oid in (56,57):
        box=objects[str(oid)]['Properties']['ObjectParagraphs']
        for n,p in enumerate(box['Paragraphs']):
            f=fonts[p['FontHandle']];face=f['Name'].split('\0',1)[0]
            if (f['Height'],f['Width'],f['Italic'],f['Underline'],f['StrikeOut'])!=(-11,0,0,0,0) or face not in font_files:raise ValueError('map font shape')
            font=load_font(font_files[face],11)
            im=Image.new('RGBA',(box['Width'],box['Height']));rgb=tuple(map(int,p['Color'].split(',')[1:]));draw=ImageDraw.Draw(im)
            draw.multiline_text((0,0),p['Value'].replace('\r',''),font=font,fill=rgb+(255,),spacing=0,anchor='la')
            image=10000+oid*100+n;add_image(image,im);texts.append('{%d,%d,%d}'%(oid,n,image))
    instances=[]
    for e in c.entities:
        if any(e.values) or e.qualifiers:raise ValueError('map initial variables')
        instances.append('{.object=%d,.alive=true,.x=%.17g,.y=%.17g,.animation=%d,.counter=%.17g,.counter_min=%.17g,.counter_max=%.17g,.counter_bounded=%s,.paragraph=%d}'%(e.definition,e.x,e.y,e.animation,e.counter,e.counter_min if e.kind==7 else 0,e.counter_max if e.kind==7 else 0,'true' if e.kind==7 else 'false',e.paragraph))
    lines.append('static const WfVmEntity map_entities[]={'+','.join(instances)+'};')
    lines.append('static const bool map_visible[]={'+','.join('true' if e.visible else 'false' for e in c.entities)+'};')
    lines.append('static const MapMeta map_meta[]={'+','.join(meta)+'};')
    lines.append('static const MapText map_text[]={'+','.join(texts)+'};')
    background=[i for i in scenes[3]['instances'] if objects[str(i['ObjectInfo'])]['Header']['Type']==1]
    if len(background)!=1 or (background[0]['ObjectInfo'],background[0]['PositionX'],background[0]['PositionY'])!=(60,0,0):raise ValueError('map scenery')
    add_image(2293)
    lines.extend(['static const WfMapSprite map_sprites[]={'+','.join(sprites)+'};','static const uint8_t map_masks[]={'+','.join(map(str,bits))+'};','#define MAP_BYTES %d'%len(rgba)])
    (ROOT/'native/source/map_data.h').write_text('\n'.join(lines)+'\n');(ROOT/'native/romfs/map.rgba').write_bytes(rgba)
    report={'scene':3,'entities':len(c.entities),'rules':list(RULES),'creation_only_excluded':[74],'images':len(sprites),'rgba_bytes':len(rgba),'text':'Original paragraphs/named Arial bold and Franklin Gothic Demi, local FreeType textures, not GDI parity','limits':'Event/motion/collision/camera projection; no hardware audio, original EXE scheduling/fades, other area loaders or native package'}
    (ROOT/'analysis/native-map-data.json').write_text(json.dumps(report,indent=2));print('Checked map:',len(c.entities),'initial entities,',len(RULES),'rules,',len(sprites),'images,',len(rgba),'RGBA bytes; no package')

if __name__=='__main__':generate()
