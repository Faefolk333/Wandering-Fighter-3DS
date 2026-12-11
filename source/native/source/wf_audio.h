#ifndef WF_AUDIO_H
#define WF_AUDIO_H
#include <stdint.h>
#include "wf_audio_commands.h"
#define WF_AUDIO_SOUND_COUNT 37
#define WF_AUDIO_VOICES 32
#define WF_AUDIO_RATE 32768
#define WF_AUDIO_ASSET_LIMIT (1024u*1024u)
#define WF_AUDIO_BANK_LIMIT (4u*1024u*1024u)
typedef struct {const uint8_t *pcm;size_t bytes;uint32_t rate,frames;unsigned channels,bits;} WfPcm;
typedef struct {WfPcm sounds[WF_AUDIO_SOUND_COUNT];uint8_t *owned[WF_AUDIO_SOUND_COUNT];size_t bytes;} WfAudioBank;
typedef struct {int handle;uint64_t position;bool active;} WfAudioVoice;
typedef struct {WfAudioVoice voices[WF_AUDIO_VOICES];int music_handle;unsigned music_repeat;} WfAudioMixer;
/* Strict bounded PCM RIFF: uncompressed mono/stereo8/16-bit. Views borrow input.
 * Loader retains the37 original WAV files once; never touches the PC copy. */
bool wf_audio_wav(const uint8_t*,size_t,WfPcm*);
bool wf_audio_bank_load(WfAudioBank*,const char *directory);
void wf_audio_bank_free(WfAudioBank*);
void wf_audio_mixer_reset(WfAudioMixer*);
/* Validates the entire journal before mutation. Music requests are retained,
 * not synthesized here. Flags0/1 follow the declared silent-clock allocation
 * policy (first free channel, replace0 when full), not claimed Windows parity. */
bool wf_audio_apply(WfAudioMixer*,const WfAudioBank*,const WfAudioCommands*);
bool wf_audio_render(WfAudioMixer*,const WfAudioBank*,int16_t *stereo,size_t frames);
#endif
