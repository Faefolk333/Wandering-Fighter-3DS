#include "wf_area4.h"
#include "wf_frontend.h"
#include "wf_scene_flow.h"
#define TRACE_SCENE_PATH "romfs/area4a-initial.bin"
#define TRACE_GROUP_COUNT 22
#define TRACE_CAPACITY 512
#define TRACE_INK_STATE
#define TRACE_HELD_KEYS
#define TRACE_NEW_GAME
#define TRACE_MAP_LOCATION 4
#define TUTORIAL_PLAY
#define wf_tutorial_enter wf_area4a_enter
#define wf_tutorial_play_tick wf_area4a_play_tick
#define wf_tutorial_full_camera wf_area4a_full_camera
#define wf_tutorial_camera wf_area4a_camera
#define wf_tutorial_free wf_area4a_free
#include "tutorial_full_trace.c"
