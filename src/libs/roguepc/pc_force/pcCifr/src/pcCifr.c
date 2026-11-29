/**
 * @file pcCifr.c
 * @brief PC force-feedback / cinematic-effect (CIFR) system: I-Force effect
 *        project loading, six-slot effect management, and the per-effect
 *        DirectInput play / stop / patch + gain / direction / duration /
 *        type-specific-parameter setters, plus the joystick axis-ramp mirror.
 *
 * Faithful 1:1 port of PC_cifr.c. DirectInput effect / device interaction uses
 * the SDK dinput.h COM interfaces (DIRECTINPUT_VERSION 0x0500) so the DIEFFECT
 * / DIENVELOPE layout and vtable dispatch match the shipping binary. The
 * I-Force project entry points (IF*) are DLL imports resolved at the final EXE
 * link.
 *
 * The band-minimum tests of pcCifr_ApplyAxisRamp_4DE6DE ("fcomp min; test ah,1":
 * less OR NaN) are written with an explicit isnan(): with whole-program
 * optimisation MSVC compiles !(intAxis >= floatMin) without the parity check.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\PC_force\PC_cifr.c.
 */

#include <math.h>

#include "internal/pcCifr_internal.h"

/* Module-owned globals (defined in pcCifr_globals.c). */
extern const char           *pcCifr_EffectNames_608F58[19];
extern int                   pcCifr_SlotIdRanges_608FA8[6];
extern pcCifr_ramp_config    pcCifr_RampConfig_608FC0[9];
extern unsigned char         pcCifr_CurrentEffectSet_6090E0;
extern float                 pcCifr_RampXRiseMin_6090E4;
extern float                 pcCifr_RampXRiseMax_6090E8;
extern float                 pcCifr_RampXFallMin_6090EC;
extern float                 pcCifr_RampXFallMax_6090F0;
extern float                 pcCifr_RampYRiseMin_6090F4;
extern float                 pcCifr_RampYRiseMax_6090F8;
extern float                 pcCifr_RampYFallMin_6090FC;
extern float                 pcCifr_RampYFallMax_609100;
extern IDirectInputDevice2A *pcCifr_IForceDevice_653130;
extern IDirectInputDeviceA  *pcCifr_DInputDevice_653134;
extern float                 pcCifr_PrevAxisRampX_653138;
extern float                 pcCifr_PrevAxisRampY_65313C;
extern char                  pcCifr_EffectActiveFlags_653140[24];
extern pcCifr_context        pcCifr_FfContext_653158;

void __cdecl pcCifr_InitContext_4DD500(pcCifr_context *ctx)
{
    int i;                    /* [esp+0h] [ebp-8h] */
    pcCifr_effect_slot *slot; /* [esp+4h] [ebp-4h] */

    if ( !input_FFLocked_7ACFA8 )
    {
        ctx->active = 0;
        ctx->projectHandle = 0;
        ctx->field_68 = 0;
        for ( i = 0; i < 6; ++i )
        {
            ctx->slots[i].boundEffectId = -1;
            ctx->slots[i].name[0] = 0;
            ctx->slots[i].configValue = -1;
            slot = &ctx->slots[i];
            slot->numEffects = 0;
            slot->effects = 0;
            slot->typeSpecificParams = 0;
            pcCifr_InitEffectSlot_4DE035(slot);
        }
        pcCifr_DInputDevice_653134 = di_JoystickData_7ACFAC[0].inputDevice;
        pcCifr_IForceDevice_653130 = di_JoystickData_7ACFAC[0].forceDevice;
    }
}

void __cdecl pcCifr_UnloadProject_4DD5EC(pcCifr_context *ctx)
{
    if ( !input_FFLocked_7ACFA8 )
    {
        pcCifr_ReleaseAllEffects_4DD7A2(ctx);
        if ( ctx->projectHandle )
            IFReleaseProject(ctx->projectHandle);
        pcCifr_InitContext_4DD500(ctx);
    }
}

