#ifndef WF_PIXELS_H
#define WF_PIXELS_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
typedef struct WfCompactArt WfCompactArt;
typedef struct {const uint8_t *raw;WfCompactArt *art;size_t bytes;} WfPixels;
/* Compatibility bridge: ordinary legacy RGBA pointers remain ordinary buffers.
 * Compact assets are explicit owned handles registered by load, never detected
 * by guessing magic bytes in an arbitrary bitmap. They must use pixels_free,
 * not free. Views/rows borrow ownership, on the single rendering thread. */
bool wf_pixels_compactable(const char *rgba_path);
/* Both WFA and bounded WFZART1/zlib envelopes use the .wfa filename.
 * Inflate only at load, retain compact rows in RAM, preserve old art on error. */
bool wf_pixels_load_compact(const char*,uint8_t**,size_t expected_rgba_bytes);
void wf_pixels_free(uint8_t*);
bool wf_pixels_view(const uint8_t*,size_t,WfPixels*);
bool wf_pixels_sprite(const WfPixels*,size_t offset,int w,int h);
const uint8_t *wf_pixels_row(const WfPixels*,size_t offset,int w,int h,int row);
/* Returns count pixels starting at left, not a full-row-offset pointer.
 * Only visible columns are expanded; the borrowed scratch is invalidated by
 * the next row/span call on this same bank. Raw/directRGBA remain borrowed. */
const uint8_t *wf_pixels_row_span(const WfPixels*,size_t offset,int w,int h,int row,int left,int count);
bool wf_pixels_alias(const WfPixels*,const uint8_t *destination,size_t bytes);
size_t wf_pixels_owned_bytes(void);
size_t wf_pixels_open_count(void);
#endif
