#ifdef SK64_TRANSPLANT
#include <ultra64.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fast/ucodehandlers.h>
#include <libultraship/bridge/resourcebridge.h>
#include "bk_time.h"
#include "core1/core1.h"
#include "core1/joy.h"
#include "core2/core2.h"
#include "core2/abilityprogress.h"
#include "core2/ba/anim.h"
#include "core2/ba/drone.h"
#include "core2/ba/physics.h"
#include "core2/gc/transition.h"
#include "core2/yaw.h"
#include "functions.h"
#include "port/SK64Player.h"
#include "port/Interpolation/FrameInterpolation.h"
#include "sk64.h"

// Match the signed-short spatial queries in the imported SM64 engine.
enum { NO_WATER = -11000 };
static const double kTick = 1.0 / 30.0;
static SK64State sMario;
static bool sMarioSelected = true;
static bool sMapLoaded;
static bool sActive;
static bool sGroundPoundImpact;
static bool sGameplayPlayer;
static bool sAnimationLoadAttempted;
static bool sAnimationsLoaded;
static float sRenderFloorLift;
static double sAccumulator;
static u16 sPendingPresses;
static u16 sPreviousButtons;
static enum bs_e sHostState;
static enum bswatergroup_e sWaterState;
static float sHostStateFrames;

extern bool sk64Audio_play(u32 soundBits);
extern void sk64Audio_stopAll(void);

bool sk64Player_playHurtSound(void) {
    // SOUND_MARIO_ATTACKED
    return sGameplayPlayer && getGameMode() == GAME_MODE_3_NORMAL && sk64Audio_play(0x240AFF80);
}

void sk64Player_unlockProgression(enum map_e map) {
    if (map_getLevel(map) == 0 || getGameMode() == GAME_MODE_7_ATTRACT_DEMO) return;
    // The note-door tutorial bit is outside the move set.
    const u32 moves = (1u << ABILITY_13_1ST_NOTEDOOR) - 1u;
    ability_setAllLearned(ability_getAllLearned() | moves);
    ability_setAllUsed((1u << (ABILITY_USED_C_TWIRL + 1)) - 1u);
    if (map == MAP_1_SM_SPIRAL_MOUNTAIN) {
        // Match Bottles' completed tutorial before the bridge trigger spawns.
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_1_TALKED_TO_BOTTLES, true);
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_2, true);
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_3_ALL_SM_ABILITIES_LEARNED, true);
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_C, true);
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_F, true);
    }
}

void sk64Player_reset(void) {
    sMapLoaded = false;
    sActive = false;
    sGameplayPlayer = false;
    sRenderFloorLift = 0.0f;
    sHostState = BS_0_NONE;
    sWaterState = BSWATERGROUP_0_NONE;
    sHostStateFrames = 0.0f;
}

