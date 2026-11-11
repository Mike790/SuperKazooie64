#pragma once

#ifdef SK64_TRANSPLANT
void sk64Player_reset(void);
bool sk64Player_update(void);
bool sk64Player_applyCamera(void);
bool sk64Player_getGrounded(bool *grounded);
#endif
