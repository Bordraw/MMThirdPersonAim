#include "modding.h"
#include "global.h"
#include "recomputils.h"
#include "recompconfig.h"
#include "z64player.h"

RECOMP_IMPORT("*", bool recomp_get_analog_cam_enabled(void));

typedef enum {
    BOW_OFF = 0,
    BOW_ON = 1,
} BowMoveWhileAimingBehavior;

typedef enum {
    HOOKSHOT_OFF = 0,
    HOOKSHOT_ON = 1,
} HookshotMoveWhileAimingBehavior;

typedef enum {
    DEKU_OFF = 0,
    DEKU_ON = 1,
} DekuMoveWhileAimingBehavior;

typedef enum {
    ZORA_OFF = 0,
    ZORA_ON = 1,
} ZoraMoveWhileAimingBehavior;

static bool should_allow_bow_move(Player* this) {
    BowMoveWhileAimingBehavior can_move = 
        recomp_get_config_u32("bow-move-while-aiming");
    return can_move == BOW_ON && (
        (this->heldItemAction == PLAYER_IA_BOW) ||
        (this->heldItemAction == PLAYER_IA_BOW_FIRE) ||
        (this->heldItemAction == PLAYER_IA_BOW_ICE) ||
        (this->heldItemAction == PLAYER_IA_BOW_LIGHT)
    );
}

static bool should_allow_hookshot_move(Player* this) {
    HookshotMoveWhileAimingBehavior can_move = 
        recomp_get_config_u32("hookshot-move-while-aiming");
    return can_move == HOOKSHOT_ON && (this->heldItemAction == PLAYER_IA_HOOKSHOT);
}

static bool should_allow_deku_move(Player* this) {
    DekuMoveWhileAimingBehavior can_move = 
        recomp_get_config_u32("deku-move-while-aiming");
    return can_move == DEKU_ON && (this->transformation == PLAYER_FORM_DEKU);
}

static bool should_allow_zora_move(Player* this) {
    ZoraMoveWhileAimingBehavior can_move = 
        recomp_get_config_u32("zora-move-while-aiming");
    return can_move == ZORA_ON && (this->transformation == PLAYER_FORM_ZORA);
}

extern Input* sPlayerControlInput;

// Mirrors the enum in the recomp's patches/input.h
typedef enum {
    RECOMP_AIMING_OVERRIDE_OFF = 0,
    RECOMP_AIMING_OVERRIDE_DISABLE_LEFT_STICK = 1,
} RecompAimingOverideMode;

extern s32 func_80847190(PlayState* play, Player* this, s32 arg2);

static bool sDisableLeftStickAim;

RECOMP_CALLBACK("*", recomp_before_first_person_aiming_update_event)
void before_first_person_aiming(PlayState* play, Player* this, bool in_free_look, RecompAimingOverideMode* mode) {
    if (sDisableLeftStickAim) {
        *mode = RECOMP_AIMING_OVERRIDE_DISABLE_LEFT_STICK;
    }
}

// Aims through func_80847190 to keep the recomp's mouse and gyro support, then turns Link to match
static void aim_and_turn(Player* this, PlayState* play, bool disableLeftStick) {
    this->actor.focus.rot.y = this->actor.shape.rot.y;

    sDisableLeftStickAim = disableLeftStick;
    func_80847190(play, this, 0);
    sDisableLeftStickAim = false;

    this->actor.shape.rot.y = this->actor.focus.rot.y;
    this->actor.world.rot.y = this->actor.focus.rot.y;
    this->parallelYaw       = this->actor.focus.rot.y;
}

extern bool func_800B7128(Player* player);
extern bool func_8082EF20(Player* this);
extern s32 func_8083E514(Player* this, f32* arg2, s16* arg3, PlayState* play);

// State captured on entry to func_8083E514, so vanilla's aiming changes can be undone on return
static Player* sAimPlayer;
static PlayState* sAimPlay;
static f32* sAimSpeed;
static s16* sAimYaw;
static f32 sSavedSpeed;
static s16 sSavedYaw;
static s16 sSavedPitch;
static u8 sSavedRotFlags;

// Store relevant state before calling func_8083E514 so it can be restored afterwards
RECOMP_HOOK("func_8083E514") void pre_func_8083E514(Player* this, f32* arg2, s16* arg3, PlayState* play) {
    sAimPlayer = NULL;

    // Store relevant state for restoring in return hook
    if ((func_800B7128(this) || func_8082EF20(this)) && (this->focusActor == NULL)) {
        sAimPlayer = this;
        sAimPlay = play;
        sAimSpeed = arg2;
        sAimYaw = arg3;
        sSavedSpeed = *arg2;
        sSavedYaw = *arg3;
        sSavedPitch = this->actor.focus.rot.x;
        sSavedRotFlags = this->unk_AA6_rotFlags;
    }
}

