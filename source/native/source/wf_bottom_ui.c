#include "wf_bottom_ui.h"
#include <stdio.h>
#include <string.h>
void wf_bottom_ui_init(WfBottomUi*u,bool saved){if(u)*u=(WfBottomUi){.mode=WF_UI_MENU,.selected=saved?0:1,.has_save=saved,.dirty=true};}
int wf_bottom_ui_event(WfBottomUi*u,int move,bool accept,bool back,bool touch,int x,int y){
    if(!u||move < -1||move>1)return WF_UI_NONE;
    if(u->mode==WF_UI_HIDDEN){if(touch){u->mode=WF_UI_MENU;u->selected=0;u->dirty=true;}return WF_UI_NONE;}
    if(u->mode==WF_UI_CONFIRM){if(back||(touch&&x>=20&&x<300&&y>=190&&y<230)){u->mode=WF_UI_MENU;u->dirty=true;return WF_UI_NONE;}if(accept||(touch&&x>=20&&x<300&&y>=130&&y<170))return WF_UI_NEW;return WF_UI_NONE;}
    if(move){u->selected=(u->selected+move+3)%3;u->dirty=true;}
    if(touch&&x>=20&&x<300){if(y>=70&&y<110)u->selected=0;else if(y>=130&&y<170)u->selected=1;else if(y>=190&&y<230)u->selected=2;else return WF_UI_NONE;accept=true;u->dirty=true;}
    if(back&&u->in_game){u->mode=WF_UI_HIDDEN;u->dirty=true;return WF_UI_CONTINUE;}
    if(!accept)return WF_UI_NONE;
    if(u->selected==0){if(!u->in_game&&!u->has_save)return WF_UI_NONE;return WF_UI_CONTINUE;}
    if(u->selected==1){if(u->has_save||u->in_game){u->mode=WF_UI_CONFIRM;u->dirty=true;return WF_UI_NONE;}return WF_UI_NEW;}
    return WF_UI_EXIT;
}

/* Five-column pixel capitals, drawn locally so the menu never depends on a
 * scene's sprite pack or the debug console's text cursor/palette. */
