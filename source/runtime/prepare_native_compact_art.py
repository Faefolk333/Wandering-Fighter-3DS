"""Lossless palette/row-run banks; preserve legacyRGBA and build no3DSX."""
import argparse,hashlib,json,re,struct,zlib
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
NAMES=['tutorial','area1','area2a','area2b','area3','area4a','area4b','area4c','area5a','area5b','area6','area7a','area7b','area8a','area8b','area9a','area9b','area9c','area10a','area10b','area10c','area11a','area11b','area11c','area12','frontend','map','continue-menu']
def sprites(name):
    header={'frontend':'frontend_data.h','map':'map_data.h','continue-menu':'continue_menu_data.h'}.get(name,f'{name}_display_data.h')
    text=(ROOT/'native/source'/header).read_text();match=re.search(r'static const (?:TutorialDisplaySprite|WfGrassSprite|WfMapSprite) \w+_sprites\[\]=\{(.*?)\};',text,re.S)
    if not match:raise ValueError('missing sprite records '+name)
    rows=[tuple(map(int,m.groups()))for m in re.finditer(r'\{(-?\d+),(-?\d+),(-?\d+),(-?\d+),(-?\d+),(\d+)(?:,\d+)?\}',match[1])]
    if not rows:raise ValueError('empty sprite bank '+name)
    return rows
def encode(name):
    raw=(ROOT/f'native/romfs/{name}.rgba').read_bytes();records=sprites(name);count=len(records);data=bytearray(32+count*32);position=0;modes=[0,0,0];max_colors=0
    for index,(_,w,h,_,_,offset)in enumerate(records):
        if offset!=position or not 0<w<=4096 or not 0<h<=4096:raise ValueError('incompatible sprite layout')
        size=w*h*4;original=raw[offset:offset+size]
        if len(original)!=size:raise ValueError('truncated original RGBA')
        palette,indices=np.unique(np.frombuffer(original,dtype='<u4'),return_inverse=True);max_colors=max(max_colors,len(palette))
        colors=len(palette)if len(palette)<=65536 else 0;palette_offset=len(data)
        if colors:data.extend(palette.astype('<u4').tobytes());indices=indices.reshape(h,w).astype('u1'if colors<=256 else'<u2')
        table_offset=len(data);data.extend(bytes((h+1)*4));rows_offset=len(data)
        for y in range(h):
            struct.pack_into('<I',data,table_offset+y*4,len(data))
            if not colors:row=b'\2'+original[y*w*4:(y+1)*w*4];mode=2
            else:
                values=indices[y];starts=np.r_[0,np.flatnonzero(values[1:]!=values[:-1])+1];lengths=np.diff(np.r_[starts,w]);code=np.empty(len(starts),dtype=[('run','<u2'),('index','u1'if colors<=256 else'<u2')]);code['run']=lengths;code['index']=values[starts]
                literal=values.tobytes();runs=code.tobytes();mode=int(len(runs)<len(literal));row=bytes([mode])+(runs if mode else literal)
            data.extend(row);modes[mode]+=1
        struct.pack_into('<I',data,table_offset+h*4,len(data));struct.pack_into('<8I',data,32+index*32,offset,w,h,colors,palette_offset,table_offset,rows_offset,0);position+=size
    if position!=len(raw):raise ValueError('unmapped legacy RGBA bytes')
    struct.pack_into('<8s6I',data,0,b'WFART01\0',len(raw),count,len(data),32,0,0);struct.pack_into('<I',data,24,zlib.crc32(data[:24]+data[28:]))
    return bytes(data),dict(name=name,rgba_bytes=len(raw),packed_bytes=len(data),sprites=count,row_modes=modes,max_colors=max_colors,rgba_sha256=hashlib.sha256(raw).hexdigest(),packed_sha256=hashlib.sha256(data).hexdigest())
def prepare(names):
    if not names or len(set(names))!=len(names)or set(names)-set(NAMES):raise ValueError('unknown/duplicate art bank')
    path=ROOT/'analysis/native-compact-art-manifest.json';manifest={v['name']:v for v in json.loads(path.read_text())}if path.exists()else {}
    for name in names:
        data,item=encode(name);(ROOT/f'native/romfs/{name}.wfa').write_bytes(data);manifest[name]=item;print('COMPACT',name,item['rgba_bytes'],'->',item['packed_bytes'],flush=True)
    path.write_text(json.dumps([manifest[n]for n in NAMES if n in manifest],indent=2),encoding='utf-8')
    print('COMPACT_BANKS',len(manifest),'RGBA_BYTES',sum(v['rgba_bytes']for v in manifest.values()),'PACKED_BYTES',sum(v['packed_bytes']for v in manifest.values()),flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--names',nargs='+',default=NAMES);prepare(p.parse_args().names)
