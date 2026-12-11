"""Deduplicate immutable scene masks, never resize or change collision bits.

Only generated data is rewritten. --migrate validates every legacy array
against its original PNG before replacing the arrays with shared references.
Selected scene generation rebuilds the bank from the union of all profiles.
"""
import argparse,hashlib,json,re,sys,zlib
from pathlib import Path
from PIL import Image
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
SOURCE=ROOT/'native/source'
ARRAY=re.compile(r'static const uint8_t (ts_image\d+_(?:mask|box)|tutorial_rectangle)\[\d*\]=\{([^}]*)\};\n?')
REFERENCE=re.compile(r'\bts_image(\d+)_(?:mask|box)\b')
INCLUDE='#include "wf_shared_masks.h"'

def write_changed(path,text):
    # A selected-profile rebuild must not invalidate every ARM object when the
    # immutable union is unchanged.
    if not path.exists()or path.read_text()!=text:path.write_text(text)

def image_masks(handle):
    from prepare_preview import DATA
    with Image.open(DATA/'images'/f'{handle}.png')as im:
        w,h=im.size;alpha=im.convert('RGBA').getchannel('A').tobytes()
    stride=(w+7)//8
    mask=np.packbits(np.frombuffer(alpha,dtype=np.uint8).reshape(h,w)>=128,axis=1,bitorder='little').tobytes()
    box=((1<<w)-1).to_bytes(stride,'little')*h
    return w,h,stride,mask,box

def generate(migrate=False):
    profiles=sorted(SOURCE.glob('*_script_data.h'))
    if not profiles:raise ValueError('no scene profiles')
    texts={p:p.read_text()for p in profiles}
    handles=sorted({int(n)for text in texts.values()for n in REFERENCE.findall(text)})
    aliases={};images={}
    for handle in handles:
        w,h,stride,mask,box=image_masks(handle)
        aliases[f'ts_image{handle}_mask']=mask;aliases[f'ts_image{handle}_box']=box
        images[handle]=dict(width=w,height=h,stride=stride)
    aliases['tutorial_rectangle']=bytes([255])*32768
    legacy_bytes=0;references=0;prepared={}
    for path,text in texts.items():
        old=ARRAY.findall(text)
        if old and not migrate:raise ValueError('legacy arrays require --migrate: '+path.name)
        for name,values in old:
            if bytes(map(int,values.split(',')))!=aliases[name]:raise ValueError('original mask mismatch: '+path.name+'/'+name)
        names={f'ts_image{n}_{suffix}'for n in REFERENCE.findall(text)for suffix in('mask','box')}|{'tutorial_rectangle'}
        references+=len(names);legacy_bytes+=sum(len(aliases[n])for n in names)
        cleaned=ARRAY.sub('',text)
        if INCLUDE not in cleaned:cleaned=INCLUDE+'\n'+cleaned
        prepared[path]=cleaned
    # Content names are deterministic and include the full digest. Identical
    # bytes may share storage even for different shapes; stride stays local.
    banks={};symbols={}
    for name,data in sorted(aliases.items()):
        symbol='wf_mask_'+hashlib.sha256(data).hexdigest()
        if symbol in banks and banks[symbol]!=data:raise ValueError('mask digest collision')
        banks[symbol]=data;symbols[name]=symbol
    header=['/* Generated immutable collision bytes; borrowed, never free. */',
            '#ifndef WF_SHARED_MASKS_H','#define WF_SHARED_MASKS_H','#include <stdint.h>']
    body=['/* Generated lossless shared masks. */','#include "wf_shared_masks.h"']
    for symbol,data in sorted(banks.items()):
        header.append(f'extern const uint8_t {symbol}[{len(data)}];')
        body.append(f'const uint8_t {symbol}[{len(data)}]={{'+','.join(map(str,data))+'};')
    header.extend(f'#define {name} {symbol}'for name,symbol in sorted(symbols.items()))
    header.append('#endif')
    cases=['/* Generated pointer/CRC fixtures; not part of the game image. */',
           'static const MaskCase shared_cases[]={']
    for handle,item in images.items():
        for suffix in('mask','box'):
            name=f'ts_image{handle}_{suffix}';data=aliases[name]
            cases.append('{%d,%d,%d,%s,%d,UINT32_C(%d)},'%(item['width'],item['height'],item['stride'],name,len(data),zlib.crc32(data)))
    cases.append('{512,512,64,tutorial_rectangle,32768,UINT32_C(%d)},'%zlib.crc32(aliases['tutorial_rectangle']))
    cases.append('};')
    manifest=dict(profiles=[p.stem.removesuffix('_script_data')for p in profiles],
                  image_count=len(handles),reference_count=references,legacy_bytes=legacy_bytes,
                  shared_bytes=sum(map(len,banks.values())),shared_arrays=len(banks),
                  images=images,aliases={name:dict(symbol=symbol,bytes=len(aliases[name]))for name,symbol in sorted(symbols.items())})
    # All validation completes before any generated artifacts are changed.
    for path,text in prepared.items():
        if texts[path]!=text:path.write_text(text)
    write_changed(SOURCE/'wf_shared_masks.h','\n'.join(header)+'\n')
    write_changed(SOURCE/'wf_shared_masks.c','\n'.join(body)+'\n')
    write_changed(ROOT/'native/tests/shared_mask_cases.h','\n'.join(cases)+'\n')
    write_changed(ROOT/'analysis/native-shared-masks-manifest.json',json.dumps(manifest,indent=2)+'\n')
    print('SHARED_MASKS',len(banks),'arrays;',legacy_bytes,'->',manifest['shared_bytes'],'bytes')
    return manifest

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--migrate',action='store_true');args=parser.parse_args();generate(args.migrate)
