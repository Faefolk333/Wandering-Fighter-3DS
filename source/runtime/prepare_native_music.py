"""Offline original-MIDI synthesis; bounded block streams, never a3DSX build."""
import argparse,hashlib,json,subprocess
from fractions import Fraction
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from audio_timing import midi_duration
ROOT=Path(__file__).resolve().parents[1]
FLUID=ROOT/'vendor/FluidSynth-2.6.1/runtime/fluidsynth-v2.6.1-win10-x64-cpp11/bin/fluidsynth.exe'
FONT=ROOT/'vendor/GeneralUser-GS/GeneralUser-GS.sf2'
FONT_HASH='9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe'
FLUID_HASH='fab7a2e4b85675b66970f97a39bbc239729c5e0f237198b5922a6a73cbc8677c'
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def frame_count(data):
    seconds=midi_duration(data)/1000;frames=seconds*32768
    return (frames.numerator+frames.denominator-1)//frames.denominator
def command(args):
    run=subprocess.run([str(v)for v in args],cwd=ROOT,capture_output=True,text=True)
    if run.returncode:raise RuntimeError(' '.join(map(str,args))+'\n'+run.stdout+run.stderr)
    return run.stdout+run.stderr
def diagnostics(log,handle):
    warnings=[line for line in log.splitlines()if 'warning:'in line.lower()]
    allowed='Instrument not found on channel 9 [bank=255 prog=0], substituted [bank=128 prog=0]'
    if any(handle!=1 or allowed not in line for line in warnings)or any(word in log.lower()for word in('error:','failed to')):raise ValueError(f'unexpected synthesis diagnostic: {handle}: {log}')
    return warnings
def audit_existing():
    path=ROOT/'analysis/native-music-assets.json';original_text=path.read_text();manifest=json.loads(original_text)
    for item in manifest:
        handle=item['handle'];data=(ROOT/f'extracted/audio/music-{handle}.bin').read_bytes()
        if item['midi_sha256']!=hashlib.sha256(data).hexdigest()or item['frames']!=frame_count(data)or item['sha256']!=digest(ROOT/'native/romfs/audio'/item['file']):raise ValueError('existing music manifest mismatch')
        item['warnings']=diagnostics((ROOT/f'analysis/music-build/music-{handle}.log').read_text(encoding='utf-8'),handle)
    updated=json.dumps(manifest,indent=2)
    if updated!=original_text:path.write_text(updated,encoding='utf-8')
    print('MUSIC existing asset/log audit PASS',len(manifest),flush=True)
def prepare(handles,jobs):
    if not handles or len(set(handles))!=len(handles)or any(not 0<=h<20 for h in handles):raise ValueError('unknown/duplicate MIDI handles')
    if digest(FONT)!=FONT_HASH or digest(ROOT/'vendor/FluidSynth-2.6.1/official-win64.zip')!=FLUID_HASH:raise ValueError('synthesis dependency checksum mismatch')
    pack=ROOT/'native/tests/music_pack.exe'
    if not pack.is_file():raise ValueError('compile the portable music_pack helper first')
    cache=ROOT/'analysis/music-build';cache.mkdir(exist_ok=True)
    # Never inherit a user's/system FluidSynth config during an offline build.
    config=cache/'empty-fluidsynth.cfg';config.write_text('# Explicit empty private-port rendering config\n',encoding='utf-8')
    target=ROOT/'native/romfs/audio';target.mkdir(exist_ok=True)
    manifest_path=ROOT/'analysis/native-music-assets.json'
    manifest={int(v['handle']):v for v in json.loads(manifest_path.read_text())}if manifest_path.exists()else {}
    def track(handle):
        original=ROOT/f'extracted/audio/music-{handle}.bin';data=original.read_bytes();frames=frame_count(data)
        midi=cache/f'music-{handle}.mid';midi.write_bytes(data)
        raw=cache/f'music-{handle}.pcm';log=command([FLUID,'-ni','-f',config,'-F',raw,'-T','raw','-O','s16','-E','little','-r','32768','-g','0.2','-R','yes','-C','yes','-o','player.timing-source=sample',FONT,midi])
        (cache/f'music-{handle}.log').write_text(log,encoding='utf-8')
        warnings=diagnostics(log,handle)
        if raw.stat().st_size<frames*4:raise ValueError(f'FluidSynth ended before original EOT: {handle}')
        tmp=target/f'music-{handle}.wfm.tmp';final=target/f'music-{handle}.wfm'
        command([pack,raw,tmp,handle,frames]);expected=64+((frames+511)//512)*524
        if tmp.stat().st_size!=expected:raise ValueError('packed music length mismatch')
        tmp.replace(final)
        item=dict(handle=handle,file=final.name,midi_sha256=hashlib.sha256(data).hexdigest(),frames=frames,rate=32768,bytes=expected,sha256=digest(final),raw_bytes=raw.stat().st_size,font_sha256=FONT_HASH,warnings=warnings,renderer='FluidSynth2.6.1 / GeneralUserGS2.0.3 / stereo32768 / gain0.2 / reverb+chorus / exact MIDI EOT / IMA4')
        print(f'MUSIC {handle:02} READY: {frames} frames; {expected} streamed bytes',flush=True);return item
    with ThreadPoolExecutor(max_workers=jobs)as pool:
        for item in pool.map(track,handles):manifest[item['handle']]=item
    manifest_path.write_text(json.dumps([manifest[h]for h in sorted(manifest)],indent=2),encoding='utf-8')
    print('MUSIC_TRACKS',len(manifest),'STREAM_BYTES',sum(v['bytes']for v in manifest.values()),flush=True)
if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--handles',type=int,nargs='+',default=list(range(20)));parser.add_argument('--jobs',type=int,default=2);parser.add_argument('--audit-existing',action='store_true');args=parser.parse_args()
    if not 1<=args.jobs<=4:parser.error('jobs must be1..4')
    if args.audit_existing:audit_existing()
    else:prepare(args.handles,args.jobs)
