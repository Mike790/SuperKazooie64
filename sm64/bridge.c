#include "sm64.h"
#include "sk64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/area.h"
#include "game/camera.h"
#include "game/game_init.h"
#include "game/interaction.h"
#include "game/sk64_interaction_flags.h"
#include "game/level_update.h"
#include "game/mario.h"
#include "game/mario_misc.h"
#include "game/object_list_processor.h"
#include "engine/surface_load.h"
#include "engine/math_util.h"
#include "engine/graph_node.h"

/* The public interface will expose plain values only; no game-specific ABI leaks. */
__declspec(dllexport) unsigned sk64_abi_version(void) { return 1; }

struct MarioState gMarioStates[1];
struct MarioState* gMarioState = gMarioStates;
struct Object sMarioObject;
struct Object* gMarioObject = &sMarioObject;
struct Object* gCurrentObject = &sMarioObject;
struct Controller gControllers[3];
struct Controller* gPlayer1Controller = &gControllers[0];
struct Controller* gPlayer2Controller = &gControllers[1];
struct SpawnInfo gPlayerSpawnInfos[1];
struct SpawnInfo* gMarioSpawnInfo = gPlayerSpawnInfos;
static struct Area sArea;
static struct Camera sCamera;
struct Area* gCurrentArea = &sArea;
struct HudDisplay gHudDisplay;
SpatialPartitionCell gStaticSurfacePartition[NUM_CELLS][NUM_CELLS];
SpatialPartitionCell gDynamicSurfacePartition[NUM_CELLS][NUM_CELLS];
static struct Surface* sSurfaces;
static struct SurfaceNode* sNodes;
static struct Animation sAnimations[256];
static void* sAnimationData[256];
static int sAnimationsLoaded;
static s16 sWaterRegion[7] = {1, 0, -32767, -32767, 32767, 32767, -11000};
s16* gEnvironmentRegions = sWaterRegion;
extern u32 gGlobalTimer;
extern u16 gAreaUpdateCounter;
void adjust_analog_stick(struct Controller* controller);
u32 determine_interaction(struct MarioState *m, struct Object *o);

int sk64_allow_event(const char* name) {
    /* Course triggers describe SM64 maps. Banjo supplies its own map/cutscene lifecycle. */
    return strcmp(name, "CameraCourseProcessing") != 0;
}
uint32_t GameEngine_GetGameVersion(void) { return GAME_VERSION_US; }
int game_value(int id, int vanilla) { return vanilla; }
float game_float(int id, float vanilla) { return vanilla; }
int32_t CVarGetInteger(const char* key, int32_t fallback) { return fallback; }
float CVarGetFloat(const char* key, float fallback) { return fallback; }
int32_t Port_FeatureInt(const char* key, int32_t fallback) { return fallback; }
float GameEngine_GetAspectRatio(void) { return 4.0f / 3.0f; }
struct Animation* GameEngine_LoadAnimation(uint32_t id) {
    return &sAnimations[id < 256 && sAnimationData[id] ? id : 0];
}

int sk64_load_animations(const char* filename) {
    FILE* f = fopen(filename, "rb");
    char magic[8];
    uint32_t count;
    if (!f) return 0;
    if (fread(magic, 1, 8, f) != 8 || memcmp(magic, "SK64AN01", 8) ||
        fread(&count, 4, 1, f) != 1 || count > 256) { fclose(f); return 0; }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t id, bytes, indices, values;
        if (fread(&id, 4, 1, f) != 1 || fread(&bytes, 4, 1, f) != 1 || id >= 256 || bytes < 28 || bytes > 1000000) { fclose(f); return 0; }
        uint8_t* data = malloc(bytes);
        if (!data || fread(data, 1, bytes, f) != bytes) { free(data); fclose(f); return 0; }
        memcpy(&indices, data + 20, 4);
        if (indices != 126 || indices > (bytes - 28) / 2) { free(data); fclose(f); return 0; }
        memcpy(&values, data + 24 + indices * 2, 4);
        if (values > (bytes - 28u - indices * 2u) / 2u ||
            28u + indices * 2u + values * 2u != bytes) { free(data); fclose(f); return 0; }
        const uint16_t* channels = (const uint16_t*)(data + 24);
        for (uint32_t j = 0; j < indices; j += 2) {
            if (channels[j] == 0 || (uint32_t)channels[j] + channels[j + 1] > values) {
                free(data); fclose(f); return 0;
            }
        }
        free(sAnimationData[id]);
        sAnimationData[id] = data;
        struct Animation* a = &sAnimations[id];
        memcpy(a, data, 12); /* six s16 fields, same as Ghostship's AnimationFactory */
        memcpy(&a->length, data + 12, sizeof(a->length));
        a->index = (uint16_t*)(data + 24);
        a->values = (int16_t*)(data + 28 + indices * 2);
    }
    fclose(f);
    sAnimationsLoaded = count;
    return count;
}