static bool marioControlsState(enum bs_e state) {
    switch (state) {
        case BS_1_IDLE:
        case BS_1F_WALK_CREEP:
        case BS_2_WALK_SLOW:
        case BS_3_WALK:
        case BS_4_WALK_FAST:
        case BS_C_SKID:
        case BS_20_LANDING:
        case BS_2F_FALL:
        case BS_5_JUMP:
        case BS_4C_LANDING_IN_WATER:
        case BS_2D_SWIM_IDLE:
        case BS_2E_SWIM:
            return true;
        default:
            return false;
    }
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

static enum bswatergroup_e waterState(float height, float surface) {
    if (surface == NO_WATER || height >= surface - 10.0f) return BSWATERGROUP_0_NONE;
    // SM64 holds Mario's feet below the surface even when his head is above it.
    return height < surface - 140.0f ? BSWATERGROUP_2_UNDERWATER : BSWATERGROUP_1_SURFACE;
}

bool sk64Player_getWaterState(enum bswatergroup_e *state) {
    if (!sActive || !marioControlsState(bs_getState())) return false;
    *state = sWaterState;
    return true;
}

static int probeHostFloor(float x, float z, float top, float bottom, float *height, float normal[3]) {
    float start[] = {x, top, z};
    float end[] = {x, bottom, z};
    // Use the host's player collision mask and exclude water surfaces.
    u32 mask = baMarker_8028D694() | 0x001E0000;
    // A downward ray can meet a steep face before it reaches the floor.
    while (start[1] > bottom && func_80320B98(start, end, normal, mask)) {
        if (normal[1] >= 0.432f) {
            *height = end[1];
            return true;
        }
        start[1] = fminf(start[1], end[1]) - 0.05f;
        end[1] = bottom;
    }
    return false;
}

static int sweepHostWall(const float from[3], float to[3], float radius, float normal[3]) {
    // Keep the sphere at the probe height so a landing remains a floor contact.
    float start[] = {from[0], to[1], from[2]};
    float end[] = {to[0], to[1], to[2]};
    if (start[0] == end[0] && start[2] == end[2]) return false;

    const u32 mask = baMarker_8028D694() | 0x001E0000;
    if (!sk64Player_sweepProps(start, end, radius, normal, mask) || fabsf(normal[1]) >= 0.432f) {
        return false;
    }

    // Retain movement along the wall when walking into it at an angle.
    const float length = hypotf(normal[0], normal[2]);
    if (length < 0.001f) return false;
    normal[0] /= length;
    normal[1] = 0.0f;
    normal[2] /= length;
    float remainingX = to[0] - end[0];
    float remainingZ = to[2] - end[2];
    float inward = remainingX * normal[0] + remainingZ * normal[2];
    if (inward < 0.0f) {
        float slide[] = {to[0] - inward * normal[0], to[1], to[2] - inward * normal[2]};
        float slideNormal[3];
        sk64Player_sweepProps(end, slide, radius, slideNormal, mask);
        memcpy(end, slide, sizeof(end));
    }
    to[0] = end[0];
    to[2] = end[2];
    return true;
}

void sk64Player_updateRenderFloor(void) {
    sRenderFloorLift = 0.0f;
    if (!sGameplayPlayer || player_inWater()) return;

    const enum bs_e state = bs_getState();
    const bool scriptedWalk = state == BS_98_WALK_DRONE &&
        (badrone_get_type() == BA_DRONE_GOTO || badrone_get_type() == BA_DRONE_ENTER);
    const bool transitioning = (!sActive && gctransition_active()) || scriptedWalk;
    if (!transitioning && !(sActive && sMario.grounded)) return;

    float position[3], height, normal[3];
    playerPosition_get(position);
    // Preserve the scripted path, including transitions whose entrance is below the floor.
    float reach = transitioning ? 160.0f : 78.0f;
    if (probeHostFloor(position[0], position[2], position[1] + reach, position[1], &height, normal)) {
        sRenderFloorLift = height - position[1];
    }
}

static void selectBanjo(enum bs_e hostState) {
    enum bs_e nextState = hostState;
    if (sActive) {
        float position[3];
        playerPosition_get(position);
        float depth = waterHeight(position) - position[1];
        if (player_inWater() || depth > 0.0f) {
            nextState = depth > 80.0f ? BS_2B_DIVE_IDLE : BS_2D_SWIM_IDLE;
        } else {
            nextState = sMario.grounded ? BS_1_IDLE : BS_2F_FALL;
            if (sMario.grounded) baphysics_set_vertical_velocity(-1.0f);
        }
        bafalldamage_init();
    }
    sMarioSelected = false;
    sGameplayPlayer = false;
    sActive = false;
    sk64Audio_stopAll();
    if (nextState != hostState) bs_setState(nextState);
    func_8030E6D4(SFX_33_BANJO_AHOO);
}

static SK64Input readMarioInput(void) {
    static const struct {
        s32 hostButton;
        u16 n64Button;
    } buttons[] = {
        {BUTTON_A, A_BUTTON}, {BUTTON_B, B_BUTTON}, {BUTTON_Z, Z_TRIG}
    };
    float rotation[3];
    viewport_getRotation_vec3f(rotation);
    SK64Input input = {
        .viewYaw = (s16)(s32)(rotation[1] * (65536.0f / 360.0f)),
        .useHostCamera = true,
    };
    if (gctransition_8030BDC0()) return input;

    const OSContPad *pad = joy_getInputsPrimary();
    // Use the unscaled analog signal when Lighthouse permits stick input.
    if (bastick_getX() != 0 || bastick_getY() != 0) {
        input.stickX = pad->stick_x;
        input.stickY = pad->stick_y;
    }
    for (size_t i = 0; i < sizeof(buttons) / sizeof(*buttons); ++i) {
        if (bakey_held(buttons[i].hostButton)) input.buttons |= buttons[i].n64Button;
    }
    return input;
}

bool sk64Player_update(void) {
    sGroundPoundImpact = false;
    if (getGameMode() != GAME_MODE_3_NORMAL || map_getLevel(gsworld_getMap()) == 0) {
        sActive = false;
        return false;
    }
    if (player_getTransformation() != TRANSFORM_1_BANJO) {
        sGameplayPlayer = false;
        sActive = false;
        return false;
    }

    enum bs_e hostState = bs_getState();
    // L+R is Lighthouse's dialog skip. Leave control with scripted states.
    bool swap = bakey_pressed(BUTTON_L) && !bakey_held(BUTTON_R) &&
                !gctransition_8030BDC0() && !gcdialog_hasCurrentTextId() &&
                balookat_getState() == 0 && !baflag_isTrue(BA_FLAG_7_TOUCHING_JIGGY) &&
                marioControlsState(hostState);
    if (swap && sMarioSelected) {
        selectBanjo(hostState);
        return false;
    }
    if (!sMarioSelected && !swap) return false;

    if (!sAnimationLoadAttempted) {
        sAnimationLoadAttempted = true;
        sAnimationsLoaded = sk64_load_animations("mario-animations.bin") == 209;
        sk64_set_floor_probe(probeHostFloor);
        sk64_set_wall_sweep(sweepHostWall);
        if (!sAnimationsLoaded) fprintf(stderr, "SK64: could not load mario-animations.bin\n");
    }
    if (!sAnimationsLoaded) return false;
    sGameplayPlayer = sMarioSelected;

    if (hostState != sHostState) {
        sHostState = hostState;
        sHostStateFrames = 0.0f;
    } else {
        sHostStateFrames += 30.0f * time_getDelta();
    }
    if (!marioControlsState(hostState)) {
        sActive = false;
        return false;
    }
    if (player_isStable() && baflag_isTrue(BA_FLAG_7_TOUCHING_JIGGY)) {
        bs_setState(func_8029CA94(hostState));
        sActive = false;
        return false;
    }
    if (player_isStable() && !gctransition_8030BDC0() && bainput_should_look_first_person_camera()) {
        bs_setState(badrone_look());
        sActive = false;
        return false;
    }

    float position[3];
    playerPosition_get(position);
    if (!sMapLoaded) {
        sMapLoaded = loadMapSurfaces();
        if (!sMapLoaded) return false;
    }

    // Entrances, scripted events, and teleports can move the host player directly.
    float offset[3];
    for (int axis = 0; axis < 3; ++axis) offset[axis] = position[axis] - sMario.position[axis];
    bool starting = !sActive || offset[0]*offset[0] + offset[1]*offset[1] + offset[2]*offset[2] > 64.0f*64.0f;
    float surface = waterHeight(position);
    if (starting) {
        s16 angle = (s16)(s32)(yaw_get() * (65536.0f / 360.0f));
        if (!sk64_reset(position[0], position[1], position[2], angle)) {
            sActive = false;
            return false;
        }
        sAccumulator = kTick;
        sPendingPresses = 0;
        sPreviousButtons = 0;
        float velocity[3];
        baphysics_get_velocity(velocity);
        for (int axis = 0; axis < 3; ++axis) velocity[axis] /= 30.0f;
        sk64_resume_motion(velocity, surface);
        sWaterState = waterState(position[1], surface);
    } else {
        sk64_translate(offset, &sMario);
        sAccumulator = fmin(sAccumulator + time_getDelta(), 4.0 * kTick);
    }
    sActive = true;

    SK64Input input = readMarioInput();
    sPendingPresses |= input.buttons & ~sPreviousButtons;
    sPreviousButtons = input.buttons;
    while (sAccumulator >= kTick) {
        bool wasGrounded = sMario.grounded;
        input.waterHeight = surface;
        input.buttons = sPreviousButtons | sPendingPresses;
        if (!sk64_tick(&input, &sMario)) {
            sActive = false;
            return false;
        }
        memcpy(position, sMario.position, sizeof(position));
        surface = waterHeight(position);
        enum bswatergroup_e nextWaterState = waterState(position[1], surface);
        if (sWaterState == BSWATERGROUP_0_NONE && nextWaterState != BSWATERGROUP_0_NONE) {
            func_8030E760(SFX_F_SMALL_WATER_SPLASH, 1.0f, 32000);
        }
        sWaterState = nextWaterState;
        if (!wasGrounded && sMario.grounded && sk64_attack_at(position) == SK64_ATTACK_GROUND_POUND) {
            sGroundPoundImpact = true;
        }
        for (u32 sound; (sound = sk64_next_sound()) != 0;) sk64Audio_play(sound);
        sPendingPresses = 0;
        sAccumulator -= kTick;
    }

    playerPosition_set(sMario.position);
    float velocity[] = {30.0f * sMario.velocity[0], 30.0f * sMario.velocity[1], 30.0f * sMario.velocity[2]};
    baphysics_set_velocity(velocity);
    float yaw = mlNormalizeAngle(sMario.faceAngle[1] * (360.0f / 65536.0f));
    yaw_set(yaw);
    yaw_setIdeal(yaw);
    if (!sMarioSelected) {
        sMarioSelected = true;
        sGameplayPlayer = true;
        // SOUND_MARIO_HERE_WE_GO
        sk64Audio_play(0x240C8080);
    }
    return true;
}

bool sk64Player_getGrounded(bool *grounded) {
    if (!sActive) return false;
    *grounded = sMario.grounded != 0;
    return true;
}

bool sk64Player_groundPoundImpact(void) {
    return sActive && sGroundPoundImpact;
}

bool sk64Player_getHitbox(ActorMarker *marker, enum hitbox_e *hitbox) {
    if (!sActive) return false;
    float angle = sMario.faceAngle[1] * (6.28318530718f / 65536.0f);
    float defaultTarget[] = {sMario.position[0] + sinf(angle), sMario.position[1],
                             sMario.position[2] + cosf(angle)};
    Actor *actor = marker && marker->unk3E_0 ? marker_getActor(marker) : NULL;
    if (sGroundPoundImpact) {
        *hitbox = HITBOX_1_BEAK_BUSTER;
        return true;
    }
    switch (sk64_attack_at(actor ? actor->position : defaultTarget)) {
        case SK64_ATTACK_STRIKE: *hitbox = HITBOX_4_CLAW; break;
        case SK64_ATTACK_KICK: *hitbox = HITBOX_5_PECK; break;
        case SK64_ATTACK_GROUND_POUND: *hitbox = HITBOX_1_BEAK_BUSTER; break;
        case SK64_ATTACK_FAST: *hitbox = HITBOX_2_BEAK_BARGE; break;
        case SK64_ATTACK_STOMP: *hitbox = HITBOX_A_FAST_FALLING; break;
        default: *hitbox = HITBOX_0_NONE; break;
    }
    return true;
}

bool sk64Player_getContactPoint(f32 position[3], s32 probe) {
    if (!sActive) return false;
    playerPosition_get(position);
    position[1] += (probe ? 33.0f : 75.0f) * SK64_MARIO_SCALE;
    if (probe == 0) return true;

    enum hitbox_e hitbox;
    sk64Player_getHitbox(NULL, &hitbox);
    if (hitbox == HITBOX_1_BEAK_BUSTER || (!sMario.grounded && sMario.velocity[1] < 0.0f)) {
        position[1] = playerPosition_getY() + 10.0f;
    }
    if (hitbox == HITBOX_4_CLAW || hitbox == HITBOX_5_PECK || hitbox == HITBOX_2_BEAK_BARGE) {
        const float angle = sMario.faceAngle[1] * (6.28318530718f / 65536.0f);
        position[0] += 32.0f * sinf(angle);
        position[2] += 32.0f * cosf(angle);
    }
    return true;
}

enum { MARIO_JOINT_COUNT = 20, MAX_MARIO_DRAWS = 32 };
typedef struct {
    s16 joint;
    u64 resource;
} MarioDraw;

static SK64Joint sJoints[MARIO_JOINT_COUNT];
static MarioDraw sDraws[MAX_MARIO_DRAWS];
static u32 sDrawCount;
static bool sModelLoadAttempted;

static void loadMarioModel(void) {
    FILE *model = fopen("mario-model.bin", "rb");
    if (!model) return;
    char magic[8];
    u32 jointCount, drawCount;
    if (fread(magic, 1, sizeof(magic), model) == sizeof(magic) &&
        memcmp(magic, "SK64MD01", sizeof(magic)) == 0 &&
        fread(&jointCount, sizeof(jointCount), 1, model) == 1 && jointCount == MARIO_JOINT_COUNT &&
        fread(&drawCount, sizeof(drawCount), 1, model) == 1 && drawCount <= MAX_MARIO_DRAWS &&
        fread(sJoints, sizeof(*sJoints), jointCount, model) == jointCount) {
        for (u32 i = 0; i < drawCount; ++i) {
            s16 joint;
            u16 layer;
            u64 resource;
            if (fread(&joint, sizeof(joint), 1, model) != 1 || joint < 0 || joint >= MARIO_JOINT_COUNT ||
                fread(&layer, sizeof(layer), 1, model) != 1 || layer != 1 ||
                fread(&resource, sizeof(resource), 1, model) != 1) {
                fclose(model);
                return;
            }
            sDraws[i] = (MarioDraw){joint, resource};
        }
        sDrawCount = drawCount;
    }
    fclose(model);
}

static void setMicrocode(Gfx **gfx, UcodeHandlers microcode) {
    // Fast3D recognizes the F3DEX2 load opcode in any current microcode.
    (*gfx)->words.w0 = 0xdd000000 | microcode;
    (*gfx)->words.w1 = 0;
    ++*gfx;
}

bool sk64Player_draw(Gfx **gfx, Mtx **mtx, const f32 origin[3]) {
    if (!sGameplayPlayer || (getGameMode() != GAME_MODE_3_NORMAL && getGameMode() != GAME_MODE_4_PAUSED)) return false;
    if (!sModelLoadAttempted) {
        sModelLoadAttempted = true;
        loadMarioModel();
    }
    if (!sDrawCount) return false;

    Gfx *parts[MAX_MARIO_DRAWS];
    for (u32 i = 0; i < sDrawCount; ++i) {
        parts[i] = ResourceGetDataByCrc(sDraws[i].resource);
        if (!parts[i]) return false;
    }
    float matrices[MARIO_JOINT_COUNT][4][4];
    float pivot[3];
    float walkLift = 0.0f;
    enum bs_e state = bs_getState();
    if (!sActive || !marioControlsState(state) || !sk64_sample_pose(sJoints, MARIO_JOINT_COUNT, matrices)) {
        SK64HostPose pose = SK64_HOST_IDLE;
        float animationTime = state == sHostState ? sHostStateFrames : 0.0f;
        switch (state) {
            case BS_E_OW: case BS_56_RECOIL: case BS_3D_FALL_TUMBLING: pose = SK64_HOST_HURT; break;
            case BS_41_DIE: pose = SK64_HOST_DEATH; break;
            case BS_54_SWIM_DIE: pose = SK64_HOST_DROWN; break;
            case BS_7F_DIVE_OW: pose = SK64_HOST_WATER_HURT; break;
            case BS_44_JIG_JIGGY: case BS_34_JIG_NOTEDOOR: pose = SK64_HOST_CELEBRATE; break;
            case BS_4F_CLIMB_IDLE: case BS_9E_CLIMB_LOCKED:
                pose = SK64_HOST_CLIMB_IDLE;
                break;
            case BS_50_CLIMB_MOVE:
                pose = SK64_HOST_CLIMB_MOVE;
                animationTime = baanim_getTimer();
                if (baphysics_get_vertical_velocity() < 0.0f) animationTime = 1.0f - animationTime;
                break;
            case BS_51_CLIMB_EXIT:
                pose = SK64_HOST_CLIMB_EXIT;
                break;
            default:
                if (baphysics_get_horizontal_velocity() > 30.0f) {
                    pose = SK64_HOST_WALK;
                    // The stock walking cycle dips the sole below its standing height.
                    if (state == BS_98_WALK_DRONE) walkLift = 5.0f;
                }
                break;
        }
        playerPosition_get(pivot);
        s16 angle = (s16)(s32)(yaw_get() * (65536.0f / 360.0f));
        if (!sk64_sample_host_pose(sJoints, MARIO_JOINT_COUNT, matrices, pose,
                                  pivot, angle, animationTime)) return false;
    } else {
        memcpy(pivot, sMario.position, sizeof(pivot));
    }

    float camera[3];
    viewport_getPosition_vec3f(camera);
    gDPPipeSync((*gfx)++);
    gDPSetCycleType((*gfx)++, G_CYC_1CYCLE);
    gDPSetRenderMode((*gfx)++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
    setMicrocode(gfx, ucode_f3d);
    gSPClearGeometryMode((*gfx)++, G_FOG | G_CULL_FRONT);
    gSPSetGeometryMode((*gfx)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH | G_LIGHTING | G_CULL_BACK);
    for (u32 i = 0; i < MARIO_JOINT_COUNT; ++i) {
        for (int axis = 0; axis < 3; ++axis) {
            for (int basis = 0; basis < 3; ++basis) matrices[i][basis][axis] *= SK64_MARIO_SCALE;
            matrices[i][3][axis] = origin[axis] - camera[axis] +
                                  SK64_MARIO_SCALE * (matrices[i][3][axis] - pivot[axis]);
        }
        matrices[i][3][1] += sRenderFloorLift + walkLift;
    }
    FrameInterpolation_RecordOpenChild("SK64Mario", 0);
    for (u32 i = 0; i < sDrawCount; ++i) {
        float (*matrix)[4] = matrices[sDraws[i].joint];
        core1_7F60_guMtxF2L(matrix, *mtx);
        FrameInterpolation_RecordMatrixToMtx(*mtx, matrix);
        gSPMatrix((*gfx)++, (*mtx)++, G_MTX_LOAD | G_MTX_MODELVIEW | (i == 0 ? G_MTX_PUSH : G_MTX_NOPUSH));
        gSPDisplayList((*gfx)++, parts[i]);
    }
    FrameInterpolation_RecordCloseChild();
    gSPPopMatrix((*gfx)++, G_MTX_MODELVIEW);
    gDPPipeSync((*gfx)++);
    setMicrocode(gfx, ucode_f3dex);
    return true;
}
#endif
