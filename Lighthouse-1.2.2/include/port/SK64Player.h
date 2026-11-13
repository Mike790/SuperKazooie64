#pragma once

#ifdef SK64_TRANSPLANT
void sk64Player_reset(void);
void sk64Player_unlockProgression(enum map_e map);
bool sk64Player_update(void);
bool sk64Player_playHurtSound(void);
bool sk64Player_getGrounded(bool *grounded);
void sk64Player_updateHostFloor(void);
void sk64Player_updateScriptedFloor(void);
bool sk64Player_getHitbox(ActorMarker *marker, enum hitbox_e *hitbox);
bool sk64Player_groundPoundImpact(void);
bool sk64Player_getContactPoint(f32 position[3], s32 probe);
bool sk64Player_draw(Gfx **gfx, Mtx **mtx, const f32 origin[3]);
#endif