int __cdecl pcCifr_LoadProject_4DD62F(
        pcCifr_context *ctx,
        const char *projectPath,
        int *slotIdRanges,
        const char **effectNames)
{
    int firstEffectId; /* [esp+4h] [ebp-8h] */
    int i;  /* [esp+8h] [ebp-4h] */

    if ( input_FFLocked_7ACFA8 )
        return 0;
    ctx->projectHandle = (void *)IFLoadProjectFile(projectPath, pcCifr_IForceDevice_653130);
    if ( !ctx->projectHandle )
        return -1;
    for ( i = 0; i < 6; ++i )
    {
        firstEffectId = 0;
        if ( i > 0 )
            firstEffectId = slotIdRanges[i - 1] + 1;
        ctx->slots[i].boundEffectId = firstEffectId;
        strcpy(ctx->slots[i].name, effectNames[firstEffectId]);
        ctx->slots[i].configValue = slotIdRanges[i];
    }
    return 6;
}

int __cdecl pcCifr_CreateAllEffects_4DD70C(pcCifr_context *ctx)
{
    int i;  /* [esp+4h] [ebp-8h] */
    int created; /* [esp+8h] [ebp-4h] */

    created = 0;
    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !pcCifr_IForceDevice_653130 || !ctx->projectHandle )
        return -1;
    for ( i = 0; i < 6; ++i )
    {
        if ( pcCifr_CreateEffect_4DD82E(&ctx->slots[i], ctx->slots[i].name, ctx->projectHandle) )
            ++created;
    }
    return created;
}

int __cdecl pcCifr_ReleaseAllEffects_4DD7A2(pcCifr_context *ctx)
{
    int i;
    int released;

    released = 0;
    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !pcCifr_IForceDevice_653130 || !ctx->projectHandle )
        return -1;
    for ( i = 0; i < 6; ++i )
    {
        if ( pcCifr_ReleaseEffect_4DD9AE(&ctx->slots[i], (int)ctx->projectHandle) )
            ++released;
    }
    return released;
}

char __cdecl pcCifr_CreateEffect_4DD82E(pcCifr_effect_slot *slot, const char *effectName, void *projectHandle)
{
    signed int size; /* [esp+0h] [ebp-Ch] */
    HRESULT hr;      /* [esp+4h] [ebp-8h] */
    int i;           /* [esp+8h] [ebp-4h] */

    if ( input_FFLocked_7ACFA8 || !slot )
        return 0;
    if ( slot->effects )
        pcCifr_ReleaseEffect_4DD9AE(slot, (int)projectHandle);
    slot->effects = (IDirectInputEffect **)IFCreateEffects(projectHandle, effectName, slot);
    if ( !slot->effects )
        return 0;
    for ( i = 0; i < slot->numEffects; ++i )
    {
        pcCifr_InitEffectSlot_4DE035(slot);
        hr = slot->effects[i]->lpVtbl->GetParameters(slot->effects[i], &slot->params, DIEP_ALLPARAMS);
        if ( hr == DIERR_MOREDATA )
        {
            size = slot->params.cbTypeSpecificParams;
            pcCifr_InitEffectSlot_4DE035(slot);
            if ( size <= 0 )
                gsys_ReportFatalAssert(SIZE_GT_ZERO_608F08, PC_CIFR_C_608ED4, 205);
            slot->typeSpecificParams = gsys_Malloc_5846F0(size, 0);
            slot->params.cbTypeSpecificParams = size;
            slot->params.lpvTypeSpecificParams = slot->typeSpecificParams;
            hr = slot->effects[i]->lpVtbl->GetParameters(slot->effects[i], &slot->params, DIEP_ALLPARAMS);
        }
        if ( hr )
        {
            IFReleaseEffects((int)projectHandle, slot->effects);
            slot->effects = 0;
            return 0;
        }
    }
    return 1;
}

char __cdecl pcCifr_ReleaseEffect_4DD9AE(pcCifr_effect_slot *slot, int projectHandle)
{
    char result; /* al */

    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !slot->effects )
        return 0;
    result = (char)IFReleaseEffects(projectHandle, slot->effects);
    slot->effects = 0;
    return result;
}

