"""Read-only audit of built3DSX relocations/SMDH/raw RomFS and every asset hash.

Format reference: devkitPro/3dstools src/3dsxtool.cpp and src/romfs.cpp.
This is structural/content verification, not execution/device compatibility.
"""
import argparse,hashlib,json,struct
from pathlib import Path
from prepare_native_test_release import BUILD,digest,legacy_snapshot

def verify(path,manifest):
    path=Path(path);size=path.stat().st_size
    with path.open('rb')as f:
        def read(at,n):
            if at<0 or n<0 or at>size-n:raise ValueError('3DSX span outside file')
            f.seek(at);data=f.read(n)
            if len(data)!=n:raise ValueError('truncated3DSX')
            return data
        magic,header,reloc_header,version,flags,code,rodata,data,bss=struct.unpack('<4sHH6I',read(0,32))
        if magic!=b'3DSX'or header!=44 or reloc_header!=8 or version or flags or bss>data or not code:
            raise ValueError('unsupported3DSX header')
        smdh,smdh_bytes,romfs=struct.unpack('<3I',read(32,12))
        relocations=[struct.unpack('<2I',read(header+i*8,8))for i in range(3)]
        cursor=header+24+code+rodata+data-bss;reloc_entries=0
        for segment,counts in zip((code,rodata,data),relocations):
            for count in counts:
                words=0
                for skip,patch in struct.iter_unpack('<HH',read(cursor,count*4)):
                    words+=skip+patch
                    if words>((segment+4095)//4096)*1024:raise ValueError('relocation outside segment')
                cursor+=count*4;reloc_entries+=count
        if cursor!=smdh or smdh_bytes!=0x36c0 or read(smdh,4)!=b'SMDH'or romfs!=(smdh+smdh_bytes+3)&~3:
            raise ValueError('invalid extended metadata offsets')
        fields=struct.unpack('<10I',read(romfs,40))
        if fields[0]!=40:raise ValueError('unsupported rawRomFS header')
        _,dh,dh_size,dt,dt_size,fh,fh_size,ft,ft_size,payload=fields
        if (dh,dt,fh,ft,payload)!=(40,dh+dh_size,dt+dt_size,fh+fh_size,ft+ft_size)or dh_size%4 or fh_size%4:
            raise ValueError('noncontiguousRomFS tables')
        dirs_blob=read(romfs+dt,dt_size);files_blob=read(romfs+ft,ft_size)
        def records(blob,format,fixed):
            result={};offset=0
            while offset<len(blob):
                if offset>len(blob)-fixed:raise ValueError('truncatedRomFS record')
                values=struct.unpack_from(format,blob,offset);n=values[-1]
                if n%2 or n>512 or offset+fixed+n>len(blob):raise ValueError('invalidRomFS name size')
                name=blob[offset+fixed:offset+fixed+n].decode('utf-16-le')
                if '/'in name or '\\'in name or name in('.', '..'):raise ValueError('unsafeRomFS name')
                result[offset]=(values,name);offset=(offset+fixed+n+3)&~3
            if offset!=len(blob):raise ValueError('invalidRomFS table padding')
            return result
        dirs=records(dirs_blob,'<6I',24);files=records(files_blob,'<IIQQII',32)
        if 0 not in dirs or dirs[0][1]or dirs[0][0][0]!=0:raise ValueError('invalidRomFS root')
        seen_dirs=set();seen_files=set();actual={};ranges=[]
        def walk(index,parent,path_name):
            if index not in dirs or index in seen_dirs:raise ValueError('directory cycle/missing record')
            seen_dirs.add(index);values,name=dirs[index]
            if values[0]!=parent:raise ValueError('directory parent mismatch')
            base=(path_name+'/'+name).strip('/');child=values[2];file=values[3]
            while file!=0xffffffff:
                if file not in files or file in seen_files:raise ValueError('file cycle/missing record')
                seen_files.add(file);v,n=files[file]
                if v[0]!=index:raise ValueError('file parent mismatch')
                key=(base+'/'+n).strip('/')
                if not key or key in actual:raise ValueError('duplicateRomFS path')
                start=romfs+payload+v[2];length=v[3]
                if start>size-length:raise ValueError('file payload outside3DSX')
                h=hashlib.sha256();f.seek(start);remaining=length
                while remaining:
                    chunk=f.read(min(remaining,1024*1024))
                    if not chunk:raise ValueError('truncatedRomFS payload')
                    h.update(chunk);remaining-=len(chunk)
                actual[key]=dict(bytes=length,sha256=h.hexdigest());ranges.append((start,start+length))
                file=v[1]
            while child!=0xffffffff:
                walk(child,index,base);child=dirs[child][0][1]
        walk(0,0,'')
        if seen_dirs!=set(dirs)or seen_files!=set(files):raise ValueError('unreachableRomFS records')
        ranges.sort()
        if any(a[1]>b[0]for a,b in zip(ranges,ranges[1:])):raise ValueError('overlappingRomFS payloads')
        expected={v['path']:dict(bytes=v['bytes'],sha256=v['sha256'])for v in manifest['assets']}
        if actual!=expected:raise ValueError('embedded assets differ from curated manifest')
    if legacy_snapshot()!=manifest['legacy']:raise ValueError('legacy prototype/source instructions changed')
    result=dict(file=str(path.resolve()),bytes=size,sha256=digest(path),code_bytes=code,rodata_bytes=rodata,
                data_with_bss_bytes=data,bss_bytes=bss,mapped_page_bytes=sum((n+4095)&~4095 for n in(code,rodata,data)),
                relocations=reloc_entries,romfs_offset=romfs,embedded_assets=len(actual),asset_bytes=sum(v['bytes']for v in actual.values()),
                device_tested=False)
    print('3DSX_CONTENT_VERIFIED',len(actual),'assets;',size,'file bytes;',result['mapped_page_bytes'],'mapped segment bytes',flush=True)
    return result

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('path',type=Path,nargs='?',default=BUILD/'wandering-fighter.3dsx');args=parser.parse_args()
    result=verify(args.path,json.loads((args.path.parent/'assets-manifest.json').read_text()))
    (args.path.parent/'3dsx-verification.json').write_text(json.dumps(result,indent=2)+'\n')
