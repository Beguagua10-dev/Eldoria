#include "eldoria/combat.h"

#include <assert.h>
#include <stdio.h>

static void test_dodge_cost_and_invulnerability(void)
{
    EldoriaCombatState state = {0};
    float stamina = 100.0f;
    assert(EldoriaCombatTryDodge(&state, &stamina, 100.0f));
    assert(stamina == 72.0f);
    assert(EldoriaCombatIsInvulnerable(&state));
    assert(!EldoriaCombatTryDodge(&state, &stamina, 100.0f));
    EldoriaCombatUpdate(&state, 0.40f);
    assert(!EldoriaCombatIsInvulnerable(&state));
    EldoriaCombatUpdate(&state, 0.01f);
    assert(EldoriaCombatTryDodge(&state, &stamina, 100.0f));
}

static void test_dodge_requires_stamina(void)
{
    EldoriaCombatState state = {0};
    float stamina = 27.99f;
    assert(!EldoriaCombatTryDodge(&state, &stamina, 100.0f));
    assert(stamina == 27.99f);
}

static void test_combo_chain_and_timeout(void)
{
    EldoriaCombatState state = {0};
    assert(EldoriaCombatNextCombo(&state) == 1.0f);
    assert(EldoriaCombatNextCombo(&state) == 1.22f);
    assert(EldoriaCombatNextCombo(&state) == 1.48f);
    assert(EldoriaCombatNextCombo(&state) == 1.0f);
    EldoriaCombatUpdate(&state, 1.0f);
    assert(EldoriaCombatNextCombo(&state) == 1.0f);
}

static void test_boss_enrage_threshold(void)
{
    assert(!EldoriaBossIsEnraged(false, 1.0f, 100.0f));
    assert(!EldoriaBossIsEnraged(true, 46.0f, 100.0f));
    assert(EldoriaBossIsEnraged(true, 45.0f, 100.0f));
    assert(!EldoriaBossIsEnraged(true, 0.0f, 100.0f));
}

static void test_experience_and_level_bonuses(void)
{
    EldoriaPlayer player = {0};
    player.level = 1;
    player.experience = 0;
    player.health = player.maxHealth = 60.0f;
    player.stamina = player.maxStamina = 50.0f;
    assert(EldoriaCombatGrantExperience(&player, 90) == 0);
    assert(EldoriaCombatGrantExperience(&player, 260) == 2);
    assert(player.level == 3);
    assert(player.experience == 90);
    assert(player.maxHealth == 80.0f);
    assert(player.maxStamina == 64.0f);
    assert(player.health == 80.0f);
    assert(player.stamina == 64.0f);
}

int main(void)
{
    test_dodge_cost_and_invulnerability();
    test_dodge_requires_stamina();
    test_combo_chain_and_timeout();
    test_boss_enrage_threshold();
    test_experience_and_level_bonuses();
    puts("Eldoria combat tests OK");
    return 0;
}