int __cdecl pcCifr_StartEffect_4DD9F3(pcCifr_effect_slot *slot, char force)
{
    int i; /* [esp+0h] [ebp-8h] */

    if ( input_FFLocked_7ACFA8 )
        return -1;
    if ( !pcCifr_IForceDevice_653130 || !slot->effects )
        return -1;
    if ( !force && pcCifr_IsEffectPlaying_4DDB17(slot) )
        return 0;
    for ( i = 0; i < slot->numEffects; ++i )
    {
        if ( slot->effects[i]->lpVtbl->Start(slot->effects[i], 1, 0) < 0 )
            return -1;
    }
    return 1;
}

char __cdecl pcCifr_StopEffect_4DDAA0(pcCifr_effect_slot *slot)
{
    int i;

    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !slot || !slot->effects )
        return 0;
    for ( i = 0; i < slot->numEffects; ++i )
    {
        if ( slot->effects[i]->lpVtbl->Stop(slot->effects[i]) < 0 )
            return 0;
    }
    return 1;
}

char __cdecl pcCifr_IsEffectPlaying_4DDB17(pcCifr_effect_slot *slot)
{
    IDirectInputEffect *effect; /* ecx */
    DWORD status;               /* [esp+0h] [ebp-Ch] BYREF */
    int i;                  /* [esp+4h] [ebp-8h] */
    int hr;                 /* [esp+8h] [ebp-4h] */

    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !pcCifr_IForceDevice_653130 || !slot->effects )
        return 0;
    for ( i = 0; i < slot->numEffects; ++i )
    {
        effect = slot->effects[i];
        hr = effect->lpVtbl->GetEffectStatus(effect, &status);
        if ( hr < 0 )
            return 0;
        if ( (status & 1) != 0 )
            return 1;
    }
    return 0;
}

int __cdecl pcCifr_GetDirection_4DDBA3(pcCifr_effect_slot *slot)
{
    if ( input_FFLocked_7ACFA8 )
        return -1;
    if ( slot->effects )
        return *slot->params.rglDirection / 100;
    return -1;
}

int __cdecl pcCifr_SetDirection_4DDBD6(pcCifr_effect_slot *slot, unsigned int directionDeg, char restart)
{
    IDirectInputEffect *effect; /* ecx */
    int i;                  /* [esp+4h] [ebp-8h] */
    int flags;                 /* [esp+8h] [ebp-4h] */

    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !slot->effects )
        return 0;
    if ( directionDeg > 0x168 )
        return 0;
    if ( (unsigned int)pcCifr_GetDirection_4DDBA3(slot) == directionDeg )
        return 2;
    if ( restart )
        flags = DIEP_START;
    else
        flags = DIEP_NORESTART;
    *slot->params.rglDirection = 100 * directionDeg;
    for ( i = 0; i < slot->numEffects; ++i )
    {
        effect = slot->effects[i];
        if ( effect->lpVtbl->SetParameters(effect, &slot->params, flags | DIEP_DIRECTION) < 0 )
            return 0;
    }
    return 1;
}

unsigned int __cdecl pcCifr_GetGain_4DDCB9(pcCifr_effect_slot *slot)
{
    if ( input_FFLocked_7ACFA8 )
        return (unsigned int)-1;
    if ( slot->effects )
        return slot->params.dwGain / 0x64;
    return (unsigned int)-1;
}

int __cdecl pcCifr_SetGain_4DDCEB(pcCifr_effect_slot *slot, unsigned int gainPct, char restart)
{
    DWORD paramFlags; /* eax */
    int i;    /* [esp+4h] [ebp-8h] */
    int flags;   /* [esp+8h] [ebp-4h] */

    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !slot->effects )
        return 0;
    if ( gainPct > 0x64 )
        return 0;
    if ( pcCifr_GetGain_4DDCB9(slot) == gainPct )
        return 2;
    if ( restart )
        flags = DIEP_START;
    else
        flags = DIEP_NORESTART;
    slot->params.dwGain = 100 * gainPct;
    for ( i = 0; i < slot->numEffects; ++i )
    {
        paramFlags = flags | DIEP_GAIN;
        if ( slot->effects[i]->lpVtbl->SetParameters(slot->effects[i], &slot->params, paramFlags) < 0 )
            return 0;
    }
    return 1;
}