int sk64_set_surfaces(const SK64Surface* input, uint32_t count) {
    if (count > 200000) return 0;
    /* Worst case every triangle touches all cells; allocate only actual memberships. */
    struct Surface* surfaces = calloc(count ? count : 1, sizeof(*surfaces));
    if (!surfaces) return 0;
    size_t memberships = 0;
    for (uint32_t i = 0; i < count; i++) {
        const SK64Surface* src = &input[i];
        struct Surface* dst = &surfaces[i];
        memcpy(dst->vertex1, src->vertices[0], 6);
        memcpy(dst->vertex2, src->vertices[1], 6);
        memcpy(dst->vertex3, src->vertices[2], 6);
        float ax = dst->vertex2[0] - dst->vertex1[0], ay = dst->vertex2[1] - dst->vertex1[1], az = dst->vertex2[2] - dst->vertex1[2];
        float bx = dst->vertex3[0] - dst->vertex2[0], by = dst->vertex3[1] - dst->vertex2[1], bz = dst->vertex3[2] - dst->vertex2[2];
        float nx = ay*bz - az*by, ny = az*bx - ax*bz, nz = ax*by - ay*bx;
        float magnitude = sqrtf(nx*nx + ny*ny + nz*nz);
        if (magnitude < 0.0001f) continue;
        dst->normal.x = nx / magnitude; dst->normal.y = ny / magnitude; dst->normal.z = nz / magnitude;
        dst->originOffset = -(dst->normal.x*dst->vertex1[0] + dst->normal.y*dst->vertex1[1] + dst->normal.z*dst->vertex1[2]);
        dst->type = src->type;
        dst->lowerY = (s16)(fminf(src->vertices[0][1], fminf(src->vertices[1][1], src->vertices[2][1])) - 5);
        dst->upperY = (s16)(fmaxf(src->vertices[0][1], fmaxf(src->vertices[1][1], src->vertices[2][1])) + 5);
        if (fabsf(dst->normal.y) <= .01f && fabsf(dst->normal.x) > .707f) dst->flags |= SURFACE_FLAG_X_PROJECTION;
        for (int z = 0; z < NUM_CELLS; z++) for (int x = 0; x < NUM_CELLS; x++) {
            float lx = x*CELL_SIZE - LEVEL_BOUNDARY_MAX - 50, lz = z*CELL_SIZE - LEVEL_BOUNDARY_MAX - 50;
            if (fmaxf(src->vertices[0][0], fmaxf(src->vertices[1][0], src->vertices[2][0])) < lx ||
                fminf(src->vertices[0][0], fminf(src->vertices[1][0], src->vertices[2][0])) > lx+CELL_SIZE+100 ||
                fmaxf(src->vertices[0][2], fmaxf(src->vertices[1][2], src->vertices[2][2])) < lz ||
                fminf(src->vertices[0][2], fminf(src->vertices[1][2], src->vertices[2][2])) > lz+CELL_SIZE+100) continue;
            memberships++;
        }
    }
    struct SurfaceNode* nodes = calloc(memberships ? memberships : 1, sizeof(*nodes));
    if (!surfaces || !nodes) { free(surfaces); free(nodes); return 0; }
    free(sSurfaces); free(sNodes); sSurfaces = surfaces; sNodes = nodes;
    memset(gStaticSurfacePartition, 0, sizeof(gStaticSurfacePartition));
    memset(gDynamicSurfacePartition, 0, sizeof(gDynamicSurfacePartition));
    size_t next = 0;
    for (uint32_t i = 0; i < count; i++) {
        struct Surface* s = &surfaces[i];
        if (s->normal.x == 0 && s->normal.y == 0 && s->normal.z == 0) continue;
        int kind = s->normal.y > .01f ? 0 : s->normal.y < -.01f ? 1 : 2;
        int sort = kind == 0 ? 1 : kind == 1 ? -1 : 0;
        float minX = fminf(s->vertex1[0], fminf(s->vertex2[0], s->vertex3[0]));
        float maxX = fmaxf(s->vertex1[0], fmaxf(s->vertex2[0], s->vertex3[0]));
        float minZ = fminf(s->vertex1[2], fminf(s->vertex2[2], s->vertex3[2]));
        float maxZ = fmaxf(s->vertex1[2], fmaxf(s->vertex2[2], s->vertex3[2]));
        for (int z = 0; z < NUM_CELLS; z++) for (int x = 0; x < NUM_CELLS; x++) {
            float lx = x*CELL_SIZE-LEVEL_BOUNDARY_MAX-50, lz = z*CELL_SIZE-LEVEL_BOUNDARY_MAX-50;
            if (maxX < lx || minX > lx+CELL_SIZE+100 || maxZ < lz || minZ > lz+CELL_SIZE+100) continue;
            struct SurfaceNode* list = &gStaticSurfacePartition[z][x][kind];
            while (list->next && (s16)(s->vertex1[1]*sort) <= (s16)(list->next->surface->vertex1[1]*sort)) list = list->next;
            nodes[next].surface = s; nodes[next].next = list->next; list->next = &nodes[next++];
        }
    }
    return count;
}

