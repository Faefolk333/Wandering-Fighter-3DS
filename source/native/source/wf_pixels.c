#include "wf_pixels.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#define MAX_BYTES (64u*1024u*1024u)
#define MAX_IMAGES 4096
#define MAX_OPEN 8
struct WfCompactArt {uint8_t *data;size_t size,rgba_bytes;unsigned images;const uint8_t *last;uint8_t row[4096*4];};
static WfCompactArt *opened[MAX_OPEN];
static uint32_t crc_table[256];static bool crc_ready;
static uint32_t read32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static unsigned read16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t crc(const uint8_t *data,size_t size){
    if(!crc_ready){for(unsigned i=0;i<256;i++){uint32_t n=i;for(unsigned bit=0;bit<8;bit++)n=(n>>1)^((n&1)?UINT32_C(0xedb88320):0);crc_table[i]=n;}crc_ready=true;}
    uint32_t value=UINT32_MAX;for(size_t i=0;i<size;i++)if(i<24||i>=28)value=crc_table[(value^data[i])&255]^(value>>8);return ~value;
}
static WfCompactArt *registered(const uint8_t *p){for(unsigned i=0;i<MAX_OPEN;i++)if((const uint8_t*)opened[i]==p&&p)return opened[i];return NULL;}
bool wf_pixels_compactable(const char *path){
    if(!path)return false;
    const char *base=path;for(const char *p=path;*p;p++)if(*p=='/'||*p=='\\')base=p+1;
    static const char *names[]={"tutorial","area1","area2a","area2b","area3","area4a","area4b","area4c","area5a","area5b","area6","area7a","area7b","area8a","area8b","area9a","area9b","area9c","area10a","area10b","area10c","area11a","area11b","area11c","area12","frontend","map","continue-menu"};
    for(size_t i=0;i<sizeof(names)/sizeof(names[0]);i++){size_t n=strlen(names[i]);if(!strncmp(base,names[i],n)&&!strcmp(base+n,".rgba"))return true;}return false;
}
static bool span(size_t offset,size_t length,size_t size){return offset<=size&&length<=size-offset;}
static bool valid(const uint8_t *d,size_t size,size_t expected){
    if(size<32||size>MAX_BYTES||!expected||expected>MAX_BYTES||memcmp(d,"WFART01\0",8)||read32(d+8)!=expected||!read32(d+12)||read32(d+12)>MAX_IMAGES||read32(d+16)!=size||read32(d+20)!=32||read32(d+28)||read32(d+24)!=crc(d,size))return false;
    unsigned images=read32(d+12);size_t physical=32+(size_t)images*32,logical=0;if(physical>size)return false;
    for(unsigned image=0;image<images;image++){
        const uint8_t *r=d+32+image*32;unsigned w=read32(r+4),h=read32(r+8),colors=read32(r+12),palette=read32(r+16),table=read32(r+20),rows=read32(r+24);
        if(read32(r)!=logical||!w||w>4096||!h||h>4096||colors>65536||read32(r+28)||!span(logical,(size_t)w*h*4,expected)||palette!=physical||!span(palette,(size_t)colors*4,size)||table!=palette+colors*4||!span(table,(size_t)(h+1)*4,size)||rows!=table+(h+1)*4||read32(d+table)!=rows)return false;
        for(unsigned color=1;color<colors;color++)if(read32(d+palette+color*4)<=read32(d+palette+(color-1)*4))return false;
        unsigned width=colors<=256?1:2;
        for(unsigned y=0;y<h;y++){
            unsigned start=read32(d+table+y*4),end=read32(d+table+(y+1)*4);if(start>=end||end>size)return false;
            const uint8_t *row=d+start;size_t bytes=end-start;unsigned mode=row[0];
            if(mode==2){if(colors||bytes!=1+(size_t)w*4)return false;}
            else if(!colors||mode>1)return false;
            else if(!mode){if(bytes!=1+(size_t)w*width)return false;for(unsigned x=0;x<w;x++)if((width==1?row[1+x]:read16(row+1+x*2))>=colors)return false;}
            else{
                if((bytes-1)%(2+width))return false;
                unsigned filled=0;
                for(size_t at=1;at<bytes;at+=2+width){unsigned run=read16(row+at),index=width==1?row[at+2]:read16(row+at+2);if(!run||run>w-filled||index>=colors)return false;filled+=run;}if(filled!=w)return false;
            }
        }
        physical=read32(d+table+h*4);logical+=(size_t)w*h*4;
    }
    return physical==size&&logical==expected;
}
void wf_pixels_free(uint8_t *p){
    WfCompactArt *a=registered(p);if(!a){free(p);return;}
    for(unsigned i=0;i<MAX_OPEN;i++)if(opened[i]==a)opened[i]=NULL;
    free(a->data);free(a);
}
/* Storage-only envelope: inflate once at a scene handoff, never per frame.
 * Keep the existing compact rows in RAM, not the much larger raw RGBA bank.
 * Stream input so a second whole compressed bank is not needed at peak. */