unsigned int __cdecl pcCifr_GetDuration_4DDDC8(pcCifr_effect_slot *slot)
{
    if ( input_FFLocked_7ACFA8 )
        return (unsigned int)-1;
    if ( slot->effects )
        return slot->params.dwDuration / 0x3E8;
    return (unsigned int)-1;
}

int __cdecl pcCifr_SetDuration_4DDDFA(pcCifr_effect_slot *slot, int durationMs, char restart)
{
    IDirectInputEffect *effect; /* ecx */
    int i;                  /* [esp+8h] [ebp-8h] */
    int flags;                 /* [esp+Ch] [ebp-4h] */

    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !slot->effects )
        return 0;
    if ( (int)pcCifr_GetDuration_4DDDC8(slot) == durationMs )
        return 2;
    if ( restart )
        flags = DIEP_START;
    else
        flags = DIEP_NORESTART;
    slot->params.dwDuration = 1000 * durationMs;
    for ( i = 0; i < slot->numEffects; ++i )
    {
        effect = slot->effects[i];
        if ( effect->lpVtbl->SetParameters(effect, &slot->params, flags | DIEP_DURATION) < 0 )
            return 0;
    }
    return 1;
}

void *__cdecl pcCifr_GetTypeSpecificParams_4DDED0(pcCifr_effect_slot *slot)
{
    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !slot->effects )
        return 0;
    return slot->typeSpecificParams;
}

bool __cdecl pcCifr_SetTypeSpecificParams_4DDEFA(pcCifr_effect_slot *slot, size_t size, void *src, char restart)
{
    int paramFlags; /* edx */
    int flags; /* [esp+4h] [ebp-4h] */

    if ( input_FFLocked_7ACFA8 )
        return 0;
    if ( !slot->effects )
        return 0;
    if ( restart )
        flags = DIEP_START;
    else
        flags = DIEP_NORESTART;
    gsys_free_584960(slot->typeSpecificParams);
    if ( !size )
        gsys_ReportFatalAssert(DWSIZE_GT_0_608F48, PC_CIFR_C_608F14, 504);
    slot->typeSpecificParams = gsys_Malloc_5846F0(size, 0);
    memcpy(slot->typeSpecificParams, src, size);
    slot->params.cbTypeSpecificParams = size;
    slot->params.lpvTypeSpecificParams = slot->typeSpecificParams;
    paramFlags = flags | DIEP_TYPESPECIFICPARAMS;
    return (*slot->effects)->lpVtbl->SetParameters(*slot->effects, &slot->params, paramFlags) >= 0;
}

bool __cdecl pcCifr_GetEffectGuid_4DDFE8(pcCifr_effect_slot *slot, GUID *outGuid)
{
    HRESULT hr;

    if ( input_FFLocked_7ACFA8 )
        return false;
    if ( !slot->effects )
        return false;
    hr = (*slot->effects)->lpVtbl->GetEffectGuid(*slot->effects, outGuid);
    if ( hr < 0 )
        return false;
    return true;
}

void __cdecl pcCifr_InitEffectSlot_4DE035(pcCifr_effect_slot *slot)
{
    memset(&slot->params, 0, 0x34u);
    slot->params.dwSize = 52;
    slot->params.dwFlags = 33;
    slot->params.cAxes = 32;
    slot->params.rglDirection = slot->rglDirectionStore;
    slot->params.rgdwAxes = slot->rgdwAxesStore;
    slot->params.lpEnvelope = &slot->envelope;
    memset(&slot->envelope, 0, 0x14u);
    slot->envelope.dwSize = 20;
    if ( slot->typeSpecificParams )
    {
        gsys_free_584960(slot->typeSpecificParams);
        slot->typeSpecificParams = 0;
    }
}

