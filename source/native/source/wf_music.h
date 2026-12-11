#ifndef WF_MUSIC_H
#define WF_MUSIC_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#define WF_MUSIC_COUNT 20
#define WF_MUSIC_RATE 32768
#define WF_MUSIC_BLOCK_FRAMES 512
#define WF_MUSIC_BLOCK_BYTES 524
#define WF_MUSIC_HEADER_BYTES 64
#define WF_MUSIC_MAX_FRAMES (WF_MUSIC_RATE*900u)
#define WF_MUSIC_MAX_BLOCK_BYTES 1028
#define WF_MUSIC_IMA4 1u
#define WF_MUSIC_PCM8 2u
typedef struct {uint32_t handle,frames,blocks,rate,channels,block_bytes,format;} WfMusicInfo;
typedef struct {char directory[224];WfMusicInfo tracks[WF_MUSIC_COUNT];bool ready;} WfMusicBank;
typedef struct {FILE *file;WfMusicInfo info;int16_t pcm[WF_MUSIC_BLOCK_FRAMES*2];uint32_t position,block;unsigned offset;bool active,loop;} WfMusicPlayer;
/* V1 stereo32768 IMA4; V2 native-rate mono/stereo unsigned PCM8.
 * CRC32 per header/block, explicit LE fields and exact source frame counts.
 * No runtime soundfont or whole-track buffers on the console. */
bool wf_music_header(const uint8_t*,size_t,WfMusicInfo*);
void wf_music_write_header(uint8_t[WF_MUSIC_HEADER_BYTES],int,uint32_t);
/* V2 keeps supplied unsigned PCM8 samples at their native rate/channels.
 * The DSP music channel performs rate conversion separately from effects. */
bool wf_music_write_pcm8_header(uint8_t[64],int,uint32_t frames,uint32_t rate,unsigned channels);
bool wf_music_decode_pcm8(const uint8_t*,size_t,unsigned channels,int16_t[1024]);
bool wf_music_decode(const uint8_t*,size_t,int16_t[WF_MUSIC_BLOCK_FRAMES*2]);
bool wf_music_encode(const int16_t[WF_MUSIC_BLOCK_FRAMES*2],unsigned indices[2],uint8_t[WF_MUSIC_BLOCK_BYTES]);
bool wf_music_bank_open(WfMusicBank*,const char*);
bool wf_music_player_open(WfMusicPlayer*,const WfMusicBank*,int,bool);
void wf_music_player_stop(WfMusicPlayer*);
/* Adds streamed music to the existing effects output. On any block/read fault
 * caller must discard that whole output buffer and close/disable the device. */
bool wf_music_mix(WfMusicPlayer*,int16_t*,size_t);
#endif
