#define _POSIX_C_SOURCE 200809L
#include "wf_resume.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <zlib.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
static WfDiskResult read_slot(const char *path,WfResumeState*out,uint64_t*sequence,uint32_t*crc){
    errno=0;FILE*f=fopen(path,"rb");if(!f)return errno==ENOENT?WF_DISK_EMPTY:WF_DISK_IO_ERROR;
    bool ok=!fseek(f,0,SEEK_END);long n=ok?ftell(f):-1;ok=ok&&n>=48&&(unsigned long)n<=WF_RESUME_MAX_BYTES&&!fseek(f,0,SEEK_SET);
    uint8_t*data=ok?malloc((size_t)n):NULL;ok=ok&&data&&fread(data,1,(size_t)n,f)==(size_t)n&&fgetc(f)==EOF&&!ferror(f);if(fclose(f))ok=false;
    bool newer=false;if(ok&&!memcmp(data,"WFRUN",5)){uint32_t version=(uint32_t)data[8]|(uint32_t)data[9]<<8|(uint32_t)data[10]<<16|(uint32_t)data[11]<<24;uint32_t header_crc=(uint32_t)data[44]|(uint32_t)data[45]<<8|(uint32_t)data[46]<<16|(uint32_t)data[47]<<24;newer=(memcmp(data,"WFRUN01\0",8)||version!=1)&&header_crc==(uint32_t)crc32(0,data,44);}
    WfDiskResult result=newer?WF_DISK_READ_ONLY:ok&&wf_resume_decode(data,(size_t)n,out,sequence)?WF_DISK_LOADED:WF_DISK_CORRUPT;if(result==WF_DISK_LOADED&&crc)*crc=(uint32_t)crc32(0,data,(uInt)n);free(data);return result;
}
WfDiskResult wf_resume_disk_open(WfResumeDisk*d,const char*directory,WfResumeState*out){
    if(!d||!directory||!out)return WF_DISK_INVALID;
    WfResumeDisk next={.active=-1};for(int i=0;i<2;i++){int n=snprintf(next.paths[i],256,"%s/resume-%c.wfr",directory,'a'+i);if(n<0||n>=256)return WF_DISK_INVALID;}
    WfResumeState *candidate=calloc(1,sizeof(*candidate)),*best=calloc(1,sizeof(*best));if(!candidate||!best){free(candidate);free(best);return WF_DISK_IO_ERROR;}
    WfDiskResult states[2];uint64_t seq=0;uint32_t crc=0;
    for(int i=0;i<2;i++){
        states[i]=read_slot(next.paths[i],candidate,&seq,&crc);
        if(states[i]==WF_DISK_LOADED&&(next.active<0||seq>next.sequence)){wf_resume_free(best);*best=*candidate;memset(candidate,0,sizeof(*candidate));next.active=i;next.sequence=seq;next.committed_crc=crc;}
        else if(states[i]==WF_DISK_LOADED&&seq==next.sequence){
            /* Same generation in two files is never produced by our writer.
             * Protect both rather than guessing which run the user intended. */
            wf_resume_free(candidate);wf_resume_free(best);free(candidate);free(best);next.status=WF_DISK_CONFLICT;*d=next;return next.status;
        }
        wf_resume_free(candidate);
    }
    next.status=next.active>=0?(states[1-next.active]==WF_DISK_CORRUPT?WF_DISK_RECOVERED:states[1-next.active]==WF_DISK_IO_ERROR?WF_DISK_READ_ONLY:WF_DISK_LOADED):states[0]==WF_DISK_EMPTY&&states[1]==WF_DISK_EMPTY?WF_DISK_EMPTY:states[0]==WF_DISK_IO_ERROR||states[1]==WF_DISK_IO_ERROR?WF_DISK_IO_ERROR:WF_DISK_CORRUPT;
    if(states[0]==WF_DISK_READ_ONLY||states[1]==WF_DISK_READ_ONLY)next.status=WF_DISK_READ_ONLY;
    next.ready=next.status==WF_DISK_LOADED||next.status==WF_DISK_RECOVERED||next.status==WF_DISK_EMPTY;
    if(next.active>=0){wf_resume_free(out);*out=*best;memset(best,0,sizeof(*best));}
    wf_resume_free(best);free(best);free(candidate);*d=next;return next.status;
}
WfDiskResult wf_resume_disk_save(WfResumeDisk*d,int kind,const WfTutorial*t,const WfSceneGlobals*g,const WfSaveStore*store,uint64_t now){
    if(!d||!d->ready)return WF_DISK_DISABLED;
    if(d->active < -1||d->active>1||(d->active>=0&&!d->sequence)||(d->active<0&&d->sequence)||!d->paths[0][0]||!d->paths[1][0]||!memchr(d->paths[0],0,256)||!memchr(d->paths[1],0,256))return d->status=WF_DISK_INVALID;
    if(d->sequence==UINT64_MAX)return d->status=WF_DISK_SEQUENCE_FULL;
    /* Check both current generations before overwriting the inactive slot.
     * A different launcher/process changing this run is a protected conflict. */
    WfResumeState*check=calloc(1,sizeof(*check));if(!check)return d->status=WF_DISK_IO_ERROR;
    uint64_t seq=0;uint32_t crc=0;WfDiskResult a=read_slot(d->paths[d->active<0?0:d->active],check,&seq,&crc);wf_resume_free(check);
    bool own_attempt=d->attempted&&((a==WF_DISK_LOADED&&seq==d->sequence+1&&crc==d->attempted_crc)||a==WF_DISK_CORRUPT);
    bool conflict=d->active>=0?(a!=WF_DISK_LOADED||seq!=d->sequence||crc!=d->committed_crc):(a!=WF_DISK_EMPTY&&!own_attempt);
    int target=d->active==0?1:0;WfDiskResult b=read_slot(d->paths[d->active<0?1:target],check,&seq,&crc);wf_resume_free(check);
    own_attempt=d->attempted&&b==WF_DISK_LOADED&&seq==d->sequence+1&&crc==d->attempted_crc;
    conflict|=d->active<0?b!=WF_DISK_EMPTY:b==WF_DISK_LOADED&&seq>=d->sequence&&!own_attempt;
    if(a==WF_DISK_IO_ERROR||b==WF_DISK_IO_ERROR){free(check);return d->status=WF_DISK_IO_ERROR;}
    if(a==WF_DISK_READ_ONLY||b==WF_DISK_READ_ONLY){free(check);d->ready=false;return d->status=WF_DISK_READ_ONLY;}
    if(conflict){free(check);return d->status=WF_DISK_CONFLICT;}
    uint8_t*data=NULL;size_t bytes=0;uint64_t generation=d->sequence+1;
    if(!wf_resume_encode(kind,t,g,store,generation,&data,&bytes)){free(check);return d->status=WF_DISK_INVALID;}
    d->attempted=true;d->attempted_crc=(uint32_t)crc32(0,data,(uInt)bytes);
    FILE*f=fopen(d->paths[target],"wb");bool ok=f&&fwrite(data,1,bytes,f)==bytes&&!ferror(f);if(f){if(fflush(f))ok=false;
#ifdef _WIN32
        if(_commit(_fileno(f)))ok=false;
#else
        if(fsync(fileno(f)))ok=false;
#endif
        if(fclose(f))ok=false;
    }
    seq=0;if(ok)ok=read_slot(d->paths[target],check,&seq,&crc)==WF_DISK_LOADED&&seq==generation&&crc==d->attempted_crc;free(data);wf_resume_free(check);free(check);
    if(!ok)return d->status=WF_DISK_IO_ERROR;
    d->active=target;d->sequence=generation;d->last_save=now;d->committed_crc=crc;d->attempted=false;return d->status=WF_DISK_SAVED;
}
