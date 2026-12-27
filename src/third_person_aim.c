#include "modding.h"
#include "global.h"
#include "recomputils.h"
#include "recompconfig.h"
#include "z64player.h"

RECOMP_IMPORT("*", void recomp_get_camera_inputs(float* x, float* y));
RECOMP_IMPORT("*", bool recomp_get_analog_cam_enabled(void));
RECOMP_IMPORT("*", bool recomp_get_inverted_axes(s32* x, s32* y));

extern bool func_800B7128(Player* player);
extern bool func_8082EF20(Player* this);
extern s32 func_8083C62C(Player* this, s32 arg1);
extern s16 func_80832754(Player* this, s32 arg1);
extern s16 func_80832754(Player* this, s32 arg1);
extern s32 func_8083E404(Player* this, f32 arg1, s16 arg2);
extern void func_8083C6E8(Player* this, PlayState* play);

extern Input* sPlayerControlInput;

void aim_third_person(Player* this) {
    return;
}

RECOMP_PATCH s32 func_8083E514(Player* this, f32* arg2, s16* arg3, PlayState* play) {
    s16 temp_v1 = *arg3 - this->parallelYaw;
    u16 var_a2 = ABS_ALT(temp_v1);

    if ((func_800B7128(this) || func_8082EF20(this)) && (this->focusActor == NULL)) {
        s32 inverted_x, inverted_y;
        recomp_get_inverted_axes(&inverted_x, &inverted_y);

        if (recomp_get_analog_cam_enabled()) {
            // --- DUAL-STICK MODE: Right stick aims, left stick moves ---
            f32 rightStickX = 0.0f;
            f32 rightStickY = 0.0f;

            // Check if the look stick / dual-analog camera input is enabled in recomp settings
            // (If your template uses a different signature or helper, swap it here.)
            recomp_get_camera_inputs(&rightStickX, &rightStickY);

            const f32 turnSpeed  = 600.0f; // recomp_get_camera_inputs is usually normalized (-1.0 to 1.0)
            const f32 pitchSpeed = 600.0f;

            // Rotate body yaw freely with right stick X
            if (inverted_x) {
                this->actor.shape.rot.y += (s16)(rightStickX * turnSpeed);
            } else {
                this->actor.shape.rot.y -= (s16)(rightStickX * turnSpeed);
            }
            
            this->actor.world.rot.y  = this->actor.shape.rot.y;
            this->actor.focus.rot.y  = this->actor.shape.rot.y;
            this->parallelYaw        = this->actor.shape.rot.y;

            // Accumulate pitch with right stick Y and clamp
            s32 nextPitch;
            if (inverted_y) {
                nextPitch = this->actor.focus.rot.x - (s16)(rightStickY * pitchSpeed);
            } else {
                nextPitch = this->actor.focus.rot.x + (s16)(rightStickY * pitchSpeed);
            }
            if (nextPitch > 0x3500) {
                nextPitch = 0x3500;
            } else if (nextPitch < -0x3500) {
                nextPitch = -0x3500;
            }
            this->actor.focus.rot.x = (s16)nextPitch;

            // Leave *arg2 and *arg3 intact so the left stick moves freely
        } else {
            // --- SINGLE-STICK FALLBACK: Use left stick to aim, no movement ---
            const f32 turnSpeed  = 12.0f; // N64 sPlayerControlInput->rel.stick range is roughly -60 to +60
            const f32 pitchSpeed = 12.0f;

            if (inverted_x) {
                this->actor.shape.rot.y += (s16)(sPlayerControlInput->rel.stick_x * turnSpeed);
            } else {
                this->actor.shape.rot.y -= (s16)(sPlayerControlInput->rel.stick_x * turnSpeed);
            }
            this->actor.world.rot.y  = this->actor.shape.rot.y;
            this->actor.focus.rot.y  = this->actor.shape.rot.y;
            this->parallelYaw        = this->actor.shape.rot.y;

            *arg2 = 0.0f;
            *arg3 = this->actor.shape.rot.y;

            s32 nextPitch;
            if (inverted_y) {
                nextPitch = this->actor.focus.rot.x + (s16)(sPlayerControlInput->rel.stick_y * pitchSpeed);
            } else {
                nextPitch = this->actor.focus.rot.x - (s16)(sPlayerControlInput->rel.stick_y * pitchSpeed);
            }
            if (nextPitch > 0x3500) {
                nextPitch = 0x3500;
            } else if (nextPitch < -0x3500) {
                nextPitch = -0x3500;
            }
            this->actor.focus.rot.x = (s16)nextPitch;
        }

        // We only pivot head for deku link since he aims with his face, not his arm
        if (this->transformation == PLAYER_FORM_DEKU) {
            this->headLimbRot.x  = this->actor.focus.rot.x;
            this->upperLimbRot.x = 0;
            this->headLimbRot.y  = 0;
            this->upperLimbRot.y = 0;
            this->unk_AA6_rotFlags |= UNKAA6_ROT_FOCUS_X | UNKAA6_ROT_HEAD_X;
        } else {
            // this->headLimbRot.x  = this->actor.focus.rot.x;
            this->headLimbRot.x  = 0;
            this->upperLimbRot.x = this->actor.focus.rot.x;
            this->upperLimbRot.y = 0;
            this->headLimbRot.y  = 0;
            this->unk_AA6_rotFlags |= UNKAA6_ROT_FOCUS_X | UNKAA6_ROT_UPPER_X;
        }
    } else {
        if (this->focusActor != NULL) {
            return func_8083E404(this, *arg2, *arg3);
        }

        func_8083C6E8(this, play);
        if ((*arg2 != 0.0f) && (var_a2 < 0x1770)) {
            return 1;
        }

        if ((Math_SinS(0x4000 - (var_a2 >> 1)) * 200.0f) < *arg2) {
            return -1;
        }
    }
    return 0;
}

