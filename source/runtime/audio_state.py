"""Silent, bounded reference audio clock. Not a hardware audio backend."""
from fractions import Fraction

class AudioState:
    def __init__(self,catalog=None):
        self.catalog=catalog or {};self.samples=[None]*32;self.music=None

    def voice(self,kind,handle,now,loops):
        if loops not in (0,1):raise ValueError('audio repeat count needs original-runtime trace')
        item=self.catalog.get(f'{kind}-{handle}')
        if item is None:raise ValueError(f'missing audio duration: {kind}-{handle}')
        duration=Fraction(item['duration_ms_numerator'],item['duration_ms_denominator'])
        if duration<=0:raise ValueError('invalid audio duration')
        return (handle,None if loops==0 else now+duration)

    @staticmethod
    def active(voice,now):return voice is not None and (voice[1] is None or now<voice[1])

    def advance(self,now):
        self.samples=[v if self.active(v,now) else None for v in self.samples]
        if not self.active(self.music,now):self.music=None

    def play_sample(self,handle,now,flags=0):
        if flags:raise ValueError('sample flags need original-runtime trace')
        voice=self.voice('sound',handle,now,1);self.advance(now)
        channel=next((i for i,v in enumerate(self.samples) if v is None),0)
        self.samples[channel]=voice

    def play_music(self,handle,now,loops=1):self.music=self.voice('music',handle,now,loops)
    def sample_playing(self,handle,now):return any(v and v[0]==handle and self.active(v,now) for v in self.samples)
    def music_playing(self,handle,now):return self.active(self.music,now) and self.music[0]==handle
    def snapshot(self):return (self.samples[:],self.music)
    def restore(self,state):self.samples,self.music=state
