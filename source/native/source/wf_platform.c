#include "wf_platform.h"
#include <string.h>
static bool owns_display(const WfPlatform*p){return !p->background&&!p->sleeping&&aptIsActive()&&gspHasGpuRight();}
static void release_lcd(WfPlatform*p){
    if(!p->lcd)return;
    /* Restore before APT releases GSP rights, never while HOME owns them. */
    if(owns_display(p))GSPLCD_PowerOnBacklight(GSPLCD_SCREEN_BOTTOM);
    gspLcdExit();p->lcd=false;p->known=false;
}
static void platform_hook(APT_HookType event,void*param){
    WfPlatform*p=param;
    switch(event){
    case APTHOOK_ONSUSPEND:release_lcd(p);p->background=true;break;
    case APTHOOK_ONSLEEP:release_lcd(p);p->sleeping=true;break;
    case APTHOOK_ONRESTORE:p->background=false;p->known=false;p->restored=true;break;
    case APTHOOK_ONWAKEUP:p->sleeping=false;p->known=false;p->restored=true;break;
    case APTHOOK_ONEXIT:release_lcd(p);p->background=true;break;
    default:break;
    }
}
void wf_platform_init(WfPlatform*p){
    memset(p,0,sizeof(*p));p->bottom_visible=true;
    aptHook(&p->hook,platform_hook,p);p->hooked=true;
    wf_platform_bottom(p,true);
}
bool wf_platform_bottom(WfPlatform*p,bool visible){
    if(!p||!owns_display(p))return false;
    if(!p->lcd){p->lcd=R_SUCCEEDED(gspLcdInit());p->known=false;}
    if(!p->lcd)return false;
    if(p->known&&p->bottom_visible==visible)return true;
    Result result=visible?GSPLCD_PowerOnBacklight(GSPLCD_SCREEN_BOTTOM):GSPLCD_PowerOffBacklight(GSPLCD_SCREEN_BOTTOM);
    if(R_FAILED(result)){p->known=false;return false;}
    p->known=true;p->bottom_visible=visible;return true;
}
bool wf_platform_take_restore(WfPlatform*p){
    if(!p||!p->restored||!owns_display(p))return false;
    p->restored=false;return true;
}
void wf_platform_exit(WfPlatform*p){
    if(!p)return;
    /* No cookie may refer to main's stack after it returns. */
    if(p->hooked){aptUnhook(&p->hook);p->hooked=false;}
    release_lcd(p);
}
