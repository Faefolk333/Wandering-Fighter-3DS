#ifndef WF_VIEWPORT_H
#define WF_VIEWPORT_H
#define WF_GAME_WIDTH 320
#define WF_GAME_HEIGHT 200
#define WF_SCREEN_WIDTH 400
#define WF_SCREEN_HEIGHT 240

/* Presentation only: never scale physics positions or collision masks. */
static inline int wf_game_x(int screen_x){return screen_x*WF_GAME_WIDTH/WF_SCREEN_WIDTH;}
static inline int wf_game_y(int screen_y){return screen_y*WF_GAME_HEIGHT/WF_SCREEN_HEIGHT;}
static inline int wf_screen_edge(int coordinate,int game_size,int screen_size){
    /* ceil division for positive and negative coordinates */
    int value=coordinate*screen_size;
    return value>=0?(value+game_size-1)/game_size:value/game_size;
}
#endif
