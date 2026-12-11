"""Stage the owner's37 original WAVs, unchanged; never build/package a3DSX."""
import hashlib,io,json,struct,wave
from pathlib import Path
from audio_timing import build_catalog
ROOT=Path(__file__).resolve().parents[1]
def validate_wav(data):
    if not 12<=len(data)<=1024*1024 or data[:4]!=b'RIFF' or data[8:12]!=b'WAVE' or struct.unpack_from('<I',data,4)[0]!=len(data)-8:
        raise ValueError('invalid RIFF length/header')
    offset=12;seen=set();pcm_bytes=0
    while offset<len(data):
        if len(data)-offset<8:raise ValueError('truncated chunk header')
        tag,length=struct.unpack_from('<4sI',data,offset);offset+=8
        if length>len(data)-offset:raise ValueError('truncated chunk payload')
        if tag in(b'fmt ',b'data'):
            if tag in seen:raise ValueError('duplicate audio chunk')
            seen.add(tag)
        if tag==b'fmt ':
            if length not in(16,18):raise ValueError('unsupported fmt extension')
            form,channels,rate,byte_rate,alignment,bits=struct.unpack_from('<HHIIHH',data,offset)
            if form!=1 or channels not in(1,2) or bits not in(8,16) or not 4000<=rate<=96000 or byte_rate!=rate*channels*(bits//8) or alignment!=channels*(bits//8):raise ValueError('unsupported/invalid PCM format')
            if length==18 and data[offset+16:offset+18]!=b'\0\0':raise ValueError('nonempty PCM extension')
        if tag==b'data':pcm_bytes=length
        offset+=length
        if length&1:
            if offset==len(data):
                if tag!=b'data':raise ValueError('missing interior chunk padding')
            else:offset+=1
    if seen!={b'fmt ',b'data'}:raise ValueError('missing audio chunks')
    if not pcm_bytes or pcm_bytes%alignment:raise ValueError('incomplete PCM frame')
    with wave.open(io.BytesIO(data),'rb')as wav:
        frames=wav.getnframes();raw=wav.readframes(frames)
        if not frames or len(raw)!=frames*wav.getnchannels()*wav.getsampwidth():raise ValueError('invalid PCM payload')
    return data
def prepare():
    catalog=build_catalog(ROOT/'extracted/audio')
    sources=[ROOT/f'extracted/audio/sound-{i}.bin' for i in range(37)]
    assets=[validate_wav(p.read_bytes()) for p in sources]
    if sum(map(len,assets))>4*1024*1024:raise ValueError('audio bank exceeds RAM budget')
    target=ROOT/'native/romfs/audio';target.mkdir(parents=True,exist_ok=True)
    manifest=[]
    for i,data in enumerate(assets):
        name=f'sound-{i}.wav';(target/name).write_bytes(data)
        manifest.append(dict(file=name,sha256=hashlib.sha256(data).hexdigest(),**catalog[f'sound-{i}']))
    (ROOT/'analysis/native-audio-assets.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
    print(f'Original WAVs staged unchanged: {len(assets)}; heap bytes: {sum(map(len,assets))}; MIDI tracks remain separate:20')
if __name__=='__main__':prepare()