char __cdecl pcCifr_LoadEffectSet_4DE0E0(int effectSetId)
{
    int i;              /* [esp+Ch] [ebp-4Ch] */
    char projectPath[64]; /* [esp+18h] [ebp-40h] BYREF */

    if ( pcCifr_CurrentEffectSet_6090E0 == effectSetId )
        return 1;
    if ( effectSetId >= 9 )
        return 0;
    if ( pcCifr_CurrentEffectSet_6090E0 < 9u )
        pcCifr_UnloadProject_4DD5EC(&pcCifr_FfContext_653158);
    for ( i = 0; i < 19; ++i )
        pcCifr_EffectActiveFlags_653140[i] = 0;
    if ( effectSetId >= 0 )
    {
        strcpy(projectPath, BUNDLE_003_PATH_609210);
        pcCifr_InitContext_4DD500(&pcCifr_FfContext_653158);
        if ( pcCifr_LoadProject_4DD62F(
                 &pcCifr_FfContext_653158,
                 projectPath,
                 pcCifr_SlotIdRanges_608FA8,
                 pcCifr_EffectNames_608F58) >= 0 )
        {
            if ( pcCifr_CreateAllEffects_4DD70C(&pcCifr_FfContext_653158) >= 0 )
            {
                pcCifr_CurrentEffectSet_6090E0 = (unsigned char)effectSetId;
                return 1;
            }
            else
            {
                return 0;
            }
        }
        else
        {
            return 0;
        }
    }
    else
    {
        pcCifr_CurrentEffectSet_6090E0 = 9;
        return 1;
    }
}

char __cdecl pcCifr_PlayEffect_4DE1DD(
        unsigned int effectId,
        signed int gainPct,
        signed int directionDeg,
        int durationMs,
        char rampFlags)
{
    double rampSeconds;               /* st7 */
    float rampValue;                /* [esp+0h] [ebp-18h] */
    signed int durationSec; /* [esp+4h] [ebp-14h] */
    int directionResult;                  /* [esp+8h] [ebp-10h] */
    pcCifr_effect_slot *slot;  /* [esp+10h] [ebp-8h] */
    int bound;                 /* [esp+14h] [ebp-4h] */
    int started;             /* [esp+14h] [ebp-4h] */

    /* The original leaves directionResult uninitialised when directionDeg < 0
     * and compares the stack garbage with 1 below; the port uses 0. */
    directionResult = 0;
    slot = &pcCifr_FfContext_653158.slots[pcCifr_EffectIdToSlot_4DE45D(effectId)];
    if ( input_FFLocked_7ACFA8 || (game_Options_704240 & 0x20) != 0 || (game_Options_704240 & 0x40) != 0 )
        return 1;
    bound = pcCifr_BindEffect_4DE53A(effectId, 0);
    if ( pcCifr_EffectActiveFlags_653140[effectId] && !pcCifr_IsEffectPlaying_4DDB17(slot) )
    {
        pcCifr_StopEffect_4DDAA0(slot);
        pcCifr_EffectActiveFlags_653140[effectId] = 0;
    }
    if ( !bound )
        return 0;
    if ( gainPct >= 0 )
        pcCifr_SetGain_4DDCEB(slot, gainPct, 0);
    if ( directionDeg >= 0 )
        directionResult = pcCifr_SetDirection_4DDBD6(slot, directionDeg, 1);
    if ( durationMs >= 0 )
        pcCifr_SetDuration_4DDDFA(slot, durationMs, 0);
    started = pcCifr_StartEffect_4DD9F3(slot, 0);
    if ( started < 0 )
        return 0;
    if ( (started || directionResult == 1) && rampFlags )
    {
        durationSec = pcCifr_GetDuration_4DDDC8(slot);
        if ( durationSec == 4294967 )
        {
            rampValue = 3.0f;
        }
        else
        {
            /* fild; fdiv 1000.0f; fadd 0.3f; fst (float) -- the > 2.5 test uses
             * the unrounded sum (test ah,41h: NaN cannot occur here). */
            rampSeconds = (double)durationSec / 1000.0f + 0.3f;
            rampValue = (float)rampSeconds;
            if ( rampSeconds > 2.5 )
                rampValue = 2.5f;
        }
        if ( (rampFlags & 1) != 0 )
            memcpy(&controller_DeviceRampState_7068C0[0].axisRampX, &rampValue, sizeof(float));   /* integer mov copy */
        if ( (rampFlags & 2) != 0 )
            memcpy(&controller_DeviceRampState_7068C0[0].axisRampY, &rampValue, sizeof(float));   /* integer mov copy */
        pcCifr_ApplyAxisRamp_4DE6DE(rampFlags, effectId);
    }
    pcCifr_EffectActiveFlags_653140[effectId] = 1;
    return 1;
}

