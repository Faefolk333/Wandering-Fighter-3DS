#ifndef WF_AUDIO_COMMANDS_H
#define WF_AUDIO_COMMANDS_H
#include <stdbool.h>
#include <stddef.h>
/* A committed tick's event-order journal. Keep old trace metadata separately.
 * This lives inside the VM transaction: failed ticks never reach the device. */
#define WF_AUDIO_COMMAND_CAPACITY 96
typedef enum {WF_AUDIO_SAMPLE,WF_AUDIO_STOP_SAMPLES,WF_AUDIO_MUSIC,WF_AUDIO_STOP_MUSIC} WfAudioOp;
typedef struct {WfAudioOp op;int handle;unsigned flags,repeat;} WfAudioCommand;
typedef struct {WfAudioCommand items[WF_AUDIO_COMMAND_CAPACITY];size_t count;} WfAudioCommands;
static inline bool wf_audio_command(WfAudioCommands *c,WfAudioOp op,int handle,unsigned flags,unsigned repeat){
    if(!c||c->count>=WF_AUDIO_COMMAND_CAPACITY||(unsigned)op>WF_AUDIO_STOP_MUSIC)return false;
    if((op==WF_AUDIO_SAMPLE||op==WF_AUDIO_MUSIC)&&handle<0)return false;
    c->items[c->count++]=(WfAudioCommand){op,handle,flags,repeat};return true;
}
#endif
