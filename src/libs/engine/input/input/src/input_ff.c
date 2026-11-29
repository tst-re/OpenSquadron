/**
 * @file input_ff.c
 * @brief Force-feedback subsystem.
 *
 * Architecture (template reuse): @c di_InitJoystickFF enumerates
 * effect types via @c EnumEffects (callback fills
 * @c di_ff_effect_entry slots) and then creates ONE Sine-wave
 * periodic effect per joystick via
 * @c di_CreateJoystickSineEffect_584BA0, stored in
 * @c ffState.effect. Gameplay-triggered rumbles bind a keyCode to
 * this template via @c input_StartFFEffect_584C50, which calls
 * @c IDirectInputEffect::SetParameters with DIEP_DURATION |
 * DIEP_START to retune the duration and (re)start the effect -- no
 * per-event @c CreateEffect calls.
 *
 * Bodies (binary order):
 *   - input_FindFreeKeySlot_584B20
 *   - input_ReleaseKey_584B70
 *   - di_CreateJoystickSineEffect_584BA0
 *   - input_StartFFEffect_584C50
 *   - input_StopFFKey_584D50
 *   - input_IsFFKeyActive_584DF0
 *   - input_StopAllActiveFFEffects_584E20
 *   - input_PollActiveKeys_584ED0
 *   - di_EnumEffectsCallback_584F30
 *   - di_InitJoystickFF_585230
 *   - di_ReleaseJoystickFF_5852A0
 *   - input_StopAllPendingFFEffects_5852F0
 *   - input_StopPendingFFEffectsForLock_586200
 *
 * Original source file: input.c (binary).
 */

#include <string.h>

#include "boot/app_state.h"
#include "boot/log.h"

#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  Forward decls -- gsys allocator (__stdcall ABI)                    */
/* ------------------------------------------------------------------ */

extern void *__stdcall gsys_Malloc_5846F0(unsigned int size, unsigned int flags);
extern void  __stdcall gsys_free_584960(void *p);

/* ------------------------------------------------------------------ */
/*  Global storage owned by FF subsystem                               */
/* ------------------------------------------------------------------ */

struct di_ff_effect_list *di_CurrentFFEffectList_6DEBD0;

/* Sine-effect axis offsets + polar-direction constants. The binary
 * keeps these in rdata at @c 0x63D834 / @c 0x63D83C; preserved as
 * file-scope mutable arrays here so their addresses stay stable for
 * the @c DIEFFECT.rgdwAxes / .rglDirection pointers, just as they
 * were in the binary. */
static DWORD di_FFEffect_AxisOffsets_63D834[2] = { 0u, 4u };
static LONG  di_FFEffect_Direction_63D83C      = 45000;

/* ------------------------------------------------------------------ */
/*  Slot helpers                                                       */
/* ------------------------------------------------------------------ */

/** @brief Claim the first empty FF key slot with a fresh key code; returns the slot index, or -1 if all
 *  16 are in use. */
int input_FindFreeKeySlot_584B20(void) {
    int slot;
    int newKeyCode;

    for (slot = 0; slot < 16; ++slot) {
        if (di_ActiveKeySlots_7ACEE0[slot].key.keyCode == -1) {
            break;
        }
    }
    if (slot >= 16) {
        return -1;
    }

    newKeyCode = (int)((unsigned int)di_NextFFKeyCode_6DE5C8 + 1u);
    di_NextFFKeyCode_6DE5C8 = newKeyCode;
    if (newKeyCode == -1) {
        newKeyCode              = 0;
        di_NextFFKeyCode_6DE5C8 = 0;
    }
    di_ActiveKeySlots_7ACEE0[slot].key.keyCode = newKeyCode;
    return slot;
}

