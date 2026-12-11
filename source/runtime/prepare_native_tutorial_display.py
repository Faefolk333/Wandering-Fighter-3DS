"""Original tutorial art and explicit approximate text raster; no release build.

Bitmap/animation data are extracted pixels. Font layout is a Pillow recipe,
not original Windows GDI: Terminal labels use Courier New as a named substitute.
Unknown ink effects remain errors if a visible object reaches the viewport.
"""
import json
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from local_fonts import load_font
from stage_runner import ROOT,DATA,objects,metadata,scenes,load_stage
from prepare_native_tutorial_script import COMBAT_RULES,VIEW_RULES

def object_ids(*,combat=False,scene_index=28,rule_ids=None):
    stage,core=load_stage(scene_index)
    return {e.definition for e in core.entities}|{a['parameters'][0]['data']['ObjectInfo']
        for rid in (COMBAT_RULES if rule_ids is None else rule_ids) if combat or rid in VIEW_RULES for a in stage['events'][rid]['actions']if(a['type'],a['code'])in((-5,0),(2,29),(2,30))}

def paragraph_image(box,paragraph,fonts):
    f=fonts[paragraph['FontHandle']];family=f['Name'].split('\0')[0]
    recipes={('Franklin Gothic Demi',400):'framd.ttf',('Arial',700):'arialbd.ttf',('Terminal',400):'cour.ttf',('MS Sans Serif',400):'micross.ttf'}
    if (family,f['Weight'])not in recipes or f['Height']>=0 or any(f[k]for k in('Italic','Underline','StrikeOut'))or paragraph['ParagraphFlags']['Value']:
        raise ValueError('unsupported tutorial font recipe')
    font=load_font(recipes[family,f['Weight']],-f['Height'])
    im=Image.new('RGBA',(box['Width'],box['Height']));draw=ImageDraw.Draw(im);lines=[]
    for line in paragraph['Value'].replace('\r\n','\n').split('\n'):
        current=''
        for word in line.split(' '):
            trial=current+' '+word if current else word
            if current and draw.textlength(trial,font=font)>box['Width']:lines.append(current);current=word
            else:current=trial
        lines.append(current)
    draw.multiline_text((0,0),'\n'.join(lines),font=font,fill=tuple(map(int,paragraph['Color'].split(',')[1:]))+(255,),spacing=0,anchor='la')
    return im

def generate(scene_index=28,output_name='tutorial',rule_ids=None):
    lines=['/* Generated original tutorial pixels; font raster is approximate, not GDI. */']
    rgba=bytearray();sprites=[];definitions=[];paragraphs=[];backdrops=[];seen=set()
    fonts={f['Handle']:f for f in json.loads((DATA/'fonts.json').read_text())}
    def image(handle,im=None):
        if handle in seen:return
        seen.add(handle)
        if im is None:
            with Image.open(DATA/'images'/f'{handle}.png')as original:im=original.convert('RGBA')
            m=metadata[handle];hx,hy=m['HotspotX'],m['HotspotY']
        else:hx=hy=0
        offset=len(rgba);rgba.extend(im.tobytes());sprites.append('{%d,%d,%d,%d,%d,%d}'%(handle,*im.size,hx,hy,offset))
    for oid in sorted(object_ids(combat=True,scene_index=scene_index,rule_ids=rule_ids)):
        d=objects[str(oid)];p=d['Properties'];kind=d['Header']['Type'];width=height=display=0;frames='NULL';frame_count=0
        if kind==2:
            for a in p['ObjectAnimations']['Animations'].values():
                for dr in a['Directions']:
                    for handle in dr['Frames']:image(handle)
        elif kind==3:
            box=p['ObjectParagraphs'];width,height=box['Width'],box['Height']
            for index,paragraph in enumerate(box['Paragraphs']):
                handle=50000+oid*128+index
                if index>=128:raise ValueError('tutorial paragraph ID capacity')
                image(handle,paragraph_image(box,paragraph,fonts));paragraphs.append('{%d,%d,%d}'%(oid,index,handle))
        elif kind==7:
            counter=p['ObjectCounter'];width,height=counter['Width'],counter['Height'];display=counter['DisplayType']
            if display not in(1,4)or any(counter[k]for k in('IntDigitPadding','FloatWholePadding','FloatDecimalPadding','FloatPadding','BarDirection')):raise ValueError('tutorial counter style')
            values=counter['Frames'][:11]if display==1 else counter['Frames']
            if len(values)<11:raise ValueError('tutorial counter frames')
            for handle in values:image(handle)
            frames=f'td_counter{oid}';frame_count=len(values);lines.append(f'static const int {frames}[]={{'+','.join(map(str,values))+'};')
        elif kind!=32:raise ValueError('tutorial display object')
        definitions.append('{%d,%d,%s,%d,%d,%d,%d,%d,%d,%s,%d}'%(oid,kind,'true'if p['ObjectFlags']['Value']&2048 else'false',d['Header']['InkEffect'],d['Header']['InkEffectParam'],width,height,display,len(p['ObjectParagraphs']['Paragraphs']),frames,frame_count))
    for index,instance in enumerate(scenes[scene_index]['instances']):
        d=objects[str(instance['ObjectInfo'])];p=d['Properties'];kind=d['Header']['Type']
        if instance['Layer']or instance['InstanceFlags']['Value']&8:
            if kind in(0,1):raise ValueError('tutorial backdrop layer/creation')
            continue
        if kind==1:handle=p['Image'];image(handle)
        elif kind==0:
            shape=p['Shape']
            if shape['ShapeType']!=2 or shape['BorderSize']or shape['LineFlags']['Value']:raise ValueError('tutorial quick backdrop')
            im=Image.new('RGBA',(p['Width'],p['Height']));handle=30000+index
            if shape['FillType']==1:im.paste(tuple(map(int,shape['Color1'].split(',')[1:]))+(255,),(0,0,*im.size))
            elif shape['FillType']==3:
                with Image.open(DATA/'images'/f'{shape["Image"]}.png')as tile:
                    tile=tile.convert('RGBA')
                    for y in range(0,im.height,tile.height):
                        for x in range(0,im.width,tile.width):im.paste(tile,(x,y))
            else:raise ValueError('tutorial quick backdrop fill')
            image(handle,im)
        else:continue
        if d['Header']['InkEffect']or d['Header']['InkEffectParam']:raise ValueError('tutorial backdrop ink')
        backdrops.append('{%d,%d,%d}'%(handle,instance['PositionX'],instance['PositionY']))
    lines+=['static const TutorialDisplaySprite td_sprites[]={'+','.join(sprites)+'};',
        'static const TutorialDisplayObject td_objects[]={'+','.join(definitions)+'};',
        'static const TutorialParagraph td_paragraphs[]={'+','.join(paragraphs)+'};',
        'static const TutorialBackdrop td_backdrops[]={'+','.join(backdrops)+'};',
        '#define TUTORIAL_RGBA_BYTES %d'%len(rgba)]
    (ROOT/f'native/source/{output_name}_display_data.h').write_text('\n'.join(lines)+'\n')
    (ROOT/f'native/romfs/{output_name}.rgba').write_bytes(rgba)
    print(len(definitions),'display definitions;',len(sprites),'images;',len(paragraphs),'approximate paragraphs;',len(backdrops),'backdrops;',len(rgba),'RGBA bytes; no main/package/hardware claim')

if __name__=='__main__':generate()
