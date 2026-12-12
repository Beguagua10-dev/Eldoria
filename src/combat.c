#include "eldoria/combat.h"

#include <limits.h>
#include <stddef.h>

#define ELDORIA_DODGE_COST_FRACTION 0.28f
#define ELDORIA_DODGE_SECONDS 0.30f
#define ELDORIA_IFRAME_SECONDS 0.38f
#define ELDORIA_COMBO_WINDOW_SECONDS 0.82f

static float ClampTimer(float value, float dt)
{
    return value > dt ? value - dt : 0.0f;
}

void EldoriaCombatUpdate(EldoriaCombatState *state, float dt)
{
    if (state == NULL || dt <= 0.0f) return;
    state->dodgeTimer = ClampTimer(state->dodgeTimer, dt);
    state->invulnerabilityTimer = ClampTimer(state->invulnerabilityTimer, dt);
    state->comboTimer = ClampTimer(state->comboTimer, dt);
    if (state->comboTimer <= 0.0f) state->comboStep = 0;
}

bool EldoriaCombatTryDodge(EldoriaCombatState *state, float *stamina, float maxStamina)
{
    if (state == NULL || stamina == NULL || maxStamina <= 0.0f || state->dodgeTimer > 0.0f) return false;
    float cost = maxStamina * ELDORIA_DODGE_COST_FRACTION;
    if (*stamina < cost) return false;
    *stamina -= cost;
    state->dodgeTimer = ELDORIA_DODGE_SECONDS;
    state->invulnerabilityTimer = ELDORIA_IFRAME_SECONDS;
    return true;
}

bool EldoriaCombatIsInvulnerable(const EldoriaCombatState *state)
{
    return state != NULL && state->invulnerabilityTimer > 0.0f;
}

float EldoriaCombatNextCombo(EldoriaCombatState *state)
{
    if (state == NULL) return 1.0f;
    if (state->comboTimer <= 0.0f) state->comboStep = 0;
    state->comboStep = (state->comboStep % 3) + 1;
    state->comboTimer = ELDORIA_COMBO_WINDOW_SECONDS;
    if (state->comboStep == 2) return 1.22f;
    if (state->comboStep == 3) return 1.48f;
    return 1.0f;
}

bool EldoriaBossIsEnraged(bool boss, float health, float maxHealth)
{
    return boss && maxHealth > 0.0f && health > 0.0f && health <= maxHealth * 0.45f;
}

int EldoriaCombatGrantExperience(EldoriaPlayer *player, int amount)
{
    if (player == NULL || amount <= 0) return 0;
    if (player->experience > INT_MAX - amount) player->experience = INT_MAX;
    else player->experience += amount;

    int gained = 0;
    while (player->level < 99) {
        int threshold = 100 + (player->level - 1) * 60;
        if (player->experience < threshold) break;
        player->experience -= threshold;
        player->level++;
        player->maxHealth += 10.0f;
        player->maxStamina += 7.0f;
        player->health += 20.0f;
        player->stamina += 18.0f;
        if (player->health > player->maxHealth) player->health = player->maxHealth;
        if (player->stamina > player->maxStamina) player->stamina = player->maxStamina;
        gained++;
    }
    return gained;
}