static bool read_bank(FILE *f,size_t file_bytes,uint8_t **data,size_t *size){
    uint8_t header[32];
    if(fread(header,1,sizeof(header),f)!=sizeof(header))return false;
    if(memcmp(header,"WFZART1\0",8)){
        if(fseek(f,0,SEEK_SET))return false;
        *size=file_bytes;*data=malloc(*size);
        return *data&&fread(*data,1,*size,f)==*size&&fgetc(f)==EOF&&!ferror(f);
    }
    size_t raw=read32(header+8),packed=read32(header+12);
    if(raw<32||raw>MAX_BYTES||packed<8||packed!=file_bytes-32||read32(header+24)||
       read32(header+28)!=(uint32_t)crc32(0,header,28))return false;
    *size=raw;*data=malloc(raw);if(!*data)return false;
    z_stream stream={0};if(inflateInit(&stream)!=Z_OK)return false;
    uint8_t input[4096];size_t remaining=packed;uLong checksum=crc32(0,NULL,0);
    stream.next_out=*data;stream.avail_out=(uInt)raw;int status=Z_OK;
    while(status==Z_OK){
        if(!stream.avail_in&&remaining){
            size_t n=remaining<sizeof(input)?remaining:sizeof(input);
            if(fread(input,1,n,f)!=n){status=Z_DATA_ERROR;break;}
            checksum=crc32(checksum,input,(uInt)n);remaining-=n;
            stream.next_in=input;stream.avail_in=(uInt)n;
        }
        uLong before_in=stream.total_in,before_out=stream.total_out;
        status=inflate(&stream,Z_NO_FLUSH);
        if(status==Z_OK&&stream.total_in==before_in&&stream.total_out==before_out){status=Z_DATA_ERROR;break;}
    }
    bool ok=status==Z_STREAM_END&&!remaining&&!stream.avail_in&&stream.total_in==packed&&
        stream.total_out==raw&&checksum==read32(header+20)&&
        (uint32_t)crc32(0,*data,(uInt)raw)==read32(header+16)&&fgetc(f)==EOF&&!ferror(f);
    if(inflateEnd(&stream)!=Z_OK)ok=false;
    return ok;
}
bool wf_pixels_load_compact(const char *rgba_path,uint8_t **dst,size_t expected){
    if(!dst||!wf_pixels_compactable(rgba_path)||strlen(rgba_path)>240||!expected||expected>MAX_BYTES)return false;
    unsigned slot=0;while(slot<MAX_OPEN&&opened[slot])slot++;if(slot==MAX_OPEN)return false;
    char path[256];size_t n=strlen(rgba_path);memcpy(path,rgba_path,n-5);memcpy(path+n-5,".wfa",5);FILE *f=fopen(path,"rb");if(!f)return false;
    if(fseek(f,0,SEEK_END)){fclose(f);return false;}long bytes=ftell(f);if(bytes<32||(size_t)bytes>MAX_BYTES||fseek(f,0,SEEK_SET)){fclose(f);return false;}
    WfCompactArt *a=calloc(1,sizeof(*a));size_t decoded=0;
    bool ok=a&&read_bank(f,(size_t)bytes,&a->data,&decoded)&&valid(a->data,decoded,expected);if(fclose(f))ok=false;
    if(!ok){if(a){free(a->data);free(a);}return false;}
    a->size=decoded;a->rgba_bytes=expected;a->images=read32(a->data+12);opened[slot]=a;wf_pixels_free(*dst);*dst=(uint8_t*)a;return true;
}
bool wf_pixels_view(const uint8_t *raw,size_t bytes,WfPixels *out){
    if(!raw||!bytes||!out)return false;
    WfCompactArt *art=registered(raw);if(art&&art->rgba_bytes!=bytes)return false;
    *out=(WfPixels){raw,art,bytes};return true;
}
static const uint8_t *record(WfCompactArt *art,size_t offset){
    if(art->last&&read32(art->last)==offset)return art->last;
    unsigned lo=0,hi=art->images;while(lo<hi){unsigned mid=lo+(hi-lo)/2;const uint8_t *r=art->data+32+mid*32;uint32_t found=read32(r);if(found<offset)lo=mid+1;else if(found>offset)hi=mid;else {art->last=r;return r;}}return NULL;
}
bool wf_pixels_sprite(const WfPixels *p,size_t offset,int w,int h){
    if(!p||!p->raw||w<=0||w>4096||h<=0||h>4096||!span(offset,(size_t)w*h*4,p->bytes))return false;
    if(registered(p->raw)!=p->art||(p->art&&p->bytes!=p->art->rgba_bytes))return false;
    if(!p->art)return true;
    const uint8_t *r=record(p->art,offset);return r&&read32(r+4)==(unsigned)w&&read32(r+8)==(unsigned)h;
}
const uint8_t *wf_pixels_row_span(const WfPixels *p,size_t offset,int w,int h,int y,int left,int count){
    if(y<0||y>=h||left<0||count<=0||left>w||count>w-left||!wf_pixels_sprite(p,offset,w,h))return NULL;
    if(!p->art)return p->raw+offset+((size_t)y*w+left)*4;
    WfCompactArt *a=p->art;const uint8_t *r=record(a,offset);unsigned colors=read32(r+12),palette=read32(r+16),table=read32(r+20);const uint8_t *row=a->data+read32(a->data+table+(unsigned)y*4);
    if(row[0]==2)return row+1+(size_t)left*4;
    unsigned width=colors<=256?1:2;
    if(!row[0])for(int x=0;x<count;x++){unsigned column=(unsigned)(left+x),index=width==1?row[1+column]:read16(row+1+column*2);memcpy(a->row+x*4,a->data+palette+index*4,4);}
    else {unsigned filled=0,end=(unsigned)(left+count);for(size_t at=1;filled<end;at+=2+width){unsigned run=read16(row+at),index=width==1?row[at+2]:read16(row+at+2);unsigned first=filled>(unsigned)left?filled:(unsigned)left,last=filled+run<end?filled+run:end;for(unsigned x=first;x<last;x++)memcpy(a->row+(x-(unsigned)left)*4,a->data+palette+index*4,4);filled+=run;}}
    return a->row;
}
const uint8_t *wf_pixels_row(const WfPixels *p,size_t offset,int w,int h,int y){return wf_pixels_row_span(p,offset,w,h,y,0,w);}
static bool overlaps(const void *a,size_t an,const void *b,size_t bn){uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;if(x>UINTPTR_MAX-an||y>UINTPTR_MAX-bn)return true;return x<y+bn&&y<x+an;}
bool wf_pixels_alias(const WfPixels *p,const uint8_t *out,size_t size){if(!p||!out||registered(p->raw)!=p->art||(p->art&&p->bytes!=p->art->rgba_bytes))return true;if(!p->art)return overlaps(p->raw,p->bytes,out,size);return overlaps(p->art,sizeof(*p->art),out,size)||overlaps(p->art->data,p->art->size,out,size);}
size_t wf_pixels_owned_bytes(void){size_t total=0;for(unsigned i=0;i<MAX_OPEN;i++)if(opened[i])total+=sizeof(*opened[i])+opened[i]->size;return total;}
size_t wf_pixels_open_count(void){size_t total=0;for(unsigned i=0;i<MAX_OPEN;i++)total+=opened[i]!=NULL;return total;}
