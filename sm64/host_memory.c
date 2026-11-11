#include "sm64.h"
#include "game/memory.h"
#include "game/object_helpers.h"
#include "game/ingame_menu.h"
#include <stdlib.h>
#include <string.h>
void (*gGoddardVblankCallback)(void) = NULL;

/* Local address space; Ghostship assets have already had segmented addresses resolved. */
void* segmented_to_virtual(const void* p) { return (void*)p; }
void* virtual_to_segmented(u32 segment, const void* p) { return (void*)p; }
void* alloc_only_pool_alloc(struct AllocOnlyPool* pool, s32 bytes) { return calloc(1, bytes); }
void* alloc_display_list(u32 bytes) {
    static unsigned char arena[4 * 1024 * 1024];
    static size_t offset;
    bytes = (bytes + 15) & ~15;
    if (bytes > sizeof(arena)) return NULL;
    if (offset + bytes > sizeof(arena)) offset = 0;
    void* p = arena + offset; offset += bytes; return p;
}
f32 random_float(void) { static uint32_t rng = 0x574748; rng = rng*1664525u+1013904223u; return (rng >> 8) / 16777216.0f; }
s16 get_dialog_id(void) { return -1; }
void obj_scale(struct Object* o, f32 scale) { for (int i = 0; i < 3; i++) o->header.gfx.scale[i] = scale; }
void obj_set_held_state(struct Object* obj, const BehaviorScript* behavior) { obj->behavior = behavior; }
/* SM64-only particles/cutscene props have no actor in the Banjo host. */
struct Object* spawn_object(struct Object* parent, s32 model, const BehaviorScript* behavior) {
    static struct Object pool[64]; static unsigned next;
    struct Object* o = &pool[(next++) % 64]; memset(o, 0, sizeof(*o));
    o->parentObj = parent; o->behavior = behavior; obj_scale(o, 1);
    return o;
}
struct Object* spawn_object_abs_with_rot(struct Object* parent, s16 unused, u32 model, const BehaviorScript* behavior, s16 x, s16 y, s16 z, s16 rx, s16 ry, s16 rz) {
    struct Object* o = spawn_object(parent, model, behavior); o->oPosX=x; o->oPosY=y; o->oPosZ=z; return o;
}
struct Object* spawn_object_relative_with_scale(s16 param, s16 x, s16 y, s16 z, f32 scale, struct Object* parent, s32 model, const BehaviorScript* behavior) {
    struct Object* o = spawn_object(parent, model, behavior); obj_scale(o, scale); return o;
}
void guMtxF2L(float a[4][4], Mtx* out) { memcpy(out, a, sizeof(float)*16); }
void gSPDisplayList(Gfx* out, Gfx* list) { out->words.w0 = (uintptr_t)G_DL << 24; out->words.w1 = (uintptr_t)list; }
