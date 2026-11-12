#pragma once

#ifdef SK64_TRANSPLANT
void sk64Player_reset(void);
void sk64Player_unlockProgression(enum map_e map);
bool sk64Player_update(void);
bool sk64Player_playHurtSound(void);
bool sk64Player_applyCamera(void);
void sk64Player_restoreCameraFov(void);
bool sk64Player_getGrounded(bool *grounded);
bool sk64Player_getHitbox(ActorMarker *marker, enum hitbox_e *hitbox);
bool sk64Player_draw(Gfx **gfx, Mtx **mtx);
#endif
