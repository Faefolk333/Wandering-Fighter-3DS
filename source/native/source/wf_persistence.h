#ifndef WF_PERSISTENCE_H
#define WF_PERSISTENCE_H
#include "wf_save.h"
#define WF_CHECKPOINT_MAX_ENTRIES 64
#define WF_CHECKPOINT_HEADER_BYTES 32
#define WF_CHECKPOINT_RECORD_BYTES 196
#define WF_CHECKPOINT_MAX_BYTES (WF_CHECKPOINT_HEADER_BYTES+WF_CHECKPOINT_RECORD_BYTES*WF_CHECKPOINT_MAX_ENTRIES)
#define WF_CHECKPOINT_PATH_BYTES 256
typedef enum {
    WF_DISK_CLEAN,WF_DISK_EMPTY,WF_DISK_LOADED,WF_DISK_RECOVERED,
    WF_DISK_SAVED,WF_DISK_UNCHANGED,WF_DISK_WAITING,
    WF_DISK_INVALID,WF_DISK_CORRUPT,WF_DISK_IO_ERROR,WF_DISK_CONFLICT,
    WF_DISK_DISABLED,WF_DISK_SEQUENCE_FULL,WF_DISK_READ_ONLY
} WfDiskResult;
typedef enum {WF_FILE_OK,WF_FILE_MISSING,WF_FILE_ERROR} WfFileResult;
/* Reads must reject oversized files. A successful write means all bytes,
 * flush, platform sync and close succeeded. Logical INI names are never paths. */
typedef struct {
    void *context;
    WfFileResult (*read)(void*,const char*,uint8_t*,size_t,size_t*);
    bool (*write)(void*,const char*,const uint8_t*,size_t);
} WfCheckpointIo;
typedef struct {
    char paths[2][WF_CHECKPOINT_PATH_BYTES];WfCheckpointIo io;
    WfSaveEntry committed[WF_CHECKPOINT_MAX_ENTRIES];size_t count;
    uint64_t sequence;int active;bool ready,attempted,pending;
    uint32_t attempted_crc;uint64_t pending_since,retry_at,last_poll;
    WfDiskResult last_result;
} WfPersistence;
/* Portable, explicit LE integer format with CRC32, canonical zero padding,
 * bounded population and duplicate-key rejection. No VM/runtime pointers. */
bool wf_checkpoint_encode(const WfSaveStore*,uint64_t,uint8_t*,size_t,size_t*);
bool wf_checkpoint_decode(const uint8_t*,size_t,WfSaveStore*,uint64_t*);
WfDiskResult wf_persistence_open(WfPersistence*,const char *directory,WfSaveStore*);
WfDiskResult wf_persistence_open_io(WfPersistence*,const char*,WfSaveStore*,const WfCheckpointIo*);
WfDiskResult wf_persistence_flush(WfPersistence*,WfSaveStore*);
/* Coalesces changed state for200ms; failures retain dirty memory and retry
 * after5s. force bypasses delays, for scene transitions/normal exit. */
WfDiskResult wf_persistence_poll(WfPersistence*,WfSaveStore*,uint64_t now,bool force);
const char *wf_disk_result_name(WfDiskResult);
#endif
