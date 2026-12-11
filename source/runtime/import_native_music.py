"""Read-only user WAV import; exact PCM8 samples, native rate, no resampling.

Writes a separate checked WFMUS02 bank, never the original audio or a3DSX.
"""
import argparse,hashlib,io,json,re,struct,wave,zlib
from pathlib import Path
from audio_timing import midi_duration

ROOT=Path(__file__).resolve().parents[1]
RATES=(8000,11025,16000,22050,32768,44100,48000)

def wav_pcm(data):
    with wave.open(io.BytesIO(data),'rb')as w:
        channels,rate,frames=w.getnchannels(),w.getframerate(),w.getnframes()
        if w.getcomptype()!='NONE' or w.getsampwidth()!=1 or channels not in(1,2)or rate not in RATES or not 0<frames<=rate*900:
            raise ValueError('expected bounded mono/stereo unsigned PCM8 WAV at a supported rate')
        pcm=w.readframes(frames)
        if len(pcm)!=frames*channels or w.readframes(1):raise ValueError('WAV sample length mismatch')
        return pcm,rate,channels,frames

def pack_pcm(pcm,rate,channels):
    if channels not in(1,2)or rate not in RATES or len(pcm)%channels:raise ValueError('invalid PCM shape')
    frames=len(pcm)//channels
    if not 0<frames<=rate*900:raise ValueError('PCM duration outside bounds')
    return frames

def encode(handle,pcm,rate,channels):
    if not 0<=handle<20:raise ValueError('invalid track handle')
    frames=pack_pcm(pcm,rate,channels);blocks=(frames+511)//512;stride=512*channels+4
    header=bytearray(64);struct.pack_into('<8s8I',header,0,b'WFMUS02\0',rate,handle,frames,512,stride,blocks,channels,8)
    struct.pack_into('<I',header,60,zlib.crc32(header[:60]));result=bytearray(header)
    for offset in range(0,len(pcm),512*channels):
        block=pcm[offset:offset+512*channels].ljust(512*channels,b'\x80')
        result.extend(block);result.extend(struct.pack('<I',zlib.crc32(block)))
    return bytes(result)

def decode(data):
    if len(data)<64:raise ValueError('truncated music header')
    magic,rate,handle,frames,block_frames,stride,blocks,channels,bits=struct.unpack_from('<8s8I',data)
    if (magic!=b'WFMUS02\0' or rate not in RATES or handle>=20 or not 0<frames<=rate*900 or
        channels not in(1,2)or bits!=8 or block_frames!=512 or stride!=512*channels+4 or
        blocks!=(frames+511)//512 or len(data)!=64+blocks*stride or any(data[40:60])or
        struct.unpack_from('<I',data,60)[0]!=zlib.crc32(data[:60])):raise ValueError('invalid music header/length')
    result=bytearray()
    for index in range(blocks):
        at=64+index*stride;block=data[at:at+stride-4]
        if struct.unpack_from('<I',data,at+stride-4)[0]!=zlib.crc32(block):raise ValueError('music block CRC mismatch')
        take=min(512,frames-index*512)*channels
        if any(value!=128 for value in block[take:]):raise ValueError('invalid final padding')
        result.extend(block[:take])
    return bytes(result),dict(handle=handle,rate=rate,channels=channels,frames=frames,blocks=blocks)

def discover(directory):
    found={}
    for path in Path(directory).iterdir():
        if not path.is_file()or path.suffix.lower()!='.wav':continue
        match=re.search(r'(?:^|-)music-(\d+)(?:-|\.)',path.name,re.I)
        if not match:raise ValueError('WAV filename has no unambiguous music ID: '+path.name)
        handle=int(match[1])
        if handle not in range(20)or handle in found:raise ValueError('duplicate/out-of-range music ID: '+path.name)
        found[handle]=path
    if set(found)!=set(range(20)):raise ValueError('expected all20 WAVs; missing '+str(sorted(set(range(20))-set(found))))
    return found

def prepare(directory,output):
    directory=Path(directory).resolve();output=Path(output).resolve();found=discover(directory)
    if output==directory or output==ROOT/'native/romfs/audio' or output.is_symlink():raise ValueError('unsafe output directory')
    payloads={};records=[]
    for handle,path in sorted(found.items()):
        data=path.read_bytes();pcm,rate,channels,frames=wav_pcm(data);encoded=encode(handle,pcm,rate,channels);back,info=decode(encoded)
        if back!=pcm:raise ValueError('PCM round-trip mismatch')
        seconds=float(midi_duration((ROOT/f'extracted/audio/music-{handle}.bin').read_bytes()))/1000
        name=f'music-{handle}.wfm';payloads[name]=encoded
        records.append(dict(**info,file=name,format='WFMUS02/PCM8',bytes=len(encoded),sha256=hashlib.sha256(encoded).hexdigest(),
            source_file=str(path),source_bytes=len(data),source_sha256=hashlib.sha256(data).hexdigest(),pcm_sha256=hashlib.sha256(pcm).hexdigest(),
            duration_seconds=frames/rate,original_midi_seconds=seconds,duration_delta_seconds=frames/rate-seconds))
    manifest=json.dumps(dict(format='WFMUS02/PCM8',tracks=records),indent=2)+'\n';payloads['music-manifest.json']=manifest.encode()
    for name,data in payloads.items():
        target=output/name
        if target.is_symlink()or(target.exists()and(not target.is_file()or target.read_bytes()!=data)):raise ValueError('output collision: '+str(target))
    output.mkdir(parents=True,exist_ok=True)
    for name,data in payloads.items():
        target=output/name
        if not target.exists():target.write_bytes(data)
        if target.read_bytes()!=data:raise ValueError('written import mismatch')
    print('IMPORTED',len(records),'PCM8 tracks;',sum(v['bytes']for v in records),'bytes; original WAVs untouched',flush=True)
    return records

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('directory',type=Path);p.add_argument('--output',type=Path,required=True);args=p.parse_args();prepare(args.directory,args.output)
