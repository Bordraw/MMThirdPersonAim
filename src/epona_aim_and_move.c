// Code adapted from https://github.com/LT-Schmiddy/mm-move-while-aiming-mod/blob/main/src/aim_on_epona.c
// Thanks to LT_Schmiddy for sharing under CC0 license

#include "modding.h"
#include "prevent_bss_reordering.h"
#include "global.h"
#include "z64horse.h"
#include "z64quake.h"
#include "z64rumble.h"
#include "z64shrink_window.h"
#include "recompconfig.h"

#include "overlays/actors/ovl_En_Horse_Game_Check/z_en_horse_game_check.h"
#include "overlays/actors/ovl_En_Horse/z_en_horse.h"

RECOMP_IMPORT("*", bool recomp_get_analog_cam_enabled(void));

typedef enum {
    RECOMP_AIMING_OVERRIDE_OFF = 0,
    RECOMP_AIMING_OVERRIDE_DISABLE_LEFT_STICK = 1,
    RECOMP_AIMING_OVERRIDE_FORCE_RIGHT_STICK = 2
} RecompAimingOverideMode;

typedef enum {
    BOW_OFF = 0,
    BOW_ON = 1,
} BowMoveWhileAimingBehavior;

static bool should_allow_bow_move() {
    BowMoveWhileAimingBehavior can_move = 
        recomp_get_config_u32("bow-move-while-aiming");
    return can_move == BOW_ON && recomp_get_analog_cam_enabled();
}

// Ensure that left stick won't control aim when in dual analog mode
RECOMP_CALLBACK("*", recomp_before_first_person_aiming_update_event)
void aim_with_right_stick_on_epona(PlayState* play, Player* this, bool in_free_look,
                                   RecompAimingOverideMode* aiming_override) {
    if ((this->stateFlags1 & PLAYER_STATE1_800000) && should_allow_bow_move()) {
        *aiming_override = RECOMP_AIMING_OVERRIDE_FORCE_RIGHT_STICK;
    }
}

// The game waits 12 frames before aiming to cover the first person zoom, which shows as a snap in third person
// This function skips that delay for a smoother animation
RECOMP_HOOK("func_8084FD7C") void skip_epona_aim_delay(PlayState* play, Player* this, Actor* actor) {
    if (this->unk_AA5 == PLAYER_UNKAA5_3) {
        this->unk_B86[0] = 0;
    }
}

RECOMP_PATCH s32 EnHorse_PlayerCanMove(EnHorse* this, PlayState* play) {
    Player* player = GET_PLAYER(play);

    // Allow steering while aiming if dual analog is enabled
    bool aimBlocksMovement = !should_allow_bow_move() && 
        (func_800B7128(player) || (player->stateFlags1 & PLAYER_STATE1_100000));

    if (aimBlocksMovement || (player->stateFlags1 & (PLAYER_STATE1_1 | PLAYER_STATE1_20)) ||
        (((this->stateFlags & ENHORSE_FLAG_19) || (this->stateFlags & ENHORSE_FLAG_29)) && !this->inRace) ||
        (this->action == ENHORSE_ACTION_HBA) || (player->actor.flags & ACTOR_FLAG_TALK) ||
        (play->csCtx.state != CS_STATE_IDLE) || (CutsceneManager_GetCurrentCsId() != CS_ID_NONE) ||
        (player->csAction != PLAYER_CSACTION_NONE)) {
        return false;
    }

    return true;
}