static const uint8_t letters[36][5]={
 {0x7e,9,9,9,0x7e},{0x7f,0x49,0x49,0x49,0x36},{0x3e,0x41,0x41,0x41,0x22},
 {0x7f,0x41,0x41,0x22,0x1c},{0x7f,0x49,0x49,0x49,0x41},{0x7f,9,9,9,1},
 {0x3e,0x41,0x49,0x49,0x7a},{0x7f,8,8,8,0x7f},{0x41,0x41,0x7f,0x41,0x41},
 {0x20,0x40,0x41,0x3f,1},{0x7f,8,0x14,0x22,0x41},{0x7f,0x40,0x40,0x40,0x40},
 {0x7f,2,0x0c,2,0x7f},{0x7f,4,8,0x10,0x7f},{0x3e,0x41,0x41,0x41,0x3e},
 {0x7f,9,9,9,6},{0x3e,0x41,0x51,0x21,0x5e},{0x7f,9,0x19,0x29,0x46},
 {0x46,0x49,0x49,0x49,0x31},{1,1,0x7f,1,1},{0x3f,0x40,0x40,0x40,0x3f},
 {0x1f,0x20,0x40,0x20,0x1f},{0x3f,0x40,0x38,0x40,0x3f},{0x63,0x14,8,0x14,0x63},
 {7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43},
 {0x3e,0x51,0x49,0x45,0x3e},{0,0x42,0x7f,0x40,0},{0x62,0x51,0x49,0x49,0x46},
 {0x22,0x41,0x49,0x49,0x36},{0x18,0x14,0x12,0x7f,0x10},{0x27,0x45,0x45,0x45,0x39},
 {0x3c,0x4a,0x49,0x49,0x30},{1,0x71,9,5,3},{0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1e}
};
#define BG UINT32_C(0x002800)
#define GOLD UINT32_C(0xffcb2c)
#define RED UINT32_C(0xc80500)
static void rect(uint8_t*p,int x,int y,int w,int h,uint32_t color){
    for(int py=y;py<y+h;py++)for(int px=x;px<x+w;px++)if(px>=0&&px<320&&py>=0&&py<240){size_t at=((size_t)py*320+px)*3;p[at]=(uint8_t)(color>>16);p[at+1]=(uint8_t)(color>>8);p[at+2]=(uint8_t)color;}
}
static void text(uint8_t*p,const char*s,int y,int scale,uint32_t color){
    int x=(320-((int)strlen(s)*6-1)*scale)/2;
    for(;*s;s++,x+=6*scale){unsigned char ch=(unsigned char)*s;if(ch>='a'&&ch<='z')ch-=32;const uint8_t*g=ch>='A'&&ch<='Z'?letters[ch-'A']:ch>='0'&&ch<='9'?letters[26+ch-'0']:NULL;
        for(int col=0;col<5;col++){unsigned bits=g?g[col]:ch=='-'?8:ch=='.'&&col==2?64:ch==':'&&col==2?0x24:ch=='/'?(unsigned)(1u<<(6-col)):ch=='!'&&col==2?0x5f:0;
            for(int row=0;row<7;row++)if(bits&(1u<<row))rect(p,x+col*scale,y+row*scale,scale,scale,color);
        }
    }
}
static void button(uint8_t*p,int y,const char*label,const char*hint,bool selected,bool enabled){
    uint32_t color=enabled?GOLD:RED;
    rect(p,20,y,280,1,selected?RED:color);rect(p,20,y+39,280,1,selected?RED:color);
    if(selected){rect(p,20,y,2,40,RED);rect(p,298,y,2,40,RED);rect(p,30,y+17,6,6,RED);rect(p,284,y+17,6,6,RED);}
    text(p,label,y+(hint?7:13),2,color);if(hint)text(p,hint,y+27,1,color);
}
void wf_bottom_ui_render(const WfBottomUi*u,const char*status,uint8_t p[320*240*3]){
    if(!u||!p)return;
    rect(p,0,0,320,240,BG);rect(p,7,7,306,1,GOLD);rect(p,7,232,306,1,GOLD);
    rect(p,7,7,1,226,GOLD);rect(p,312,7,1,226,GOLD);
    text(p,"0.2.11",10,1,RED);text(p,"WANDERING FIGHTER",22,2,GOLD);
    if(u->error){char message[48];text(p,"ACTION FAILED - SAVE KEPT",40,1,RED);if(u->error_scene>=0){snprintf(message,sizeof(message),"SCENE %d - RULE %d",u->error_scene,u->error_rule);text(p,message,52,1,GOLD);}else text(p,"PLEASE TRY AGAIN",52,1,GOLD);}
    else text(p,u->in_game?"PAUSED":"NEW NINTENDO 3DS",43,1,RED);
    if(u->mode==WF_UI_CONFIRM){text(p,"REPLACE YOUR CURRENT GAME?",84,1,GOLD);text(p,"THIS STARTS A NEW ADVENTURE",100,1,GOLD);button(p,130,"NEW GAME","A / TOUCH TO CONFIRM",true,true);button(p,190,"GO BACK","B / TOUCH TO CANCEL",false,true);}
    else{button(p,70,"CONTINUE",u->in_game?"RESUME ADVENTURE":u->has_save?"LOAD SAVED GAME":"NO SAVED GAME",u->selected==0,u->in_game||u->has_save);text(p,"D-PAD / A / TOUCH     B: BACK",117,1,GOLD);button(p,130,"NEW GAME",NULL,u->selected==1,true);button(p,190,"SAVE AND QUIT",NULL,u->selected==2,true);}
    /* Compact status stays above the final button, never over a touch target. */
    char message[48];snprintf(message,sizeof(message),"SAVE: %.30s",status?status:"DISABLED");text(p,message,180,1,GOLD);
}
void wf_bottom_ui_rgb565(const uint8_t p[320*240*3],uint16_t fb[320*240]){
    if(!p||!fb)return;
    for(int y=0;y<240;y++)for(int x=0;x<320;x++){
        const uint8_t*s=p+(y*320+x)*3;
        fb[x*240+239-y]=(uint16_t)((s[0]>>3)<<11|(s[1]>>2)<<5|(s[2]>>3));
    }
}