/** @brief Release every FF slot holding the key code (frees the binding, keyCode = -1). */
void input_ReleaseKey_584B70(int keyCode) {
    int slot;
    for (slot = 0; slot < 16; ++slot) {
        struct di_key_entry *e = &di_ActiveKeySlots_7ACEE0[slot].key;
        if (e->keyCode == keyCode) {
            if (e->ffBinding != NULL) {
                gsys_free_584960(e->ffBinding);
                e->ffBinding = NULL;
            }
            e->keyCode = -1;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  di_CreateJoystickSineEffect_584BA0                                 */
/* ------------------------------------------------------------------ */

/** @brief Create the per-joystick sine FF template effect (20000 us, gain 10000, magnitude 4000, period
 *  50000 us); non-zero on success. */
int di_CreateJoystickSineEffect_584BA0(
    LPDIRECTINPUTDEVICE2A  device,
    LPDIRECTINPUTEFFECT   *effectOut)
{
    DIPERIODIC p;
    DIEFFECT   eff;

    if (device == NULL) {
        return 0;
    }

    memset(&p,   0, sizeof p);
    memset(&eff, 0, sizeof eff);

    p.dwMagnitude = 4000;
    p.lOffset     = 0;
    p.dwPhase     = 0;
    p.dwPeriod    = 50000;

    /* Binary literal: dwSize = 52 (DX5 layout). The SDK type
     * may be the larger DX7 layout; we write 52 explicitly to
     * preserve the binary's wire size. */
    eff.dwSize                 = 52;
    eff.dwFlags                = DIEFF_OBJECTOFFSETS | DIEFF_POLAR;
    eff.dwDuration             = 20000;
    eff.dwSamplePeriod         = 0;
    eff.dwGain                 = 10000;
    eff.dwTriggerButton        = (DWORD)-1;
    /* The binary leaves dwTriggerRepeatInterval uninitialised; the
     * memset above makes it 0 here. */
    eff.dwTriggerRepeatInterval = 0;
    eff.cAxes                  = 2;
    eff.rgdwAxes               = di_FFEffect_AxisOffsets_63D834;
    eff.rglDirection           = &di_FFEffect_Direction_63D83C;
    eff.lpEnvelope             = NULL;
    eff.cbTypeSpecificParams   = sizeof p;
    eff.lpvTypeSpecificParams  = &p;

    return device->lpVtbl->CreateEffect(
        device,
        &GUID_Sine,
        &eff,
        effectOut,
        NULL) == DI_OK;
}

/* ------------------------------------------------------------------ */
/*  input_StartFFEffect_584C50                                         */
/* ------------------------------------------------------------------ */

/** @brief Start the joystick's template FF effect for effectDesc[0] ms in a free slot; returns the slot
 *  key code, or -1. */
int __fastcall input_StartFFEffect_584C50(uint8_t joystickIndex, const uint16_t *effectDesc) {
    struct di_ff_binding *binding;
    int                   slot;
    DIEFFECT              eff;
    LPDIRECTINPUTEFFECT   effect;

    if (joystickIndex >= di_JoystickCount_7ACFA9) {
        return -1;
    }
    if (!di_JoystickData_7ACFAC[joystickIndex].ffState.hasEffect) {
        return -1;
    }
    if (input_FFLocked_7ACFA8) {
        return -1;
    }

    binding = (struct di_ff_binding *)gsys_Malloc_5846F0(
        sizeof(struct di_ff_binding), 0);
    if (binding == NULL) {
        return -1;
    }

    slot = input_FindFreeKeySlot_584B20();
    if (slot == -1) {
        gsys_free_584960(binding);
        return -1;
    }

    di_ActiveKeySlots_7ACEE0[slot].active           = 0;
    di_ActiveKeySlots_7ACEE0[slot].key.ffBinding    = binding;
    binding->effectDesc    = effectDesc;
    binding->device2       = di_JoystickData_7ACFAC[joystickIndex].device2;
    binding->joystickIndex = joystickIndex;

    memset(&eff, 0, sizeof eff);
    eff.dwSize    = 52;
    eff.dwFlags   = DIEFF_OBJECTOFFSETS | DIEFF_POLAR;
    /* Duration in milliseconds -> microseconds. */
    eff.dwDuration = 1000u * binding->effectDesc[0];

    effect = di_JoystickData_7ACFAC[joystickIndex].ffState.effect;
    if (effect == NULL || effect->lpVtbl->SetParameters(
            effect, &eff, DIEP_DURATION | DIEP_START) != DI_OK) {
        input_ReleaseKey_584B70(di_ActiveKeySlots_7ACEE0[slot].key.keyCode);
        return -1;
    }
    return di_ActiveKeySlots_7ACEE0[slot].key.keyCode;
}

/* ------------------------------------------------------------------ */
/*  input_StopFFKey_584D50                                             */
/* ------------------------------------------------------------------ */

/** @brief Stop the FF effect bound to keyCode and release its slot; 1 if released, else 0 (also while
 *  FF is locked). */
int __fastcall input_StopFFKey_584D50(int keyCode) {
    int slot;
    if (keyCode == -1 || input_FFLocked_7ACFA8) {
        return 0;
    }
    for (slot = 0; slot < 16; ++slot) {
        if (di_ActiveKeySlots_7ACEE0[slot].key.keyCode == keyCode) {
            struct di_ff_binding *bl = di_ActiveKeySlots_7ACEE0[slot].key.ffBinding;
            if (bl != NULL && bl->joystickIndex < di_JoystickCount_7ACFA9) {
                LPDIRECTINPUTEFFECT eff =
                    di_JoystickData_7ACFAC[bl->joystickIndex].ffState.effect;
                DWORD status = 0;
                if (eff != NULL
                    && eff->lpVtbl->GetEffectStatus(eff, &status) == DI_OK
                    && (status & DIEGES_PLAYING)) {
                    eff->lpVtbl->Stop(eff);
                }
            }
            input_ReleaseKey_584B70(keyCode);
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  input_IsFFKeyActive_584DF0                                         */
/* ------------------------------------------------------------------ */

/** @brief Is keyCode in an active slot? 0 while FF is locked; -1 matches any empty slot. */
int __fastcall input_IsFFKeyActive_584DF0(int keyCode) {
    int slot;
    if (input_FFLocked_7ACFA8) {
        return 0;
    }
    for (slot = 0; slot < 16; ++slot) {
        if (di_ActiveKeySlots_7ACEE0[slot].key.keyCode == keyCode) {
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  input_StopAllActiveFFEffects_584E20                                */
/* ------------------------------------------------------------------ */

/** @brief Stop every playing FF effect and release its slot; no-op while FF is locked. */
void input_StopAllActiveFFEffects_584E20(void) {
    int slot;
    if (input_FFLocked_7ACFA8) {
        return;
    }
    for (slot = 0; slot < 16; ++slot) {
        struct di_key_slot *s = &di_ActiveKeySlots_7ACEE0[slot];
        if (s->key.keyCode != -1 && s->active == 0) {
            struct di_ff_binding *bl = s->key.ffBinding;
            if (bl != NULL && bl->joystickIndex < di_JoystickCount_7ACFA9) {
                LPDIRECTINPUTEFFECT eff =
                    di_JoystickData_7ACFAC[bl->joystickIndex].ffState.effect;
                DWORD status = 0;
                if (eff != NULL
                    && eff->lpVtbl->GetEffectStatus(eff, &status) == DI_OK
                    && (status & DIEGES_PLAYING)) {
                    eff->lpVtbl->Stop(eff);
                }
            }
            input_ReleaseKey_584B70(s->key.keyCode);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  input_PollActiveKeys_584ED0                                        */
/* ------------------------------------------------------------------ */

/** @brief Per-frame: release occupied FF slots whose effect has finished (not gated by the FF lock). */
void input_PollActiveKeys_584ED0(void) {
    int slot;
    for (slot = 0; slot < 16; ++slot) {
        struct di_key_slot *s = &di_ActiveKeySlots_7ACEE0[slot];
        if (s->key.keyCode != -1 && s->active == 0) {
            struct di_ff_binding *bl = s->key.ffBinding;
            if (bl != NULL && bl->joystickIndex < di_JoystickCount_7ACFA9) {
                LPDIRECTINPUTEFFECT eff =
                    di_JoystickData_7ACFAC[bl->joystickIndex].ffState.effect;
                DWORD status = 0;
                if (eff != NULL
                    && eff->lpVtbl->GetEffectStatus(eff, &status) == DI_OK
                    && (status & DIEGES_PLAYING) == 0) {
                    input_ReleaseKey_584B70(s->key.keyCode);
                }
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/*  di_EnumEffectsCallback_584F30                                      */
/* ------------------------------------------------------------------ */

/** @brief Record one driver-supported FF effect into di_CurrentFFEffectList_6DEBD0. */
BOOL CALLBACK di_EnumEffectsCallback_584F30(LPCDIEFFECTINFOA pdei, LPVOID pvRef) {
    struct di_ff_effect_list *list = di_CurrentFFEffectList_6DEBD0;
    DWORD                     count;
    (void)pvRef;

    if (list == NULL) {
        return DIENUM_CONTINUE;
    }
    count = list->count;

    if (count < 64) {
        /* Binary switches on @c (int8_t)dwEffType -- preserve sign
         * extension; a low byte of 0xFF becomes -1 and falls into the
         * default case (type 4 is therefore unreachable). */
        int eff = (int8_t)pdei->dwEffType;
        switch (eff) {
        case  1: list->entries[count].gameType = 1; break;
        case  2: list->entries[count].gameType = 6; break;
        case  3: list->entries[count].gameType = 5; break;
        case  4: list->entries[count].gameType = 2; break;
        case  5: list->entries[count].gameType = 3; break;
        default: list->entries[count].gameType = 7; break;
        }
    }

    /* Latent: writes past entries[63] for the four blocks below.
     * Preserved verbatim. */
    list->entries[count].guid = pdei->guid;
    /* gameFlags is only ORed; the entry is not cleared first. */
    if (pdei->dwEffType & DIEFT_DEADBAND)        list->entries[count].gameFlags |= 0x01u;
    if (pdei->dwEffType & DIEFT_FFATTACK)        list->entries[count].gameFlags |= 0x02u;
    if (pdei->dwEffType & DIEFT_FFFADE)          list->entries[count].gameFlags |= 0x04u;
    if (pdei->dwEffType & DIEFT_POSNEGCOEFFICIENTS)
                                                 list->entries[count].gameFlags |= 0x08u;
    if (pdei->dwEffType & DIEFT_POSNEGSATURATION)
                                                 list->entries[count].gameFlags |= 0x10u;
    if (pdei->dwEffType & DIEFT_SATURATION)      list->entries[count].gameFlags |= 0x20u;
    strcpy(list->entries[count].name, pdei->tszName);
    list->count = count + 1;
    return DIENUM_CONTINUE;
}

/* ------------------------------------------------------------------ */
/*  di_InitJoystickFF_585230                                           */
/* ------------------------------------------------------------------ */

/** @brief Per-joystick FF init: enumerate the effect types and create the template sine effect. */
void di_InitJoystickFF_585230(LPDIRECTINPUTDEVICE2A device, struct di_ff_state *ff) {
    HRESULT hr = S_OK;
    uint32_t ffSettings;

    ff->effects.count = 0;
    ff->hasEffect     = 0;

    /* M11.1: read app_Settings_7905C8->graphics.forceFeedback (boot.lib
     * canonical). NULL-guard preserves the M9.3 mirror's default-0
     * behaviour for test contexts that skip ParseCommandLine. */
    ffSettings = (app_Settings_7905C8 != NULL)
        ? app_Settings_7905C8->graphics.forceFeedback
        : 0u;
    if (ffSettings & 1u) {
        /* FF disabled by app config. */
        return;
    }

    di_CurrentFFEffectList_6DEBD0 = &ff->effects;
    hr = device->lpVtbl->EnumEffects(
        device,
        di_EnumEffectsCallback_584F30,
        device,
        DIEFT_ALL);
    if (hr != DI_OK) {
        return;
    }
    if (ff->effects.count == 0) {
        return;
    }

    app_LogMessage_587A10("Initializing force feedback...");
    input_FFLocked_7ACFA8 = 0;
    ff->hasEffect = (uint8_t)di_CreateJoystickSineEffect_584BA0(
        device, &ff->effect);
}

/* ------------------------------------------------------------------ */
/*  di_ReleaseJoystickFF_5852A0                                        */
/* ------------------------------------------------------------------ */

/** @brief Release the per-joystick template FF effect if one was created. */
void di_ReleaseJoystickFF_5852A0(void *unused, struct di_ff_state *ff) {
    (void)unused;
    if (ff->hasEffect && ff->effect != NULL) {
        (void)ff->effect->lpVtbl->Release(ff->effect);
    }
}

/* ------------------------------------------------------------------ */
/*  input_StopAllPendingFFEffects_5852F0                               */
/* ------------------------------------------------------------------ */

/** @brief Stop every occupied, non-pinned FF slot via input_StopFFKey_584D50. */
void input_StopAllPendingFFEffects_5852F0(void) {
    int slot;
    for (slot = 0; slot < 16; ++slot) {
        struct di_key_slot *s = &di_ActiveKeySlots_7ACEE0[slot];
        if (s->key.keyCode != -1 && s->active == 0) {
            (void)input_StopFFKey_584D50(s->key.keyCode);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  input_StopPendingFFEffectsForLock_586200                           */
/* ------------------------------------------------------------------ */

/** @brief Stop the effect of every occupied slot with active == 0; only called when the FF lock goes
 *  on. */
void input_StopPendingFFEffectsForLock_586200(void) {
    int slot;
    for (slot = 0; slot < 16; ++slot) {
        struct di_key_slot *s = &di_ActiveKeySlots_7ACEE0[slot];
        if (s->key.keyCode != -1 && s->active == 0) {
            (void)input_StopFFKey_584D50(s->key.keyCode);
        }
    }
}
