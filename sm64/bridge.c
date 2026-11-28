#include "sm64.h"
#include "sk64.h"
#include "sounds.h"
#include "mario_animation_ids.h"
#include <stdbool.h>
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
#include "engine/surface_collision.h"
#include "engine/math_util.h"
#include "engine/graph_node.h"

/* The public interface will expose plain values only; no game-specific ABI leaks. */
__declspec(dllexport) unsigned sk64_abi_version(void) { return 3; }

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
static SK64FloorProbe sFloorProbe;
static SK64WallSweep sWallSweep;
static bool sQueryHostCollision;
static struct Animation sAnimations[256];
static void* sAnimationData[256];
static int sAnimationsLoaded;
static u32 sSounds[32];
static unsigned sSoundRead, sSoundCount;
static s16 sWaterRegion[7] = {1, 0, -32767, -32767, 32767, 32767, -11000};
s16* gEnvironmentRegions = sWaterRegion;
extern u32 gGlobalTimer;
extern u16 gAreaUpdateCounter;
void adjust_analog_stick(struct Controller* controller);
u32 determine_interaction(struct MarioState *m, struct Object *o);

void sk64_set_floor_probe(SK64FloorProbe probe) { sFloorProbe = probe; }
void sk64_set_wall_sweep(SK64WallSweep sweep) { sWallSweep = sweep; }

int sk64_check_host_wall(struct WallCollisionData* collision) {
    // Air and ground steps retain the results of both body probes.
    static struct Surface walls[4];
    static unsigned nextWall;
    if (!sQueryHostCollision || !sWallSweep) return 0;

    const float offset = collision->offsetY;
    const float radius = collision->radius;
    float from[3] = {gMarioState->pos[0], gMarioState->pos[1] + offset, gMarioState->pos[2]};
    float to[3] = {collision->x, collision->y + offset, collision->z};
    float normal[3];
    if (!sWallSweep(from, to, radius, normal)) return 0;

    collision->x = to[0];
    collision->y = to[1] - offset;
    collision->z = to[2];
    struct Surface* wall = &walls[nextWall++ % 4];
    wall->normal.x = normal[0];
    wall->normal.y = normal[1];
    wall->normal.z = normal[2];
    if (collision->numWalls < 4) collision->walls[collision->numWalls++] = wall;
    return 1;
}

// The imported queries can keep the current floor while testing nearby positions.
void sk64_check_host_floor(float x, float y, float z, float* height, struct Surface** floor) {
    static struct Surface planes[16];
    static unsigned nextPlane;
    if (!sQueryHostCollision || !sFloorProbe) return;

    float hit, normal[3];
    float top = y + 78.0f;
    float bottom = fmaxf(*height + 0.01f, y - 160.0f);
    if (bottom >= top || !sFloorProbe(x, z, top, bottom, &hit, normal)) return;

    struct Surface* plane = &planes[nextPlane++ % 16];
    if (plane == gMarioState->floor) plane = &planes[nextPlane++ % 16];
    plane->normal.x = normal[0];
    plane->normal.y = normal[1];
    plane->normal.z = normal[2];
    plane->originOffset = -(x * normal[0] + hit * normal[1] + z * normal[2]);
    *height = hit;
    *floor = plane;
}

void play_sound(s32 soundBits, f32 *pos) {
    (void)pos;
    if (soundBits && sSoundCount < 32) {
        sSounds[(sSoundRead + sSoundCount) % 32] = (u32)soundBits;
        ++sSoundCount;
    }
}

uint32_t sk64_next_sound(void) {
    if (!sSoundCount) return 0;
    u32 bits = sSounds[sSoundRead];
    sSoundRead = (sSoundRead + 1) % 32;
    --sSoundCount;
    return bits;
}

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

typedef struct {
    int minX, maxX, minZ, maxZ;
} SurfaceCells;

