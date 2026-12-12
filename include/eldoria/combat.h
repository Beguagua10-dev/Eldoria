#ifndef ELDORIA_COMBAT_H
#define ELDORIA_COMBAT_H

#include "eldoria/types.h"

typedef struct EldoriaCombatState {
    float dodgeTimer;
    float invulnerabilityTimer;
    float comboTimer;
    int comboStep;
    Vector3 dodgeDirection;
} EldoriaCombatState;

void EldoriaCombatUpdate(EldoriaCombatState *state, float dt);
bool EldoriaCombatTryDodge(EldoriaCombatState *state, float *stamina, float maxStamina);
bool EldoriaCombatIsInvulnerable(const EldoriaCombatState *state);
float EldoriaCombatNextCombo(EldoriaCombatState *state);
bool EldoriaBossIsEnraged(bool boss, float health, float maxHealth);
int EldoriaCombatGrantExperience(EldoriaPlayer *player, int amount);

#endif
