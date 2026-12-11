#include "wf_collision.h"

static bool valid(const WfMask *m) {
    return m && m->pixels && m->width>0 && m->height>0 &&
           m->stride>=((size_t)m->width+7)/8;
}
static unsigned bits(const WfMask *m,int x,int y,int count) {
    const uint8_t *row=m->pixels+(size_t)y*m->stride;
    size_t byte=(size_t)x/8;int shift=x&7;
    unsigned value=row[byte]>>shift;
    if(shift+count>8 && byte+1<((size_t)m->width+7)/8)
        value|=(unsigned)row[byte+1]<<(8-shift);
    return value&((1u<<count)-1);
}
bool wf_masks_overlap(const WfMask *a,const WfMask *b) {
    if(!valid(a) || !valid(b))return false;
    int64_t left=a->x>b->x?a->x:b->x,top=a->y>b->y?a->y:b->y;
    int64_t ar=(int64_t)a->x+a->width,br=(int64_t)b->x+b->width;
    int64_t ab=(int64_t)a->y+a->height,bb=(int64_t)b->y+b->height;
    int64_t right=ar<br?ar:br,bottom=ab<bb?ab:bb;
    if(left>=right || top>=bottom)return false;
    for(int64_t y=top;y<bottom;y++) {
        for(int64_t x=left;x<right;x+=8) {
            int count=right-x<8?(int)(right-x):8;
            if(bits(a,(int)(x-a->x),(int)(y-a->y),count)&
               bits(b,(int)(x-b->x),(int)(y-b->y),count))return true;
        }
    }
    return false;
}