static SurfaceCells surface_cells(const struct Surface* surface) {
    const int margin = 50;
    int minX = min(surface->vertex1[0], min(surface->vertex2[0], surface->vertex3[0]));
    int maxX = max(surface->vertex1[0], max(surface->vertex2[0], surface->vertex3[0]));
    int minZ = min(surface->vertex1[2], min(surface->vertex2[2], surface->vertex3[2]));
    int maxZ = max(surface->vertex1[2], max(surface->vertex2[2], surface->vertex3[2]));
    SurfaceCells cells = {
        max(0, (minX + LEVEL_BOUNDARY_MAX - margin - 1) / CELL_SIZE),
        min(NUM_CELLS - 1, (maxX + LEVEL_BOUNDARY_MAX + margin) / CELL_SIZE),
        max(0, (minZ + LEVEL_BOUNDARY_MAX - margin - 1) / CELL_SIZE),
        min(NUM_CELLS - 1, (maxZ + LEVEL_BOUNDARY_MAX + margin) / CELL_SIZE)
    };
    return cells;
}

int sk64_set_surfaces(const SK64Surface* input, uint32_t count) {
    if (count > 200000 || (count && !input)) return 0;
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
        SurfaceCells cells = surface_cells(dst);
        memberships += (size_t)(cells.maxX - cells.minX + 1) * (cells.maxZ - cells.minZ + 1);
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
        int kind = s->normal.y > .01f ? SPATIAL_PARTITION_FLOORS :
            s->normal.y < -.01f ? SPATIAL_PARTITION_CEILS : SPATIAL_PARTITION_WALLS;
        int sort = kind == SPATIAL_PARTITION_FLOORS ? 1 : kind == SPATIAL_PARTITION_CEILS ? -1 : 0;
        SurfaceCells cells = surface_cells(s);
        for (int z = cells.minZ; z <= cells.maxZ; z++) {
            for (int x = cells.minX; x <= cells.maxX; x++) {
                struct SurfaceNode* list = &gStaticSurfacePartition[z][x][kind];
                while (list->next && s->vertex1[1]*sort <= list->next->surface->vertex1[1]*sort) list = list->next;
                nodes[next].surface = s;
                nodes[next].next = list->next;
                list->next = &nodes[next++];
            }
        }
    }
    return count;
}

int sk64_reset(float x, float y, float z, int16_t yaw) {
    if (!isfinite(x) || !isfinite(y) || !isfinite(z) || fabsf(x) >= SK64_WORLD_LIMIT ||
        fabsf(z) >= SK64_WORLD_LIMIT || y < INT16_MIN || y > INT16_MAX) return 0;
    sSoundRead = sSoundCount = 0;
    sWaterRegion[6] = -11000;
    memset(gMarioState, 0, sizeof(*gMarioState));
    memset(gMarioObject, 0, sizeof(*gMarioObject));
    memset(gControllers, 0, sizeof(gControllers));
    memset(&sArea, 0, sizeof(sArea)); memset(&sCamera, 0, sizeof(sCamera));
    sArea.camera = &sCamera; sArea.index = 1;
    sCamera.mode = sCamera.defMode = CAMERA_MODE_FREE_ROAM;
    vec3s_set(gMarioSpawnInfo->startPos, (s16)x, (s16)y, (s16)z);
    vec3s_set(gMarioSpawnInfo->startAngle, 0, yaw, 0);
    vec3f_set(gMarioObject->header.gfx.scale, 1, 1, 1);
    init_mario_from_save_file();
    sQueryHostCollision = true;
    init_mario();
    sQueryHostCollision = false;
    if (!gMarioState->floor) return 0;
    vec3f_set(gMarioState->pos, x, fmaxf(y, gMarioState->floorHeight), z);
    reset_camera(&sCamera);
    update_camera(&sCamera);
    return 1;
}

