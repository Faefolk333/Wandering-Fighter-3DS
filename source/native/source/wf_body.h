#ifndef WF_BODY_H
#define WF_BODY_H
#include "wf_animation.h"
#include "wf_events.h"
typedef struct {WfAnimationState animation;double x,y;int image;} WfBodyPart;
#define WF_BODY_PARTS 5
#define WF_BODY_RENDER_PARTS 4
#define WF_BODY_RULE_CAPACITY 640
typedef struct {WfBodyPart parts[WF_BODY_PARTS];bool previous[WF_BODY_RULE_CAPACITY];} WfBody;
typedef struct {int id,w,h,hx,hy,offset,ax,ay,mask_offset;} BodySprite;
void wf_body_init(WfBody *body);
bool wf_body_prime(WfBody *body); /* resolve first images without a clock tick */
bool wf_body_step(WfBody *body,const WfVm *vm);
bool wf_body_rules(WfBody *body,const WfVm *vm);
bool wf_body_hitbox(WfBody *body,const WfVm *vm);
bool wf_body_advance(WfBody *body);
const BodySprite *wf_body_sprite(int image);
size_t wf_body_bytes(void);
/* Current frame's original alpha silhouette in unscaled world coordinates. */
bool wf_body_mask(const WfBody *body,int part,WfMask *mask);
#endif
