#ifndef WF_PLATFORM_H
#define WF_PLATFORM_H
#include <stdbool.h>
#ifdef WF_PLATFORM_TEST
#include "../tests/platform_3ds_stub.h"
#else
#include <3ds.h>
#endif
/* APT owns the displays while HOME/sleep is active. Hooks do not run
 * gameplay, file I/O or DSP commands; libctru handles DSP sleep/wake. */
typedef struct {
    aptHookCookie hook;
    bool hooked,lcd,known,bottom_visible,background,sleeping,restored;
} WfPlatform;
void wf_platform_init(WfPlatform*);
bool wf_platform_bottom(WfPlatform*,bool visible);
bool wf_platform_take_restore(WfPlatform*);
void wf_platform_exit(WfPlatform*);
#endif