void sk64_resume_motion(const float velocity[3], float waterHeight) {
    struct MarioState* mario = gMarioState;
    mario->waterLevel = (s16)waterHeight;
    if (mario->pos[1] < waterHeight - 100.0f) {
        set_mario_action(mario, ACT_WATER_IDLE, 0);
    } else if (mario->pos[1] > mario->floorHeight + 4.0f || velocity[1] > 1.0f) {
        set_mario_action(mario, ACT_FREEFALL, 0);
    }
    vec3f_copy(mario->vel, (float*)velocity);
    mario->forwardVel = velocity[0] * sins(mario->faceAngle[1]) + velocity[2] * coss(mario->faceAngle[1]);
}

void sk64_translate(const float offset[3], SK64State* state) {
    if (!offset[0] && !offset[1] && !offset[2]) return;
    for (int axis = 0; axis < 3; ++axis) {
        float delta = offset[axis];
        gMarioState->pos[axis] += delta;
        gMarioObject->header.gfx.pos[axis] += delta;
        gMarioState->area->camera->pos[axis] += delta;
        gMarioState->area->camera->focus[axis] += delta;
        gLakituState.pos[axis] += delta;
        gLakituState.focus[axis] += delta;
        gLakituState.goalPos[axis] += delta;
        gLakituState.goalFocus[axis] += delta;
        state->position[axis] += delta;
        state->cameraPosition[axis] += delta;
        state->cameraFocus[axis] += delta;
    }
}

int sk64_tick(const SK64Input* input, SK64State* output) {
    struct Controller* c = gPlayer1Controller;
    c->buttonPressed = input->buttons & ~c->buttonDown; c->buttonDown = input->buttons;
    c->rawStickX = input->stickX; c->rawStickY = input->stickY;
    adjust_analog_stick(c);
    if (input->useHostCamera) sCamera.yaw = input->viewYaw;
    sWaterRegion[6] = (s16)input->waterHeight;
    gGlobalTimer++; gAreaUpdateCounter++;
    gCurrentObject = gMarioObject;
    sQueryHostCollision = true;
    execute_mario_action(gMarioObject);
    sQueryHostCollision = false;
    if (!gMarioState->floor) return 0;
    struct AnimInfo* a = &gMarioObject->header.gfx.animInfo;
    if (a->curAnim) { a->animFrame = geo_update_animation_frame(a, &a->animFrameAccelAssist); a->animTimer = gAreaUpdateCounter; }
    gMarioObject->oPosX = gMarioState->pos[0]; gMarioObject->oPosY = gMarioState->pos[1]; gMarioObject->oPosZ = gMarioState->pos[2];
    struct GraphNodePerspective perspective = {0};
    if (!input->useHostCamera) {
        update_camera(&sCamera);
        geo_camera_fov(GEO_CONTEXT_RENDER, &perspective.fnNode.node, NULL);
    }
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
    return 1;
}
void sk64_set_health(int16_t health) { gMarioState->health = health; }
void sk64_set_action(uint32_t action) { set_mario_action(gMarioState, action, 0); }

SK64Attack sk64_attack_at(const float position[3]) {
    // Banjo's switches sample on contact and during the landing animation.
    const struct AnimInfo *animation = &gMarioObject->header.gfx.animInfo;
    if (gMarioState->action == ACT_GROUND_POUND_LAND &&
        (gMarioState->actionState == 0 ||
         (animation->animID == MARIO_ANIM_GROUND_POUND_LANDING && animation->animFrame <= 3))) {
        return SK64_ATTACK_GROUND_POUND;
    }
    struct Object target = {0};
    target.oPosX = position[0];
    target.oPosY = position[1];
    target.oPosZ = position[2];
    switch (determine_interaction(gMarioState, &target)) {
        case INT_PUNCH: return SK64_ATTACK_STRIKE;
        case INT_KICK: return SK64_ATTACK_KICK;
        case INT_GROUND_POUND_OR_TWIRL: return SK64_ATTACK_GROUND_POUND;
        case INT_TRIP:
        case INT_SLIDE_KICK:
        case INT_FAST_ATTACK_OR_SHELL: return SK64_ATTACK_FAST;
        case INT_HIT_FROM_ABOVE: return SK64_ATTACK_STOMP;
        default: return SK64_ATTACK_NONE;
    }
}

