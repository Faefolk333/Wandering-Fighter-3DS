#ifndef WF_AUDIO_DEVICE_H
#define WF_AUDIO_DEVICE_H
#include "wf_audio.h"
typedef struct WfAudioDevice WfAudioDevice;
#define WF_AUDIO_STREAM_FRAMES 1024
#define WF_AUDIO_STREAM_BUFFERS 3
typedef enum {WF_SOUND_EFFECTS_READY,WF_SOUND_DISABLED,WF_SOUND_DSP_ERROR,WF_SOUND_BANK_ERROR,WF_SOUND_MEMORY_ERROR,WF_SOUND_COMMAND_ERROR,WF_SOUND_OUTPUT_ERROR,WF_SOUND_FULL_READY} WfSoundResult;
WfAudioDevice *wf_audio_device_open(const char *directory,WfSoundResult*);
bool wf_audio_device_submit(WfAudioDevice*,const WfAudioCommands*);
bool wf_audio_device_pump(WfAudioDevice*);
void wf_audio_device_reset(WfAudioDevice*);
/* Menu pause retains queued samples/stream position, unlike reset/stop. */
void wf_audio_device_pause(WfAudioDevice*,bool paused);
void wf_audio_device_close(WfAudioDevice*);
const char *wf_sound_result_name(WfSoundResult);
#endif