void sk64_reset(float x, float y, float z, int16_t yaw) {
    memset(gMarioState, 0, sizeof(*gMarioState));
    memset(gMarioObject, 0, sizeof(*gMarioObject));
    memset(gControllers, 0, sizeof(gControllers));
    memset(&sArea, 0, sizeof(sArea)); memset(&sCamera, 0, sizeof(sCamera));
    sArea.camera = &sCamera; sArea.index = 1;
    sCamera.mode = sCamera.defMode = CAMERA_MODE_FREE_ROAM;
    vec3s_set(gMarioSpawnInfo->startPos, (s16)x, (s16)y, (s16)z);
    vec3s_set(gMarioSpawnInfo->startAngle, 0, yaw, 0);
    vec3f_set(gMarioObject->header.gfx.scale, 1, 1, 1);
    init_mario_from_save_file(); init_mario();
    vec3f_set(gMarioState->pos, x, y, z);
    reset_camera(&sCamera);
    update_camera(&sCamera);
}

void sk64_tick(const SK64Input* input, SK64State* output) {
    struct Controller* c = gPlayer1Controller;
    c->buttonPressed = input->buttons & ~c->buttonDown; c->buttonDown = input->buttons;
    c->rawStickX = input->stickX; c->rawStickY = input->stickY;
    adjust_analog_stick(c);
    sWaterRegion[6] = (s16)input->waterHeight;
    gGlobalTimer++; gAreaUpdateCounter++;
    gCurrentObject = gMarioObject;
    execute_mario_action(gMarioObject);
    struct AnimInfo* a = &gMarioObject->header.gfx.animInfo;
    if (a->curAnim) { a->animFrame = geo_update_animation_frame(a, &a->animFrameAccelAssist); a->animTimer = gAreaUpdateCounter; }
    gMarioObject->oPosX = gMarioState->pos[0]; gMarioObject->oPosY = gMarioState->pos[1]; gMarioObject->oPosZ = gMarioState->pos[2];
    update_camera(&sCamera);
    struct GraphNodePerspective perspective = {0};
    geo_camera_fov(GEO_CONTEXT_RENDER, &perspective.fnNode.node, NULL);
    memset(output, 0, sizeof(*output));
    memcpy(output->position, gMarioState->pos, 12); memcpy(output->velocity, gMarioState->vel, 12);
    memcpy(output->cameraPosition, gLakituState.pos, 12); memcpy(output->cameraFocus, gLakituState.focus, 12);
    memcpy(output->faceAngle, gMarioState->faceAngle, 6);
    output->cameraFov = perspective.fov;
    output->animation = a->animID; output->animationFrame = a->animFrame;
    output->action = gMarioState->action; output->flags = gMarioState->flags;
    output->particles = gMarioState->particleFlags; output->health = gMarioState->health;
    output->grounded = gMarioState->pos[1] <= gMarioState->floorHeight + 0.1f;
    output->attack = !!(gMarioState->flags & (MARIO_PUNCHING | MARIO_KICKING | MARIO_TRIPPING));
    output->forwardVelocity = gMarioState->forwardVel;
}
void sk64_set_health(int16_t health) { gMarioState->health = health; }
void sk64_set_action(uint32_t action) { set_mario_action(gMarioState, action, 0); }

