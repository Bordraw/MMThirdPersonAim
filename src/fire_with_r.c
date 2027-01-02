// Code adapted from https://github.com/LT-Schmiddy/mm-move-while-aiming-mod/blob/main/src/fire_with_r.c
// Thanks to LT_Schmiddy for sharing under CC0 license

#include "modding.h"
#include "recomputils.h"
#include "recompconfig.h"
#include "global.h"
#include "functions.h"

#define PLAYER_STATE1_SHIELDING PLAYER_STATE1_400000
#define ITEM_IS_BOW(item) ((item == ITEM_BOW) || ((item >= ITEM_BOW_FIRE) && (item <= ITEM_BOW_LIGHT)))
#define ITEM_IS_HOOKSHOT(item) (item == ITEM_HOOKSHOT)

typedef enum {
    OFF = 0,
    ON = 1,
} RFiringBehavior;

// Order matches EquipSlot enum
static u16 slot_to_btn_id[4] = {
    BTN_B,
    BTN_CLEFT,
    BTN_CDOWN,
    BTN_CRIGHT
};

void Player_Action_81(Player* this, PlayState* play); // Shooting Gallery, Cremia's Milk Run

bool Player_isHoldingBow(Player* this) {
    return (
        this->heldItemAction == PLAYER_IA_BOW
        || this->heldItemAction == PLAYER_IA_BOW_FIRE
        || this->heldItemAction == PLAYER_IA_BOW_ICE
        || this->heldItemAction == PLAYER_IA_BOW_LIGHT
        || this->actionFunc == Player_Action_81 // For Bow Mini-Games
        );
}

bool Player_IsFirstPerson(Player* this) {
    return (this->stateFlags1 & PLAYER_STATE1_100000) != 0;
}

bool Player_IsFirstPersonBow(Player* this, PlayState* play) {
    return (Player_isHoldingBow(this)) &&
        Player_IsFirstPerson(this);
}

bool Player_IsFirstPersonHookshot(Player* this, PlayState* play) {
    return (Player_IsHoldingHookshot(this)) &&
        Player_IsFirstPerson(this);
}

bool should_allow_r_firing(Player* this, PlayState* play) {
    RFiringBehavior bow_r = recomp_get_config_u32("fire-bow-with-r");
    RFiringBehavior hookshot_r = recomp_get_config_u32("fire-hookshot-with-r");
    return (
        (bow_r == ON && Player_IsFirstPersonBow(this, play))
        || (hookshot_r == ON && Player_IsFirstPersonHookshot(this, play))
    );
}

bool should_draw_bow_on_epona(Player* this) {
    return (this->stateFlags1 & PLAYER_STATE1_800000) && (recomp_get_config_u32("fire-bow-with-r") == ON);
}

RECOMP_HOOK("Player_UpdateCommon") void pre_Player_UpdateCommon(Player* this, PlayState* play, Input* input) {
    // Kafei Prevention:
    if (this->actor.id != ACTOR_PLAYER) return;

    // We want to draw the bow with R if we are riding Epona
    bool draw_on_epona = should_draw_bow_on_epona(this);

    // Checking if we need to do anything.
    if (draw_on_epona || should_allow_r_firing(this, play)) {
        // Spoof the C Input:
        EquipSlot spoof_button = EQUIP_SLOT_NONE;
        for (EquipSlot i = EQUIP_SLOT_B; i <= EQUIP_SLOT_C_RIGHT; i++) {
            u8 equippedItem = gSaveContext.save.saveInfo.equips.buttonItems[0][i];
            // The bow isn't in Link's hands yet when drawing it on Epona
            if (((draw_on_epona || Player_isHoldingBow(this)) && ITEM_IS_BOW(equippedItem))
                || (Player_IsHoldingHookshot(this) && ITEM_IS_HOOKSHOT(equippedItem))) {
                spoof_button = i;
                break;
            }
        }

        // Do nothing if the weapon isn't on a button
        if (spoof_button == EQUIP_SLOT_NONE) {
            return;
        }

        // Disable shielding state
        this->stateFlags1 &= ~PLAYER_STATE1_SHIELDING;

        // Read if R is pressed/held
        bool r_pressed = input->press.button & BTN_R;
        bool r_held = input->cur.button & BTN_R;

        // Consume inputs so they don't do anything else
        input->press.button &= ~BTN_R;
        input->cur.button &= ~BTN_R;

        if (r_pressed) {
            input->press.button |= slot_to_btn_id[spoof_button];
        }
        if (r_held) {
            input->cur.button |= slot_to_btn_id[spoof_button];
        }
    }
}