"""Read asset durations; no playback or guessed duration for unknown formats."""
import io
import struct
import wave
from fractions import Fraction


def wav_duration(data):
    with wave.open(io.BytesIO(data), 'rb') as audio:
        return Fraction(audio.getnframes()*1000, audio.getframerate())


def midi_duration(data):
    stream=io.BytesIO(data)
    def chunk():
        header=stream.read(8)
        if len(header)!=8:raise ValueError('truncated MIDI chunk')
        tag,size=struct.unpack('>4sI',header)
        payload=stream.read(size)
        if len(payload)!=size:raise ValueError('truncated MIDI payload')
        return tag,payload
    tag,header=chunk()
    if tag!=b'MThd' or len(header)!=6:raise ValueError('invalid MIDI header')
    form,count,division=struct.unpack('>HHH',header)
    if form not in (0,1) or count<1 or (form==0 and count!=1):
        raise ValueError('unsupported MIDI format')
    if not division or division&0x8000:raise ValueError('unsupported MIDI time division')
    tempos=[];end_tick=0
    for track_index in range(count):
        tag,track=chunk()
        if tag!=b'MTrk':raise ValueError('expected MIDI track')
        pos=0;tick=0;running=None;ended=False
        def take(n):
            nonlocal pos
            result=track[pos:pos+n];pos+=n
            if len(result)!=n:raise ValueError('truncated MIDI event')
            return result
        def variable():
            value=0
            for _ in range(4):
                byte=take(1)[0];value=(value<<7)|(byte&127)
                if not byte&128:return value
            raise ValueError('oversized MIDI variable integer')
        while pos<len(track):
            tick+=variable();status=take(1)[0]
            if status<128:
                if running is None:raise ValueError('missing MIDI running status')
                pos-=1;status=running
            if 0x80<=status<=0xef:
                running=status
                payload=take(1 if status>>4 in (0xc,0xd) else 2)
                if any(byte&128 for byte in payload):raise ValueError('invalid MIDI channel data')
            elif status==0xff:
                running=None;kind=take(1)[0];payload=take(variable())
                if kind==0x51:
                    if len(payload)!=3:raise ValueError('invalid MIDI tempo')
                    tempo=int.from_bytes(payload,'big')
                    if not tempo:raise ValueError('zero MIDI tempo')
                    tempos.append((tick,track_index,pos,tempo))
                elif kind==0x2f:
                    if payload or pos!=len(track):raise ValueError('invalid MIDI end of track')
                    ended=True;break
            elif status in (0xf0,0xf7):
                running=None;take(variable())
            else:raise ValueError('unsupported MIDI status')
        if not ended:raise ValueError('missing MIDI end of track')
        end_tick=max(end_tick,tick)
    if stream.read(1):raise ValueError('unexpected trailing MIDI data')
    elapsed=Fraction(0);previous=0;tempo=500000
    for tick,_,_,next_tempo in sorted(tempos):
        elapsed+=Fraction((tick-previous)*tempo,division*1000)
        previous=tick;tempo=next_tempo
    return elapsed+Fraction((end_tick-previous)*tempo,division*1000)


def build_catalog(folder):
    result={}
    for path in sorted(folder.glob('*.bin')):
        kind,handle=path.stem.split('-');data=path.read_bytes()
        if kind=='sound':duration=wav_duration(data)
        elif kind=='music':duration=midi_duration(data)
        else:raise ValueError('unknown audio asset '+path.name)
        result[path.stem]={'handle':int(handle),'kind':kind,
                           'duration_ms_numerator':duration.numerator,
                           'duration_ms_denominator':duration.denominator,
                           'duration_ms':float(duration),'bytes':len(data)}
    return result


if __name__=='__main__':
    import json
    from pathlib import Path
    root=Path(__file__).resolve().parents[1]
    catalog=build_catalog(root/'extracted'/'audio')
    (root/'analysis'/'audio-timing.json').write_text(json.dumps(catalog,indent=2),encoding='utf-8')
    print('Validated audio durations:',len(catalog),'assets')