char __cdecl pcCifr_StopEffectById_4DE3AE(unsigned int effectId)
{
    int slotIndex;           /* [esp+0h] [ebp-8h] */
    pcCifr_effect_slot *slot; /* [esp+4h] [ebp-4h] */

    slotIndex = pcCifr_EffectIdToSlot_4DE45D(effectId);
    slot = &pcCifr_FfContext_653158.slots[slotIndex];
    if ( pcCifr_EffectActiveFlags_653140[effectId] )
        pcCifr_EffectActiveFlags_653140[effectId] = 0;
    if ( slot && slot->effects && !pcCifr_MatchSlotEffect_4DE49F(slotIndex, effectId) )
        pcCifr_StopEffect_4DDAA0(slot);
    return 1;
}

void __cdecl pcCifr_StopAllEffects_4DE423(void)
{
    int i; /* [esp+0h] [ebp-4h] */

    for ( i = 0; i < 6; ++i )
        pcCifr_StopEffectById_4DE3AE(pcCifr_FfContext_653158.slots[i].boundEffectId);
}

int __cdecl pcCifr_EffectIdToSlot_4DE45D(unsigned int effectId)
{
    int i; /* [esp+0h] [ebp-4h] */

    for ( i = 0; i < 6 && effectId > (unsigned int)pcCifr_FfContext_653158.slots[i].configValue; ++i )
        ;
    if ( i < 6 )
        return i;
    else
        return -1;
}

int __cdecl pcCifr_MatchSlotEffect_4DE49F(int slotIndex, unsigned int effectId)
{
    int result;              /* eax */
    pcCifr_effect_slot *slot;  /* [esp+0h] [ebp-4h] */

    if ( slotIndex < 0 )
        return -1;
    slot = &pcCifr_FfContext_653158.slots[slotIndex];
    if ( slot->boundEffectId < 0 )
        return 2;
    if ( (unsigned int)slot->boundEffectId == effectId )
        return 0;
    if ( !strcmp(slot->name, pcCifr_EffectNames_608F58[effectId]) )
        return 1;
    if ( (unsigned int)slot->boundEffectId < effectId )
        return 3;
    result = (int)&pcCifr_FfContext_653158.slots[slotIndex];
    if ( (unsigned int)slot->boundEffectId > effectId )
        return 4;
    return result;
}

char __cdecl pcCifr_BindEffect_4DE53A(unsigned int effectId, char forceRebind)
{
    int matched;             /* [esp+0h] [ebp-Ch] */
    int slotIndex;           /* [esp+4h] [ebp-8h] */
    pcCifr_effect_slot *slot; /* [esp+8h] [ebp-4h] */

    slotIndex = pcCifr_EffectIdToSlot_4DE45D(effectId);
    matched = pcCifr_MatchSlotEffect_4DE49F(slotIndex, effectId);
    if ( matched < 0 )
        return 0;
    slot = &pcCifr_FfContext_653158.slots[slotIndex];
    if ( matched >= 4 && !forceRebind && pcCifr_IsEffectPlaying_4DDB17(slot) )
        return 0;
    slot->boundEffectId = effectId;
    if ( matched <= 1 )
        return 1;
    strcpy(slot->name, pcCifr_EffectNames_608F58[effectId]);
    return pcCifr_CreateEffect_4DD82E(slot, pcCifr_EffectNames_608F58[effectId], pcCifr_FfContext_653158.projectHandle);
}

char __cdecl pcCifr_PatchEffectParams_4DE601(unsigned int effectId, LONG coefficient)
{
    char patchResult;
    char restart;
    DICONDITION *conditions;
    size_t size;
    int slotIndex;
    pcCifr_effect_slot *slot;

    slotIndex = pcCifr_EffectIdToSlot_4DE45D(effectId);
    if ( slotIndex < 0 )
        return 0;
    {
        slot = &pcCifr_FfContext_653158.slots[slotIndex];
        size = slot->params.cbTypeSpecificParams;
        conditions = (DICONDITION *)gsys_Malloc_5846F0(size, 0);
        memcpy(conditions, slot->typeSpecificParams, size);
        conditions[0].lPositiveCoefficient = coefficient;
        conditions[0].lNegativeCoefficient = conditions[0].lPositiveCoefficient;
        conditions[1].lPositiveCoefficient = coefficient;
        conditions[1].lNegativeCoefficient = conditions[1].lPositiveCoefficient;
        restart = pcCifr_IsEffectPlaying_4DDB17(slot) == 0;
        patchResult = pcCifr_SetTypeSpecificParams_4DDEFA(slot, size, conditions, restart);
        gsys_free_584960(conditions);
    }
    return patchResult;
}

