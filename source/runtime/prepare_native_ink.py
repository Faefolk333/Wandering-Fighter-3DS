"""Original static RGBA-filter metadata; no guessed opacity or disabled actors."""
from stage_runner import ROOT,objects
from presentation import object_ink_alpha

def generate():
    rows=[]
    for key,data in sorted(objects.items(),key=lambda pair:int(pair[0])):
        header=data['Header']
        opacity=object_ink_alpha(data)
        if header['InkEffect']!=4096:continue
        rows.append('{%d,%d,%d,%d}'%(int(key),header['InkEffect'],header['InkEffectParam'],opacity))
    if not rows:raise ValueError('original RGBA metadata missing')
    (ROOT/'native/source/object_ink_data.h').write_text('/* Generated original neutral-RGB RGBA-filter metadata. */\nstatic const ObjectInk object_inks[]={'+','.join(rows)+'};\n')
    print('ORIGINAL_RGBA_FILTER_OBJECTS='+str(len(rows)))

if __name__=='__main__':generate()
