#ifndef WF_SAVE_H
#define WF_SAVE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Bounded integer INI state. File I/O and SD persistence are separate adapters. */
#define WF_SAVE_NAME_BYTES 64
typedef struct {char filename[64],group[64],item[64];} WfIniCursor;
typedef struct {char filename[64],group[64],item[64];int32_t value;} WfSaveEntry;
typedef struct {WfSaveEntry *entries;size_t count,capacity;bool dirty;} WfSaveStore;
bool wf_save_select(WfIniCursor *cursor,const char *filename);
bool wf_save_group(WfIniCursor *cursor,const char *group);
bool wf_save_item(WfIniCursor *cursor,const char *item);
bool wf_save_put(WfSaveStore *store,const WfIniCursor *cursor,const char *item,int32_t value);
int32_t wf_save_get(const WfSaveStore *store,const WfIniCursor *cursor);
#endif
