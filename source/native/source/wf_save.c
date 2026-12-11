#include "wf_save.h"
#include <string.h>

static bool copy_name(char *out,const char *name) {
    if(!name || strlen(name)>=WF_SAVE_NAME_BYTES)return false;
    strcpy(out,name);return true;
}
static bool alphanumeric(unsigned char c) {
    return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9');
}
bool wf_save_select(WfIniCursor *cursor,const char *name) {
    if(!cursor || !name || !alphanumeric((unsigned char)name[0]))return false;
    for(const unsigned char *p=(const unsigned char*)name;*p;p++)
        if(!alphanumeric(*p) && *p!='_' && *p!='.' && *p!='-' && *p!=' ')return false;
    return copy_name(cursor->filename,name);
}
bool wf_save_group(WfIniCursor *cursor,const char *group) {
    return cursor && copy_name(cursor->group,group);
}
bool wf_save_item(WfIniCursor *cursor,const char *item) {
    return cursor && copy_name(cursor->item,item);
}
static bool match(const WfSaveEntry *entry,const WfIniCursor *cursor,const char *item) {
    return strcmp(entry->filename,cursor->filename)==0 && strcmp(entry->group,cursor->group)==0 && strcmp(entry->item,item)==0;
}
bool wf_save_put(WfSaveStore *store,const WfIniCursor *cursor,const char *item,int32_t value) {
    if(!store || !store->entries || !cursor || !cursor->filename[0] || !item || strlen(item)>=WF_SAVE_NAME_BYTES)return false;
    for(size_t i=0;i<store->count;i++)if(match(&store->entries[i],cursor,item)) {
        store->entries[i].value=value;store->dirty=true;return true;
    }
    if(store->count>=store->capacity)return false;
    WfSaveEntry *entry=&store->entries[store->count];
    strcpy(entry->filename,cursor->filename);strcpy(entry->group,cursor->group);strcpy(entry->item,item);entry->value=value;
    store->count++;store->dirty=true;return true;
}
int32_t wf_save_get(const WfSaveStore *store,const WfIniCursor *cursor) {
    if(!store || !store->entries || !cursor)return 0;
    for(size_t i=0;i<store->count;i++)if(match(&store->entries[i],cursor,cursor->item))return store->entries[i].value;
    return 0;
}
