#ifdef SK64_TRANSPLANT
#include <ultra64.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bk_time.h"
#include "core1/core1.h"
#include "core1/joy.h"
#include "core2/core2.h"
#include "core2/ba/physics.h"
#include "core2/yaw.h"
#include "functions.h"
#include "port/SK64Player.h"
#include "sk64.h"

// Match the signed-short spatial queries in the imported SM64 engine.
enum { WORLD_LIMIT = 8192, NO_WATER = -11000 };
static const double kTick = 1.0 / 30.0;
static SK64State sMario;
static bool sMapLoaded;
static bool sActive;
static bool sAnimationLoadAttempted;
static bool sAnimationsLoaded;
static double sAccumulator;
static u16 sPendingPresses;
static u16 sPreviousButtons;

void sk64Player_reset(void) {
    sMapLoaded = false;
    sActive = false;
}

static u32 appendMapSurfaces(SK64Surface *output, BKModelBin *model) {
    if (!model) return 0;
    BKCollisionList *collision = modelbin_getCollisionList(model);
    BKVertexList *vertices = modelbin_getVtxList(model);
    if (!collision || !vertices) return 0;

    BKCollisionTriangle *begin, *end;
    collisionList_getTris(collision, &begin, &end);
    u32 count = 0;
    for (BKCollisionTriangle *tri = begin; tri != end; ++tri) {
        if (tri->flags & 0x005E0000) continue; // Water planes and player collision exclusions.
        SK64Surface surface = {0};
        bool valid = true;
        for (int i = 0; i < 3; ++i) {
            int index = tri->unk0[i];
            if (index < 0 || index >= vertices->count) {
                valid = false;
                break;
            }
            for (int axis = 0; axis < 3; ++axis) {
                float coordinate = vertices->vertices[index].v.ob[axis];
                surface.vertices[i][axis] = (int16_t)lroundf(fminf(INT16_MAX - 5, fmaxf(INT16_MIN + 5, coordinate)));
            }
        }
        if (!valid) continue;
        output[count++] = surface;
        if (tri->flags & 0x00010000) {
            // Banjo can collide with either side of these triangles.
            memcpy(surface.vertices[1], output[count - 1].vertices[2], sizeof(surface.vertices[1]));
            memcpy(surface.vertices[2], output[count - 1].vertices[1], sizeof(surface.vertices[2]));
            output[count++] = surface;
        }
    }
    return count;
}

static bool loadMapSurfaces(void) {
    BKModelBin *models[] = {mapModel_getModelBin(0), mapModel_getModelBin(1)};
    u32 capacity = 0;
    for (int i = 0; i < 2; ++i) {
        BKCollisionList *collision = models[i] ? modelbin_getCollisionList(models[i]) : NULL;
        if (collision) capacity += 2u * collisionList_getTriCount(collision);
    }
    if (!capacity) return false;

    SK64Surface *surfaces = malloc(capacity * sizeof(*surfaces));
    if (!surfaces) return false;
    u32 count = appendMapSurfaces(surfaces, models[0]);
    count += appendMapSurfaces(surfaces + count, models[1]);
    bool loaded = count && sk64_set_surfaces(surfaces, count) == (int)count;
    free(surfaces);
    if (loaded) fprintf(stderr, "SK64: loaded %u map surfaces\n", count);
    return loaded;
}

static float waterHeight(float position[3]) {
    float start[] = {position[0], position[1] + 1000.0f, position[2]};
    float end[] = {position[0], position[1] - 2000.0f, position[2]};
    float normal[3];
    BKCollisionTriangle *hit = mapModel_intersectLine(start, end, normal, 0xf800ff0f);
    return hit && (hit->flags & 0x001e0000) ? end[1] : NO_WATER;
}

bool sk64Player_update(void) {
    if (getGameMode() != GAME_MODE_3_NORMAL || bs_getState() != BS_1_IDLE) {
        sActive = false;
        return false;
    }
    if (!sAnimationLoadAttempted) {
        sAnimationLoadAttempted = true;
        sAnimationsLoaded = sk64_load_animations("mario-animations.bin") == 209;
        if (!sAnimationsLoaded) fprintf(stderr, "SK64: could not load mario-animations.bin\n");
    }
    if (!sAnimationsLoaded) return false;

    float position[3];
    playerPosition_get(position);
    if (fabsf(position[0]) >= WORLD_LIMIT || fabsf(position[2]) >= WORLD_LIMIT) {
        sActive = false;
        return false;
    }
    if (!sMapLoaded) {
        sMapLoaded = loadMapSurfaces();
        if (!sMapLoaded) return false;
    }

    // Entrances, scripted events, and teleports can move the host player directly.
    bool starting = !sActive || memcmp(position, sMario.position, sizeof(position)) != 0;
    if (starting) {
        sk64_reset(position[0], position[1], position[2], (s16)(s32)(yaw_get() * (65536.0f / 360.0f)));
        sAccumulator = kTick;
        sPendingPresses = 0;
        sPreviousButtons = 0;
    } else {
        sAccumulator = fmin(sAccumulator + time_getDelta(), 4.0 * kTick);
    }
    sActive = true;

    const OSContPad *pad = joy_getInputsPrimary();
    SK64Input input = {
        .stickX = pad->stick_x, .stickY = pad->stick_y, .buttons = pad->button
    };
    sPendingPresses |= input.buttons & ~sPreviousButtons;
    sPreviousButtons = input.buttons;
    while (sAccumulator >= kTick) {
        input.waterHeight = waterHeight(position);
        input.buttons = sPreviousButtons | sPendingPresses;
        sk64_tick(&input, &sMario);
        memcpy(position, sMario.position, sizeof(position));
        sPendingPresses = 0;
        sAccumulator -= kTick;
    }

    playerPosition_set(sMario.position);
    float velocity[] = {30.0f * sMario.velocity[0], 30.0f * sMario.velocity[1], 30.0f * sMario.velocity[2]};
    baphysics_set_velocity(velocity);
    float yaw = mlNormalizeAngle(sMario.faceAngle[1] * (360.0f / 65536.0f));
    yaw_set(yaw);
    yaw_setIdeal(yaw);
    return true;
}

bool sk64Player_getGrounded(bool *grounded) {
    if (!sActive) return false;
    *grounded = sMario.grounded != 0;
    return true;
}

bool sk64Player_applyCamera(void) {
    if (!sActive) return false;
    float x = sMario.cameraFocus[0] - sMario.cameraPosition[0];
    float y = sMario.cameraFocus[1] - sMario.cameraPosition[1];
    float z = sMario.cameraFocus[2] - sMario.cameraPosition[2];
    const float toDegrees = 57.2957795f;
    viewport_setPosition_vec3f(sMario.cameraPosition);
    viewport_setRotation_f3(atan2f(y, hypotf(x, z)) * toDegrees, atan2f(-x, -z) * toDegrees, 0.0f);
    return true;
}
#endif