SK64Attack sk64_attack_at(const float position[3]) {
    struct Object target = {0};
    target.oPosX = position[0];
    target.oPosY = position[1];
    target.oPosZ = position[2];
    switch (determine_interaction(gMarioState, &target)) {
        case INT_PUNCH:
        case INT_KICK:
        case INT_TRIP: return SK64_ATTACK_STRIKE;
        case INT_GROUND_POUND_OR_TWIRL: return SK64_ATTACK_GROUND_POUND;
        case INT_SLIDE_KICK:
        case INT_FAST_ATTACK_OR_SHELL: return SK64_ATTACK_FAST;
        case INT_HIT_FROM_ABOVE: return SK64_ATTACK_STOMP;
        default: return SK64_ATTACK_NONE;
    }
}

int sk64_sample_pose(const SK64Joint* joints, uint32_t count, float matrices[][4][4]) {
    struct GraphNodeObject* graphics = &gMarioObject->header.gfx;
    struct AnimInfo* info = &graphics->animInfo;
    struct Animation* animation = info->curAnim;
    if (!animation || (animation->flags & ANIM_FLAG_5) || count != 20 || info->animFrame < 0) return 0;

    Mat4 root;
    mtxf_rotate_zxy_and_translate(root, graphics->pos, graphics->angle);
    // The Mario geo layout wraps the body in GEO_SCALE(0.25).
    Vec3f scale = {0.25f * graphics->scale[0], 0.25f * graphics->scale[1], 0.25f * graphics->scale[2]};
    mtxf_scale_vec3f(root, root, scale);

    // Match the channel order and translation rules in Ghostship's animated-part renderer.
    u16* channel = (u16*)animation->index;
    const s16* values = animation->values;
    float multiplier = animation->animYTransDivisor == 0 ? 1.0f :
        (float)info->animYTrans / animation->animYTransDivisor;
    Vec3f rootTranslation;
    for (int axis = 0; axis < 3; ++axis) {
        rootTranslation[axis] = values[retrieve_animation_index(info->animFrame, &channel)] * multiplier;
    }
    if (animation->flags & ANIM_FLAG_HOR_TRANS) {
        rootTranslation[0] = rootTranslation[2] = 0.0f;
    } else if (animation->flags & ANIM_FLAG_VERT_TRANS) {
        rootTranslation[1] = 0.0f;
    } else if (animation->flags & ANIM_FLAG_6) {
        vec3f_set(rootTranslation, 0, 0, 0);
    }
    for (uint32_t i = 0; i < count; ++i) {
        const SK64Joint* joint = &joints[i];
        if (joint->parent < -1 || joint->parent >= (int)i) return 0;
        Vec3f translation;
        Vec3s rotation;
        for (int axis = 0; axis < 3; ++axis) {
            translation[axis] = joint->translation[axis] + (i == 0 ? rootTranslation[axis] : 0.0f);
            rotation[axis] = values[retrieve_animation_index(info->animFrame, &channel)];
        }
        Mat4 local;
        mtxf_rotate_xyz_and_translate(local, translation, rotation);
        mtxf_mul(matrices[i], local, joint->parent < 0 ? root : matrices[joint->parent]);
    }
    return 1;
}
