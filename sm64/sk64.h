#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define SK64_WORLD_LIMIT 32768
#define SK64_MARIO_SCALE 0.90f
#ifdef SK64_BUILD
#define SK64_API __declspec(dllexport)
#else
#define SK64_API __declspec(dllimport)
#endif

typedef struct {
    int16_t vertices[3][3];
    int16_t type;
    uint16_t terrain;
} SK64Surface;
typedef int (*SK64FloorProbe)(float x, float z, float top, float bottom,
                              float* height, float normal[3]);
typedef int (*SK64WallSweep)(const float from[3], float to[3], float radius, float normal[3]);
typedef struct {
    int16_t translation[3];
    int16_t parent;
} SK64Joint;
typedef struct {
    int16_t stickX, stickY;
    uint16_t buttons;
    float waterHeight;
    int16_t viewYaw;
    uint8_t useHostCamera;
} SK64Input;
typedef struct {
    float position[3], velocity[3];
    float cameraPosition[3], cameraFocus[3], cameraFov;
    int16_t faceAngle[3];
    int16_t animation, animationFrame;
    uint32_t action, flags, particles;
    int16_t health;
    uint8_t grounded, attack;
    float forwardVelocity;
} SK64State;

typedef enum {
    SK64_ATTACK_NONE,
    SK64_ATTACK_STRIKE,
    SK64_ATTACK_KICK,
    SK64_ATTACK_GROUND_POUND,
    SK64_ATTACK_FAST,
    SK64_ATTACK_STOMP
} SK64Attack;

typedef enum {
    SK64_HOST_IDLE,
    SK64_HOST_WALK,
    SK64_HOST_HURT,
    SK64_HOST_DEATH,
    SK64_HOST_WATER_HURT,
    SK64_HOST_CELEBRATE,
    SK64_HOST_DROWN,
    SK64_HOST_CLIMB_IDLE,
    SK64_HOST_CLIMB_MOVE,
    SK64_HOST_CLIMB_EXIT
} SK64HostPose;

SK64_API unsigned sk64_abi_version(void);
SK64_API int sk64_load_animations(const char* filename);
SK64_API int sk64_set_surfaces(const SK64Surface*, uint32_t count);
SK64_API void sk64_set_floor_probe(SK64FloorProbe probe);
SK64_API void sk64_set_wall_sweep(SK64WallSweep sweep);
SK64_API int sk64_reset(float x, float y, float z, int16_t yaw);
SK64_API int sk64_tick(const SK64Input*, SK64State*);
SK64_API void sk64_set_health(int16_t health);
SK64_API void sk64_set_action(uint32_t action);
SK64_API int sk64_sample_pose(const SK64Joint* joints, uint32_t count, float matrices[][4][4]);
// elapsed is in animation frames, except CLIMB_MOVE, which takes a normalized cycle phase.
SK64_API int sk64_sample_host_pose(const SK64Joint* joints, uint32_t count, float matrices[][4][4],
                                 SK64HostPose pose, const float position[3], int16_t yaw, float elapsed);
SK64_API void sk64_resume_motion(const float velocity[3], float waterHeight);
SK64_API void sk64_translate(const float offset[3], SK64State* state);
SK64_API uint32_t sk64_next_sound(void);
SK64_API SK64Attack sk64_attack_at(const float position[3]);
#ifdef __cplusplus
}
#endif
