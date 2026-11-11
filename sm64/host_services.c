/* Generated SM64-only services. Banjo owns world/audio/saves. */
#include "audio/data.h"
#include "audio/external.h"
#include "behavior_data.h"
#include "engine/geo_layout.h"
#include "engine/graph_node.h"
#include "game/area.h"
#include "game/behavior_actions.h"
#include "game/debug.h"
#include "game/game_init.h"
#include "game/hud.h"
#include "game/ingame_menu.h"
#include "game/level_update.h"
#include "game/main.h"
#include "game/memory.h"
#include "game/moving_texture.h"
#include "game/obj_behaviors.h"
#include "game/object_helpers.h"
#include "game/object_list_processor.h"
#include "game/paintings.h"
#include "game/print.h"
#include "game/rendering_graph_node.h"
#include "game/rumble_init.h"
#include "game/save_file.h"
#include "game/sound_init.h"
#include "game/spawn_sound.h"
#include "goddard/renderer.h"
#include "sm64.h"

void FrameInterpolation_RecordCloseChild() {}
void FrameInterpolation_RecordMatrixMtxFToMtx() {}
void FrameInterpolation_RecordMatrixPosRotZXY() {}
void FrameInterpolation_RecordMatrixRotateXYCoords() {}
void FrameInterpolation_RecordMatrixTranslate() {}
void FrameInterpolation_RecordOpenChild() {}
void FrameInterpolation_ShouldInterpolateFrame() {}
const BehaviorScript bhvBeginningLakitu[1] = {0};
const BehaviorScript bhvBeginningPeach[1] = {0};
const BehaviorScript bhvBobomb[1] = {0};
const BehaviorScript bhvBowser[1] = {0};
const BehaviorScript bhvBowserKeyCourseExit[1] = {0};
const BehaviorScript bhvBowserKeyUnlockDoor[1] = {0};
const BehaviorScript bhvCarrySomething3[1] = {0};
const BehaviorScript bhvCarrySomething4[1] = {0};
const BehaviorScript bhvCarrySomething5[1] = {0};
const BehaviorScript bhvCelebrationStar[1] = {0};
const BehaviorScript bhvCloud[1] = {0};
const BehaviorScript bhvEndBirds1[1] = {0};
const BehaviorScript bhvEndBirds2[1] = {0};
const BehaviorScript bhvEndPeach[1] = {0};
const BehaviorScript bhvEndToad[1] = {0};
const BehaviorScript bhvGiantPole[1] = {0};
const BehaviorScript bhvJumpingBox[1] = {0};
const BehaviorScript bhvKoopaShellUnderwater[1] = {0};
const BehaviorScript bhvMetalCap[1] = {0};
const BehaviorScript bhvNormalCap[1] = {0};
const BehaviorScript bhvSparkleSpawn[1] = {0};
const BehaviorScript bhvStarKeyCollectionPuffSpawner[1] = {0};
const BehaviorScript bhvStaticObject[1] = {0};
const BehaviorScript bhvTree[1] = {0};
const BehaviorScript bhvUnlockDoorStar[1] = {0};
const BehaviorScript bhvVanishCap[1] = {0};
const BehaviorScript bhvWingCap[1] = {0};
void bhv_spawn_star_no_level_exit(u32 unused) {  }
void clear_time_stop_flags(s32 flags) {  }
void create_dialog_box(s16 dialog) {  }
void create_dialog_box_with_response(s16 dialog) {  }
void create_dialog_box_with_var(s16 dialog, s32 dialogVar) {  }
void create_dialog_inverted_box(s16 dialog) {  }
s32 cur_obj_check_if_near_animation_end(void) { return 0; }
void cur_obj_disable_rendering(void) {  }
void cur_obj_enable_rendering(void) {  }
void cur_obj_hide(void) {  }
void cur_obj_init_animation_with_sound(s32 animIndex) {  }
void cur_obj_play_sound_1(s32 soundMagic) {  }
void cur_obj_play_sound_2(s32 soundMagic) {  }
void cur_obj_scale(f32 scale) {  }
void cur_obj_set_pos_via_transform(void) {  }
s32 cur_obj_update_dialog_with_cutscene(s32 actionArg, s32 dialogFlags, s32 cutsceneTable, s32 dialogID) { return 0; }
void disable_background_sound(void) {  }
void disable_time_stop(void) {  }
void dl_rgba16_begin_cutscene_msg_fade(void) {  }
void dl_rgba16_stop_cutscene_msg_fade(void) {  }
void drop_queued_background_music(void) {  }
void enable_background_sound(void) {  }
void enable_time_stop(void) {  }
void fade_into_special_warp(u32 arg, u32 color) {  }
void fadeout_cap_music(void) {  }
void fadeout_level_music(s16 fadeTimer) {  }
void func_sh_8024C89C(s16 a0) {  }
void func_sh_8024CA04(void) {  }
u16 gAreaUpdateCounter = {0};
u32 gAudioRandom = {0};
s16 gCheckingSurfaceCollisionsForCamera = {0};
struct GraphNodePerspective *gCurGraphNodeCamFrustum = {0};
struct GraphNodeCamera *gCurGraphNodeCamera = {0};
struct GraphNodeMasterList *gCurGraphNodeMasterList = {0};
struct GraphNodeObject *gCurGraphNodeObject = {0};
struct GraphNodeRoot *gCurGraphNodeRoot = {0};
s16 gCurrActNum = {0};
s16 gCurrAreaIndex = {0};
s16 gCurrCourseNum = {0};
struct CreditsEntry *gCurrCreditsEntry = {0};
struct DemoInput *gCurrDemoInput = {0};
s16 gCurrLevelNum = {0};
s16 gCurrSaveFileNum = {0};
s32 gDialogResponse = {0};
s16 gFindFloorIncludeSurfaceIntangible = {0};
f32 gGlobalSoundSource[3] = {0};
u32 gGlobalTimer = {0};
u8 gLastCompletedCourseNum = {0};
u8 gLastCompletedStarNum = {0};
bool gNeverEnteredCastle = {0};
struct NumTimesCalled gNumCalls = {0};
s32 gNumFindFloorMisses = {0};
s32 gNumStaticSurfaces = {0};
struct GraphNode gObjParentGraphNode = {0};
f32 gPaintingMarioYEntry = {0};
struct Painting *gRipplingPainting = {0};
s32 gRumblePakTimer = {0};
s16 gSaveOptSelectIndex = {0};
s8 gShowDebugText = {0};
u8 gSpecialTripleJump = {0};
s32 gSurfaceNodesAllocated = {0};
s32 gSurfacesAllocated = {0};
u32 gTimeStopState = {0};
struct WarpTransition gWarpTransition = {0};
void gd_copy_p1_contpad(OSContPad *p1cont) {  }
s32 gd_sfx_to_play(void) { return 0; }
void gd_vblank(void) {  }
Gfx *gdm_gettestdl(s32 id) { return 0; }
u8 is_rumble_finished_and_queue_empty(void) { return 0; }
u8 is_sequence_playing(u16 seqId) { return 0; }
u16 level_control_timer(s32 timerOp) { return 0; }
s16 level_trigger_warp(struct MarioState *m, s32 warpOp) { return 0; }
void load_level_init_text(u32 arg) {  }
void lower_background_noise(s32 a) {  }
void obj_mark_for_deletion(struct Object *obj) {  }
void override_viewport_and_clip(Vp *a, Vp *b, u8 c, u8 d, u8 e) {  }
void play_cap_music(u16 seqArgs) {  }
void play_course_clear(void) {  }
void play_cutscene_music(u16 seqArgs) {  }
void play_infinite_stairs_music(void) {  }
void play_menu_sounds(s16 soundMenuFlags) {  }
void play_music(u8 player, u16 seqArgs, u16 fadeTimer) {  }
void play_peachs_jingle(void) {  }
void play_shell_music(void) {  }
void play_sound(s32 soundBits, f32 *pos) {  }
void play_toads_jingle(void) {  }
void play_transition(s16 transType, s16 time, u8 red, u8 green, u8 blue) {  }
void print_credits_str_ascii(s16 x, s16 y, const char *str) {  }
void print_debug_top_down_mapinfo(const char * str, s32 number) {  }
void print_text_fmt_int(s32 x, s32 y, const char *str, s32 n) {  }
void queue_rumble_data(s16 a0, s16 a1) {  }
void raise_background_noise(s32 a) {  }
void reset_cutscene_msg_fade(void) {  }
void reset_rumble_timers(void) {  }
void reset_rumble_timers_2(s32 a0) {  }
void save_file_clear_flags(u32 flags) {  }
void save_file_collect_star_or_key(s16 coinScore, s16 starIndex) {  }
void save_file_do_save(s32 fileIndex) {  }
s32 save_file_get_cap_pos(Vec3s capPos) { return 0; }
u32 save_file_get_flags(void) { return 0; }
u32 save_file_get_star_flags(s32 fileIndex, s32 courseIndex) { return 0; }
s32 save_file_get_total_star_count(s32 fileIndex, s32 minCourse, s32 maxCourse) { return 0; }
void save_file_set_cap_pos(s16 x, s16 y, s16 z) {  }
void save_file_set_flags(u32 flags) {  }
void seq_player_lower_volume(u8 player, u16 fadeDuration, u8 percentage) {  }
void seq_player_unlower_volume(u8 player, u16 fadeDuration) {  }
void set_cutscene_message(s16 xOffset, s16 yOffset, s16 msgIndex, s16 msgDuration) {  }
void set_hud_camera_status(s16 status) {  }
void set_menu_mode(s16 mode) {  }
void set_sound_moving_speed(u8 bank, u8 speed) {  }
void set_text_array_x_y(s32 xOffset, s32 yOffset) {  }
void set_time_stop_flags(s32 flags) {  }
void sound_banks_enable(u8 player, u16 bankMask) {  }
void spawn_fixed_star(s32 star, f32 x, f32 y, f32 z) {  }
void spawn_mist_from_global(void) {  }
void spawn_wind_particles(s16 pitch, s16 yaw) {  }
void stop_cap_music(void) {  }
void stop_shell_music(void) {  }
void stop_sound(u32 soundBits, f32 *pos) {  }
