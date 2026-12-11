"""Private curated test assets, preserving all old release/source assets.

This prepares data, not a public release and not proof of device compatibility.
Only explicit runtime-required files enter ROMFS. Existing mismatched staged
files fail instead of deleting, silently mixing or overwriting them.
"""
import argparse,hashlib,json,shutil
from pathlib import Path
from prepare_native_compact_art import NAMES
from storage_art import pack,unpack
from import_native_music import decode as decode_music

ROOT=Path(__file__).resolve().parents[1]
NATIVE=ROOT/'native'
BUILD=NATIVE/'build-test-0.2'
BASELINE=('area1-grass-background','sky','hero','body','grass','grass-death','gold','revival','player-death')

def digest(path):
    with path.open('rb')as stream:return hashlib.file_digest(stream,'sha256').hexdigest()

def required_assets():
    names=[f'{n}.wfa'for n in NAMES]
    names+=[f'{n}-initial.bin'for n in NAMES if n not in('frontend','map','continue-menu')]
    names+=[f'{n}.rgba'for n in BASELINE]+['player-death-scene.bin']
    names+=[f'audio/sound-{i}.wav'for i in range(37)]+[f'audio/music-{i}.wfm'for i in range(20)]
    if len(names)!=120 or len(set(names))!=120:raise ValueError('invalid explicit runtime asset inventory')
    return sorted(names)

def legacy_snapshot():
    paths=['native/wandering-fighter.elf','native/wandering-fighter.3dsx','native/wandering-fighter.smdh',
           'dist/3ds/wandering-fighter/wandering-fighter.3dsx','dist/3ds/wandering-fighter/wandering-fighter.smdh',
           'dist/wandering-fighter-prototype-0.1.zip','INSTALL.txt','dist/INSTALL.txt']
    return {name:dict(bytes=(ROOT/name).stat().st_size,sha256=digest(ROOT/name),mtime_ns=(ROOT/name).stat().st_mtime_ns)for name in paths if(ROOT/name).is_file()}

def inventory():
    pinned={}
    for item in json.loads((ROOT/'analysis/native-compact-art-manifest.json').read_text()):
        pinned[item['name']+'.wfa']=(item['packed_bytes'],item['packed_sha256'])
    for file in('native-audio-assets.json','native-music-assets.json'):
        for item in json.loads((ROOT/'analysis'/file).read_text()):pinned['audio/'+item['file']]=(item['bytes'],item['sha256'])
    records=[]
    for name in required_assets():
        path=NATIVE/'romfs'/name
        if not path.is_file()or not path.stat().st_size:raise ValueError('missing runtime asset: '+name)
        size=path.stat().st_size;sha=digest(path)
        if name in pinned and pinned[name]!=(size,sha):raise ValueError('asset manifest mismatch: '+name)
        records.append(dict(path=name,bytes=size,sha256=sha))
    return records

def prepare(output=BUILD,version='0.2-test',compress_art=False,music_manifest=None):
    output=Path(output).resolve();assets=output/'romfs';records=inventory();expected={v['path']for v in records}
    payloads={};sources={}
    if music_manifest is not None:
        music_manifest=Path(music_manifest).resolve();tracks=json.loads(music_manifest.read_text())['tracks']
        if len(tracks)!=20 or {t['handle']for t in tracks}!=set(range(20)):raise ValueError('incomplete imported music manifest')
        by_path={r['path']:r for r in records}
        for track in tracks:
            name=f"music-{track['handle']}.wfm"
            if track['file']!=name or track['format']!='WFMUS02/PCM8':raise ValueError('invalid imported music name/format')
            source=music_manifest.parent/name;data=source.read_bytes();pcm,info=decode_music(data)
            if any(info[k]!=track[k]for k in info)or len(data)!=track['bytes']or hashlib.sha256(data).hexdigest()!=track['sha256']or hashlib.sha256(pcm).hexdigest()!=track['pcm_sha256']:raise ValueError('imported music mismatch')
            key='audio/'+name;record=by_path[key];record.update(previous_bytes=record['bytes'],previous_sha256=record['sha256'],storage='WFMUS02/PCM8',bytes=len(data),sha256=track['sha256'])
            sources[key]=source
    if compress_art:
        for record in records:
            if not record['path'].endswith('.wfa'):continue
            original=(NATIVE/'romfs'/record['path']).read_bytes();encoded=pack(original)
            if unpack(encoded)!=original:raise ValueError('storage round-trip mismatch')
            if len(encoded)>=len(original):continue
            record.update(source_bytes=record['bytes'],source_sha256=record['sha256'],storage='WFZART1/zlib',
                          bytes=len(encoded),sha256=hashlib.sha256(encoded).hexdigest())
            payloads[record['path']]=encoded
    if output in(ROOT,NATIVE,NATIVE/'romfs',ROOT/'dist')or output.is_symlink():raise ValueError('unsafe test staging root')
    if assets.exists():
        if assets.is_symlink()or any(p.is_symlink()for p in assets.rglob('*')):raise ValueError('symlink in staged assets')
        actual={p.relative_to(assets).as_posix()for p in assets.rglob('*')if p.is_file()}
        if actual-expected:raise ValueError('unexpected staged assets; use a fresh test directory')
    # Validate all collisions before the first copy. No recursive deletion.
    for record in records:
        path=assets/record['path']
        if path.exists()and(not path.is_file()or path.stat().st_size!=record['bytes']or digest(path)!=record['sha256']):
            raise ValueError('mismatched staged asset: '+record['path'])
    old=legacy_snapshot();output.mkdir(parents=True,exist_ok=True)
    for record in records:
        path=assets/record['path'];path.parent.mkdir(parents=True,exist_ok=True)
        if not path.exists():
            if record['path']in payloads:path.write_bytes(payloads[record['path']])
            else:shutil.copy2(sources.get(record['path'],NATIVE/'romfs'/record['path']),path)
        if digest(path)!=record['sha256']:raise ValueError('staged copy hash mismatch')
    manifest=dict(version=version,private=True,device_tested=False,assets=records,
                  asset_count=len(records),asset_bytes=sum(r['bytes']for r in records),legacy=old)
    target=output/'assets-manifest.json';encoded=json.dumps(manifest,indent=2)+'\n'
    if not target.exists()or target.read_text()!=encoded:target.write_text(encoded)
    if legacy_snapshot()!=old:raise ValueError('legacy release changed during staging')
    print('CURATED_ROMFS',len(records),'files;',manifest['asset_bytes'],'bytes; legacy unchanged',flush=True)
    return manifest

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=BUILD);parser.add_argument('--version',default='0.2-test');parser.add_argument('--compress-art',action='store_true');parser.add_argument('--music-manifest',type=Path);args=parser.parse_args();prepare(args.output,args.version,args.compress_art,args.music_manifest)
