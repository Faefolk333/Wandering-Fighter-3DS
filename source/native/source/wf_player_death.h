#ifndef WF_PLAYER_DEATH_H
#define WF_PLAYER_DEATH_H
#include "wf_movement_game.h"
#include "wf_grass.h"
#include "wf_motion.h"
typedef struct {WfGrassSprite sprite;int ax,ay;} WfPlayerDeathSprite;
typedef enum {WF_PD_STOP_SAMPLES,WF_PD_PLAY_SAMPLE,WF_PD_STOP_MUSIC,WF_PD_PLAY_MUSIC} WfDeathAudioOp;
typedef struct {int op,handle;unsigned flags;} WfDeathAudio;
typedef struct {
    bool enabled,started,game_over;
    int camera_x,camera_y,pending_frame_handle;
    uint32_t random;
    uint64_t timers[4],serial;
    bool active[WF_VM_MAX_ENTITIES],visible[WF_VM_MAX_ENTITIES];
    uint64_t birth[WF_VM_MAX_ENTITIES];
    WfMotion motion[WF_VM_MAX_ENTITIES];
    WfGrassPart parts[WF_VM_MAX_ENTITIES];
    double fraction_x[WF_VM_MAX_ENTITIES],fraction_y[WF_VM_MAX_ENTITIES];
    WfDeathAudio audio[4];size_t audio_count;
} WfPlayerDeath;
/* Death-only projection; no debug fatality, scene reset or hardware playback. */
bool wf_player_death_init(WfPlayerDeath *death,const WfVm *vm);
bool wf_player_death_camera(WfPlayerDeath *death,int x,int y);
bool wf_player_death_step(WfMovementGame *game,WfPlayerDeath *death);
bool wf_player_death_advance(WfMovementGame *game,WfPlayerDeath *death);
const WfPlayerDeathSprite *wf_player_death_sprite(int image);
size_t wf_player_death_bytes(void);
#endif