static int sample_pose(const SK64Joint* joints, uint32_t count, float matrices[][4][4],
                       Mat4 root, const struct Animation* animation, int frame, int yTranslation) {
    if (!animation || count != 20 || frame < 0) return 0;
    // Match the channel order and translation rules in Ghostship's animated-part renderer.
    u16* channel = (u16*)animation->index;
    const s16* values = animation->values;
    float multiplier = animation->animYTransDivisor == 0 ? 1.0f :
        (float)yTranslation / animation->animYTransDivisor;
    Vec3f rootTranslation;
    for (int axis = 0; axis < 3; ++axis) {
        rootTranslation[axis] = values[retrieve_animation_index(frame, &channel)] * multiplier;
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
            rotation[axis] = values[retrieve_animation_index(frame, &channel)];
        }
        Mat4 local;
        mtxf_rotate_xyz_and_translate(local, translation, rotation);
        mtxf_mul(matrices[i], local, joint->parent < 0 ? root : matrices[joint->parent]);
    }
    return 1;
}

int sk64_sample_pose(const SK64Joint* joints, uint32_t count, float matrices[][4][4]) {
    struct GraphNodeObject* graphics = &gMarioObject->header.gfx;
    struct AnimInfo* info = &graphics->animInfo;
    Mat4 root;
    mtxf_rotate_zxy_and_translate(root, graphics->pos, graphics->angle);
    // The Mario geo layout wraps the body in GEO_SCALE(0.25).
    Vec3f scale = {0.25f * graphics->scale[0], 0.25f * graphics->scale[1], 0.25f * graphics->scale[2]};
    mtxf_scale_vec3f(root, root, scale);
    return sample_pose(joints, count, matrices, root, info->curAnim, info->animFrame, info->animYTrans);
}

int sk64_sample_host_pose(const SK64Joint* joints, uint32_t count, float matrices[][4][4],
                         SK64HostPose pose, const float position[3], int16_t yaw, float elapsed) {
    static const u16 ids[] = {MARIO_ANIM_IDLE_HEAD_CENTER, MARIO_ANIM_WALKING, MARIO_ANIM_BACKWARD_KB,
                              MARIO_ANIM_DYING_ON_BACK, MARIO_ANIM_BACKWARDS_WATER_KB, MARIO_ANIM_STAR_DANCE,
                              MARIO_ANIM_DROWNING_PART1, MARIO_ANIM_IDLE_ON_POLE,
                              MARIO_ANIM_CLIMB_UP_POLE, MARIO_ANIM_SINGLE_JUMP};
    if ((unsigned)pose >= sizeof(ids)/sizeof(*ids)) return 0;
    const struct Animation* animation = GameEngine_LoadAnimation(ids[pose]);
    if (!animation || !animation->values || animation->loopEnd <= 0) return 0;
    int frame = animation->startFrame + (int)elapsed;
    if (pose == SK64_HOST_CLIMB_MOVE) {
        float phase = fmaxf(0.0f, fminf(1.0f, elapsed));
        frame = animation->loopStart + (int)(phase * (animation->loopEnd - animation->loopStart - 1));
    } else if (frame >= animation->loopEnd) {
        if ((animation->flags & ANIM_FLAG_NOLOOP) || animation->loopStart >= animation->loopEnd) {
            frame = animation->loopEnd - 1;
        } else {
            frame = animation->loopStart + (frame - animation->loopStart) % (animation->loopEnd - animation->loopStart);
        }
    }
    Vec3f translation = {position[0], position[1], position[2]};
    Vec3s rotation = {0, yaw, 0};
    Vec3f scale = {0.25f, 0.25f, 0.25f};
    Mat4 root;
    mtxf_rotate_zxy_and_translate(root, translation, rotation);
    mtxf_scale_vec3f(root, root, scale);
    // Use the same animation translation height as init_mario_from_save_file.
    return sample_pose(joints, count, matrices, root, animation, frame, 189);
}
