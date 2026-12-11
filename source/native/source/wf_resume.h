#ifndef WF_RESUME_H
#define WF_RESUME_H
#include "wf_tutorial.h"
#include "wf_persistence.h"
#define WF_RESUME_MAX_BYTES (8u*1024u*1024u)
enum {WF_RESUME_EMPTY,WF_RESUME_AREA,WF_RESUME_MAP};
typedef struct {int kind;WfTutorial area;WfSceneGlobals globals;WfSaveEntry entries[64];size_t count;} WfResumeState;
void wf_resume_free(WfResumeState*);
/* Portable explicit fields only: no compiler struct dumps, disk addresses or
 * borrowed pointers. Candidates replace old state only after full validation. */
bool wf_resume_encode(int kind,const WfTutorial*,const WfSceneGlobals*,const WfSaveStore*,uint64_t sequence,uint8_t**,size_t*);
bool wf_resume_decode(const uint8_t*,size_t,WfResumeState*,uint64_t*);
bool wf_resume_eligible(const WfTutorial*);
#define WF_RESUME_SCENES(X) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(14) X(15) X(16) X(17) X(18) X(19) X(20) X(21) X(22) X(23) X(24) X(25) X(26) X(27) X(28)
#define WF_RESUME_DECL(n) bool wf_resume_bind_##n(WfTutorial*);
WF_RESUME_SCENES(WF_RESUME_DECL)
#undef WF_RESUME_DECL
typedef struct {char paths[2][256];uint64_t sequence,last_save;uint32_t committed_crc,attempted_crc;int active;bool ready,attempted;WfDiskResult status;} WfResumeDisk;
WfDiskResult wf_resume_disk_open(WfResumeDisk*,const char*,WfResumeState*);
WfDiskResult wf_resume_disk_save(WfResumeDisk*,int kind,const WfTutorial*,const WfSceneGlobals*,const WfSaveStore*,uint64_t now);
#endif
