#include "modding.h"
#include "global.h"
#include "recomputils.h"
#include "recompconfig.h"
#include "z64player.h"
#include "z64play.h"
#include "z64camera.h"
#include "overlays/actors/ovl_En_Test3/z_en_test3.h"

typedef enum {
    OFF = 0,
    ON = 1,
} MinigameBehavior;

void Player_Action_81(Player* this, PlayState* play); // Shooting Gallery, Cremia's Milk Run

bool should_be_first_person(PlayState* play, Player* this) {
    MinigameBehavior firstPersonMinigames = recomp_get_config_u32("first_person_minigames");

    recomp_printf("should_be_first_person: action_81=%p firstPersonMinigames=%d\n", 
        this->actionFunc == Player_Action_81, firstPersonMinigames);

    // For Bow Mini-Games we have the option to be in first person
    return this->actionFunc == Player_Action_81 && firstPersonMinigames == ON;
}

// Redirect first person aiming to over the shoulder view
RECOMP_PATCH s32 func_8083868C(PlayState* play, Player* this) {
    s32 camMode;
    Camera* camera;

    if (this->unk_AA5 == PLAYER_UNKAA5_3) {
        if (func_800B7118(this)) {
            if (should_be_first_person(play, this)) {
                if (this->transformation == PLAYER_FORM_HUMAN) {
                    camMode = CAM_MODE_SLINGSHOT;
                } else if (this->transformation == PLAYER_FORM_DEKU) {
                    camMode = CAM_MODE_DEKUSHOOT;
                } else {
                    camMode = CAM_MODE_BOWARROW;
                }
            } else {
                // Redirect all aimed weapon modes to third-person aim camera mode
                camMode = CAM_MODE_BOWARROWZ;
            }
        } else {
            // Zora fin targeting is already in third person
            camMode = CAM_MODE_ZORAFIN;
        }
    } else {
        camMode = CAM_MODE_FIRSTPERSON;
    }

    camera = (this->actor.id == ACTOR_PLAYER) ? Play_GetCamera(play, CAM_ID_MAIN)
                                              : Play_GetCamera(play, ((EnTest3*)this)->subCamId);

    return Camera_ChangeMode(camera, camMode);
}