// Override func_8083E514 with desired move and aiming behavior for third-person aiming
RECOMP_HOOK_RETURN("func_8083E514") void post_func_8083E514(void) {
    Player* this = sAimPlayer;

    if (this == NULL) {
        return;
    }

    *sAimSpeed = sSavedSpeed;
    *sAimYaw = sSavedYaw;
    this->actor.focus.rot.x = sSavedPitch;
    this->unk_AA6_rotFlags = sSavedRotFlags;

    // With analog cam, the right stick aims, so the left stick can move in the modes enabled in settings
    bool canMove = recomp_get_analog_cam_enabled() && (
        should_allow_bow_move(this) ||
        should_allow_hookshot_move(this) ||
        should_allow_deku_move(this) ||
        should_allow_zora_move(this)
    );

    aim_and_turn(this, sAimPlay, canMove);

    if (!canMove) {
        *sAimSpeed = 0.0f;
        *sAimYaw = this->actor.shape.rot.y;
    }

    // We only pivot head for deku link since he aims with his face, not his arm
    if (this->transformation == PLAYER_FORM_DEKU) {
        this->headLimbRot.x  = this->actor.focus.rot.x;
        this->upperLimbRot.x = 0;
        this->headLimbRot.y  = 0;
        this->upperLimbRot.y = 0;
        this->unk_AA6_rotFlags |= UNKAA6_ROT_FOCUS_X | UNKAA6_ROT_HEAD_X;
    } else {
        this->headLimbRot.x  = 0;
        this->upperLimbRot.x = this->actor.focus.rot.x;
        this->upperLimbRot.y = 0;
        this->headLimbRot.y  = 0;
        this->unk_AA6_rotFlags |= UNKAA6_ROT_FOCUS_X | UNKAA6_ROT_UPPER_X;
    }
}

extern s32 Player_CalcSpeedAndYawFromControlStick(PlayState* play, Player* this, f32* outSpeedTarget, s16* outYawTarget,
                                           f32 speedMode);

// Normally this function would return 0 if you are in aiming mode, so we spoof it
s32 Spoofed_GetMovementSpeedAndYaw(Player* this, f32* outSpeedTarget, s16* outYawTarget, f32 speedMode,
                                  PlayState* play) {
    u8 savedUnk = this->unk_AA5;
    // Prevents CalcSpeedAndYawFromControlStick from returning early due to aiming mode
    this->unk_AA5 = PLAYER_UNKAA5_0;
    if (!Player_CalcSpeedAndYawFromControlStick(play, this, outSpeedTarget, outYawTarget, speedMode)) {
        *outYawTarget = this->parallelYaw;
        this->unk_AA5 = savedUnk;
        return false;
    }
    this->unk_AA5 = savedUnk;

    *outYawTarget += Camera_GetInputDirYaw(GET_ACTIVE_CAM(play));
    return true;
}

extern void func_8083EE60(Player* this, PlayState* play);
extern void func_8083E8E0(Player* this, f32 arg1, s16 arg2);
extern void func_8083F27C(PlayState* play, Player* this);
extern void func_8083F57C(Player* this, PlayState* play);

// Queues the leg animation that matches the movement direction relative to where Link faces
static void load_aim_move_anim(Player* this, PlayState* play) {
    s16 moveAngle = this->yaw - this->actor.shape.rot.y;
    s32 absAngle = ABS_ALT(moveAngle);

    if ((this->speedXZ == 0.0f) || (absAngle <= 0x2000)) {
        func_8083F57C(this, play);
    } else if (absAngle >= 0x6000) {
        func_8083EE60(this, play);
    } else {
        void* savedAnimation = this->skelAnime.animation;

        // Steps the left/right blend weight toward the direction of travel
        func_8083E8E0(this, this->speedXZ, this->yaw);
        func_8083F27C(play, this);

        // Restored so the upper body's idle check still sees the aiming stance once Link stops
        this->skelAnime.animation = savedAnimation;
    }
}

