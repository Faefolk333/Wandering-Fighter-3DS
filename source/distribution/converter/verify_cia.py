"""Read-only, bounded check of the single-content unencrypted CIA we create.

Homebrew ticket/TMD signatures are not Nintendo signatures. Content hashing
and exact asset comparison are independent of ctrtool's process exit status.
"""
import hashlib,json,struct
from pathlib import Path

def verify(path,manifest,banner,icon):
    path=Path(path);total=path.stat().st_size
    with path.open('rb')as f:
        def read(at,n):
            if at<0 or n<0 or at>total-n:raise ValueError('CIA span outside file')
            f.seek(at);data=f.read(n)
            if len(data)!=n:raise ValueError('CIA truncated')
            return data
        def align(n):return(n+63)&~63
        header,kind,version,cert,ticket,tmd,meta,content=struct.unpack('<IHH4IQ',read(0,32))
        if header!=0x2020 or kind or version or not content or content>512*1024**2:raise ValueError('Unsupported personal CIA header')
        at=align(header);at=align(at+cert);ticket_at=at;at=align(at+ticket);tmd_at=at;at=align(at+tmd);start=at
        if start>total-content or align(start+content)>total:raise ValueError('Truncated CIA content')
        n=read(start,512)
        if n[0x100:0x104]!=b'NCCH'or struct.unpack_from('<I',n,0x104)[0]*512!=content:raise ValueError('Expected exactly one complete NCCH')
        title=struct.unpack_from('<Q',n,0x118)[0]
        if title!=0x000400000f7a5100:raise ValueError('Unexpected personal title ID')
        if title.to_bytes(8,'big')not in read(ticket_at,ticket)or title.to_bytes(8,'big')not in read(tmd_at,tmd):raise ValueError('Ticket/TMD title mismatch')
        digest=hashlib.sha256();f.seek(start);remaining=content
        while remaining:
            block=f.read(min(remaining,1024*1024))
            if not block:raise ValueError('CIA changed/truncated during validation')
            digest.update(block);remaining-=len(block)
        if digest.digest()not in read(tmd_at,tmd):raise ValueError('TMD content hash mismatch')
        def section(offset):
            begin,size,hashed=struct.unpack_from('<III',n,offset);begin*=512;size*=512;hashed*=512
            if not begin or not size or begin>content-size or hashed>size:raise ValueError('Invalid NCCH section span')
            return start+begin,size,hashed
        exefs,exefs_size,exefs_hash=section(0x1a0);romfs,romfs_size,romfs_hash=section(0x1b0)
        if hashlib.sha256(read(exefs,exefs_hash)).digest()!=n[0x1c0:0x1e0]or hashlib.sha256(read(romfs,romfs_hash)).digest()!=n[0x1e0:0x200]:raise ValueError('NCCH section hash mismatch')
        exheader_size=struct.unpack_from('<I',n,0x180)[0]
        if exheader_size!=0x400 or hashlib.sha256(read(start+512,exheader_size)).digest()!=n[0x160:0x180]:raise ValueError('Extended header mismatch')
        h=read(exefs,512);found={}
        for i in range(10):
            entry=h[i*16:i*16+16];name=entry[:8].rstrip(b'\0').decode('ascii');offset,size=struct.unpack_from('<II',entry,8)
            if not name:continue
            if name in found or offset>exefs_size-512-size:raise ValueError('Invalid ExeFS entry')
            data=read(exefs+512+offset,size)
            if hashlib.sha256(data).digest()!=h[0x1e0-i*32:0x200-i*32]:raise ValueError('ExeFS payload hash mismatch')
            found[name]=data
        if found.get('banner')!=Path(banner).read_bytes()or found.get('icon')!=Path(icon).read_bytes()or not found.get('.code'):raise ValueError('CIA branding or code mismatch')
        # makerom1.8.4 stores level3 before its hash levels, at a 4KiB boundary.
        if read(romfs,4)!=b'IVFC':raise ValueError('Expected IVFC RomFS')
        raw=romfs+4096;fields=struct.unpack('<10I',read(raw,40));_,dh,dh_size,dt,dt_size,fh,fh_size,ft,ft_size,payload=fields
        if fields[0]!=40 or (dh,dt,fh,ft,payload)!=(40,dh+dh_size,dt+dt_size,fh+fh_size,ft+ft_size)or payload>romfs_size-4096:raise ValueError('Unsupported raw RomFS layout')
        def records(data,fmt,fixed):
            records={};pos=0
            while pos<len(data):
                if pos>len(data)-fixed:raise ValueError('RomFS record truncated')
                values=struct.unpack_from(fmt,data,pos);length=values[-1]
                if length%2 or length>512 or pos+fixed+length>len(data):raise ValueError('RomFS name span invalid')
                name=data[pos+fixed:pos+fixed+length].decode('utf-16-le')
                if '/'in name or '\\'in name or name in('.','..'):raise ValueError('Unsafe RomFS name')
                records[pos]=(values,name);pos=(pos+fixed+length+3)&~3
            return records
        dirs=records(read(raw+dt,dt_size),'<6I',24);files=records(read(raw+ft,ft_size),'<IIQQII',32);seen_dirs=set();seen_files=set();actual={}
        def walk(index,parent,prefix):
            if index not in dirs or index in seen_dirs:raise ValueError('RomFS directory cycle')
            seen_dirs.add(index);v,name=dirs[index]
            if v[0]!=parent:raise ValueError('RomFS parent mismatch')
            base=(prefix+'/'+name).strip('/');child=v[2];file=v[3]
            while file!=0xffffffff:
                if file not in files or file in seen_files:raise ValueError('RomFS file cycle')
                seen_files.add(file);fv,name=files[file];key=(base+'/'+name).strip('/')
                if fv[0]!=index or key in actual or fv[2]>romfs_size-4096-payload-fv[3]:raise ValueError('Invalid RomFS file span')
                data=read(raw+payload+fv[2],fv[3]);actual[key]=(len(data),hashlib.sha256(data).hexdigest());file=fv[1]
            while child!=0xffffffff:walk(child,index,base);child=dirs[child][0][1]
        walk(0,0,'')
        expected={a['path']:(a['bytes'],a['sha256'])for a in manifest['assets']}
        if actual!=expected or seen_dirs!=set(dirs)or seen_files!=set(files):raise ValueError('CIA assets differ from freshly generated manifest')
    return dict(title_id=f'{title:016x}',content_hash_verified=True,embedded_assets=len(actual),branding_equal=True,exefs_payload_hashes_verified=True,nintendo_ticket_signature=False,device_tested=False)

if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser();p.add_argument('cia',type=Path);p.add_argument('manifest',type=Path);p.add_argument('banner',type=Path);p.add_argument('icon',type=Path);a=p.parse_args();print(json.dumps(verify(a.cia,json.loads(a.manifest.read_text()),a.banner,a.icon),indent=2))