void __cdecl pcCifr_ApplyAxisRamp_4DE6DE(char rampFlags, int effectId)
{
    int joyX1; /* esi */
    int joyX2;                /* esi */
    int joyY1;                /* esi */
    int joyY2;                /* esi */
    float yFallValue;              /* [esp+4h] [ebp-70h] */
    float yFallClamped;              /* [esp+8h] [ebp-6Ch] */
    float yRiseValue;              /* [esp+20h] [ebp-54h] */
    float yRiseClamped;           /* [esp+24h] [ebp-50h] */
    float xFallValue;             /* [esp+3Ch] [ebp-38h] */
    float xFallClamped;             /* [esp+40h] [ebp-34h] */
    float xRiseValue;             /* [esp+58h] [ebp-1Ch] */
    float xRiseClamped;           /* [esp+5Ch] [ebp-18h] */

    if ( !input_FFLocked_7ACFA8
      && app_CmdLineConfig_5F8870.idfEnabled
      && (game_Options_704240 & 0x20) == 0
      && (game_Options_704240 & 0x40) == 0 )
    {
        if ( pcCifr_CurrentEffectSet_6090E0 < 9u && effectId > -1 )
        {
            pcCifr_RampXRiseMin_6090E4 = (float)pcCifr_RampConfig_608FC0[pcCifr_CurrentEffectSet_6090E0].xRiseMin;
            pcCifr_RampXRiseMax_6090E8 = (float)pcCifr_RampConfig_608FC0[pcCifr_CurrentEffectSet_6090E0].xRiseMax;
            pcCifr_RampXFallMin_6090EC = (float)pcCifr_RampConfig_608FC0[pcCifr_CurrentEffectSet_6090E0].xFallMin;
            pcCifr_RampXFallMax_6090F0 = (float)pcCifr_RampConfig_608FC0[pcCifr_CurrentEffectSet_6090E0].xFallMax;
            if ( effectId == 2 )
            {
                pcCifr_RampYRiseMax_6090F8 = (float)pcCifr_RampConfig_608FC0[pcCifr_CurrentEffectSet_6090E0].yRiseMax;
                pcCifr_RampYFallMax_609100 = (float)pcCifr_RampConfig_608FC0[pcCifr_CurrentEffectSet_6090E0].yFallMax;
                pcCifr_RampYFallMin_6090FC = -1024.0f;
                pcCifr_RampYRiseMin_6090F4 = -1024.0f;
            }
            else if ( effectId == 1 )
            {
                pcCifr_RampYRiseMin_6090F4 = (float)pcCifr_RampConfig_608FC0[pcCifr_CurrentEffectSet_6090E0].yRiseMin;
                pcCifr_RampYFallMin_6090FC = (float)pcCifr_RampConfig_608FC0[pcCifr_CurrentEffectSet_6090E0].yFallMin;
                pcCifr_RampYFallMax_609100 = 1024.0f;
                pcCifr_RampYRiseMax_6090F8 = 1024.0f;
            }
        }
        if ( (rampFlags & 1) != 0 )
            memcpy(&pcCifr_PrevAxisRampX_653138, &controller_DeviceRampState_7068C0[0].axisRampX, sizeof(float));   /* integer mov copy */
        if ( controller_DeviceRampState_7068C0[0].axisRampX > 0.0 )
        {
            /* fcompp / fcomp + test ah,41h: each rise test also passes on NaN. */
            if ( !(pcCifr_PrevAxisRampX_653138 * 0.6 > controller_DeviceRampState_7068C0[0].axisRampX)
              && !(controller_DeviceRampState_7068C0[0].axisRampX > pcCifr_PrevAxisRampX_653138) )
            {
                if ( isnan(pcCifr_RampXRiseMin_6090E4) || input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisX < pcCifr_RampXRiseMin_6090E4 )   /* test ah,1: < OR NaN */
                {
                    xRiseValue = pcCifr_RampXRiseMin_6090E4;
                }
                else
                {
                    if ( input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisX > pcCifr_RampXRiseMax_6090E8 )
                        xRiseClamped = pcCifr_RampXRiseMax_6090E8;
                    else
                        xRiseClamped = input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisX;
                    xRiseValue = xRiseClamped;
                }
                joyX1 = controller_DemoState_64AEC0.preferredJoystick;
                input_JoystickStates_7048C0[joyX1].axisX = (int16_t)(int32_t)(xRiseValue);
            }
            else if ( controller_DeviceRampState_7068C0[0].axisRampX >= 0.0
                   && pcCifr_PrevAxisRampX_653138 * 0.6 >= controller_DeviceRampState_7068C0[0].axisRampX )
            {
                if ( isnan(pcCifr_RampXFallMin_6090EC) || input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisX < pcCifr_RampXFallMin_6090EC )   /* test ah,1: < OR NaN */
                {
                    xFallValue = pcCifr_RampXFallMin_6090EC;
                }
                else
                {
                    if ( input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisX > pcCifr_RampXFallMax_6090F0 )
                        xFallClamped = pcCifr_RampXFallMax_6090F0;
                    else
                        xFallClamped = input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisX;
                    xFallValue = xFallClamped;
                }
                joyX2 = controller_DemoState_64AEC0.preferredJoystick;
                input_JoystickStates_7048C0[joyX2].axisX = (int16_t)(int32_t)(xFallValue);
            }
        }
        if ( (rampFlags & 2) != 0 )
            memcpy(&pcCifr_PrevAxisRampY_65313C, &controller_DeviceRampState_7068C0[0].axisRampY, sizeof(float));   /* integer mov copy */
        if ( controller_DeviceRampState_7068C0[0].axisRampY > 0.0 )
        {
            /* fcompp / fcomp + test ah,41h: each rise test also passes on NaN. */
            if ( !(pcCifr_PrevAxisRampY_65313C * 0.6 > controller_DeviceRampState_7068C0[0].axisRampY)
              && !(controller_DeviceRampState_7068C0[0].axisRampY > pcCifr_PrevAxisRampY_65313C) )
            {
                if ( isnan(pcCifr_RampYRiseMin_6090F4) || input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisY < pcCifr_RampYRiseMin_6090F4 )   /* test ah,1: < OR NaN */
                {
                    yRiseValue = pcCifr_RampYRiseMin_6090F4;
                }
                else
                {
                    if ( input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisY > pcCifr_RampYRiseMax_6090F8 )
                        yRiseClamped = pcCifr_RampYRiseMax_6090F8;
                    else
                        yRiseClamped = input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisY;
                    yRiseValue = yRiseClamped;
                }
                joyY1 = controller_DemoState_64AEC0.preferredJoystick;
                input_JoystickStates_7048C0[joyY1].axisY = (int16_t)(int32_t)(yRiseValue);
            }
            else if ( controller_DeviceRampState_7068C0[0].axisRampY >= 0.0
                   && pcCifr_PrevAxisRampY_65313C * 0.6 >= controller_DeviceRampState_7068C0[0].axisRampY )
            {
                if ( isnan(pcCifr_RampYFallMin_6090FC) || input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisY < pcCifr_RampYFallMin_6090FC )   /* test ah,1: < OR NaN */
                {
                    yFallValue = pcCifr_RampYFallMin_6090FC;
                }
                else
                {
                    if ( input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisY > pcCifr_RampYFallMax_609100 )
                        yFallClamped = pcCifr_RampYFallMax_609100;
                    else
                        yFallClamped = input_JoystickStates_7048C0[controller_DemoState_64AEC0.preferredJoystick].axisY;
                    yFallValue = yFallClamped;
                }
                joyY2 = controller_DemoState_64AEC0.preferredJoystick;
                input_JoystickStates_7048C0[joyY2].axisY = (int16_t)(int32_t)(yFallValue);
            }
        }
    }
}