extern void func_808475B4(Player* this);
extern void func_8084748C(Player* this, f32* speed, f32 speedTarget, s16 yawTarget);
extern s32 Player_DecelerateToZero(Player* this);
extern s32 Player_IsUsingZoraBoomerang(Player* this);
extern bool Player_UpdateUpperBody(Player* this, PlayState* play);
extern s32 Player_UpdateHostileLockOn(Player* this);
extern s32 func_8083868C(PlayState* play, Player* this);
extern PlayerItemAction Player_ItemToItemAction(Player* this, ItemId item);
extern bool func_8082EF20(Player* this);
extern s32 Player_ActionHandler_Talk(Player* this, PlayState* play);
extern void func_80839ED0(Player* this, PlayState* play);
extern s32 func_8083A4A4(Player* this, f32* speedTarget, s16* yawTarget, f32 decelerationRate);
extern void func_8083CB58(Player* this, f32 arg1, s16 arg2);

// Port parallel targeting logic to first-person aiming
RECOMP_PATCH void Player_Action_43(Player* this, PlayState* play) {
    if (this->stateFlags1 & PLAYER_STATE1_8000000) {
        func_808475B4(this);
        func_8084748C(this, &this->speedXZ, 0.0f, this->actor.shape.rot.y);
    } else if (this->unk_AA5 != PLAYER_UNKAA5_3) {
        Player_DecelerateToZero(this);
    }

    if (this->unk_AA5 == PLAYER_UNKAA5_3) {
        
        // Animation tasks run in queue order: the walk must be queued before the upper body overlay
        load_aim_move_anim(this, play);

        if (func_800B7118(this) || Player_IsUsingZoraBoomerang(this)) {
            Player_UpdateUpperBody(this, play);
        }
    }

    if (((this->unk_AA5 == PLAYER_UNKAA5_2) && !(play->actorCtx.flags & ACTORCTX_FLAG_PICTO_BOX_ON)) ||
        ((this->unk_AA5 != PLAYER_UNKAA5_2) &&
         ((((this->csAction != PLAYER_CSACTION_NONE) || ((u32)this->unk_AA5 == PLAYER_UNKAA5_0) ||
            (this->unk_AA5 >= PLAYER_UNKAA5_5) || Player_UpdateHostileLockOn(this) || (this->focusActor != NULL) ||
            (func_8083868C(play, this) == CAM_MODE_NORMAL) ||
            ((this->unk_AA5 == PLAYER_UNKAA5_3) &&
             (((Player_ItemToItemAction(this, Inventory_GetBtnBItem(play)) != this->heldItemAction) &&
               CHECK_BTN_ANY(sPlayerControlInput->press.button, BTN_B)) ||
              CHECK_BTN_ANY(sPlayerControlInput->press.button, BTN_R | BTN_A) ||
              Player_FriendlyLockOnOrParallel(this) || (!func_800B7128(this) && !func_8082EF20(this))))) ||
           ((this->unk_AA5 == PLAYER_UNKAA5_1) &&
            CHECK_BTN_ANY(sPlayerControlInput->press.button,
                          BTN_CRIGHT | BTN_CLEFT | BTN_CDOWN | BTN_CUP | BTN_R | BTN_B | BTN_A))) ||
          Player_ActionHandler_Talk(this, play)))) {
        func_80839ED0(this, play);
        Audio_PlaySfx(NA_SE_SY_CAMERA_ZOOM_UP);
    } else if (this->unk_AA5 != PLAYER_UNKAA5_3) {
        // Legacy first-person aiming rotation only for non-weapon modes (C-Up / Pictograph)
        if (DECR(this->av2.actionVar2) == 0) {
            if (func_801240DC(this)) {
                this->unk_AA6_rotFlags |= UNKAA6_ROT_FOCUS_X | UNKAA6_ROT_FOCUS_Y | UNKAA6_ROT_UPPER_X;
            } else {
                this->actor.shape.rot.y = func_80847190(play, this, 0);
            }
        }
        this->yaw = this->actor.shape.rot.y;
    } else {
        f32 speedTarget = 0.0f;
        s16 yawTarget = this->yaw;

        Spoofed_GetMovementSpeedAndYaw(this, &speedTarget, &yawTarget, 0.0f, play);
        func_8083E514(this, &speedTarget, &yawTarget, play);

        // From a standstill, face the stick at once or func_8083A4A4 would block backwards movement
        if (this->speedXZ == 0.0f) {
            this->yaw = yawTarget;
        }

        // Brake before reversing direction
        if (!func_8083A4A4(this, &speedTarget, &yawTarget, R_DECELERATE_RATE / 100.0f)) {
            func_8083CB58(this, speedTarget, yawTarget);
        }
    }
}