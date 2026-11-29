#pragma once

/**
 * @file pcCifr.h
 * @brief Public API for pcCifr.lib -- the PC force-feedback / cinematic-effect
 *        (CIFR) system.
 *
 * pcCifr loads an I-Force effect project (BUNDLE.003), instantiates up to six
 * effect slots on the DirectInput force-feedback device, and drives them by
 * effect id: play / stop / patch, plus gain / direction / duration / type-
 * specific-parameter setters. It also mirrors the resulting per-effect ramp
 * back into the active joystick's axis output.
 *
 * DirectInput is used at DIRECTINPUT_VERSION 0x0500 to match the shipping
 * binary's 52-byte DIEFFECT / 20-byte DIENVELOPE layout; any consumer that
 * includes this header for the effect-slot / context types must define
 * DIRECTINPUT_VERSION == 0x0500 before including <dinput.h>.
 *
 * pcCifr ProjectReferences gsys.lib (foundation allocator). Every other
 * callee -- input.lib / controller.lib / game.lib / app.lib state globals and
 * the I-Force project DLL imports -- is @c extern and resolves at the final
 * EXE link (no ProjectReference toward those; avoids graph cycles).
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\PC_force\PC_cifr.c.
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0500
#endif
#include <dinput.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Public types                                                      */
/* ================================================================== */

/**
 * @brief One force-feedback effect slot: the DirectInput effect descriptor
 *        plus its inline axis / direction / envelope storage and slot
 *        bookkeeping. Original: pcCifr_effect_slot (struct 1318).
 */
typedef struct pcCifr_effect_slot
{
    int                    numEffects;          /* +0x00 */
    IDirectInputEffect   **effects;             /* +0x04 */
    DIEFFECT               params;              /* +0x08 (52 B) */
    LONG                   rglDirectionStore[32]; /* +0x3C */
    DWORD                  rgdwAxesStore[32];   /* +0xBC */
    DIENVELOPE             envelope;            /* +0x13C (20 B) */
    void                  *typeSpecificParams;  /* +0x150 */
    int                    boundEffectId;        /* +0x154 */
    char                   name[24];             /* +0x158 */
    int                    configValue;          /* +0x170 */
} pcCifr_effect_slot;
_Static_assert(sizeof(pcCifr_effect_slot) == 372, "pcCifr_effect_slot must be 372 bytes (DIEFFECT 52 at DIRECTINPUT_VERSION 0x0500)");

/**
 * @brief The single force-feedback loader / active context: the loaded
 *        I-Force project handle and the six effect slots.
 *        Original: pcCifr_context (struct 1320).
 */
typedef struct pcCifr_context
{
    char               active;         /* +0x00 */
    char               _pad_1[63];     /* +0x01 */
    void              *projectHandle;  /* +0x40 */
    int                field_68;       /* +0x44 */
    pcCifr_effect_slot slots[6];       /* +0x48 */
} pcCifr_context;
_Static_assert(sizeof(pcCifr_context) == 2304, "pcCifr_context must be 2304 bytes");

/**
 * @brief Per-effect-set axis-ramp clamp band configuration.
 *        Original: pcCifr_ramp_config (struct 1321).
 */
typedef struct pcCifr_ramp_config
{
    int xRiseMin;
    int xRiseMax;
    int xFallMin;
    int xFallMax;
    int yRiseMin;
    int yRiseMax;
    int yFallMin;
    int yFallMax;
} pcCifr_ramp_config;
_Static_assert(sizeof(pcCifr_ramp_config) == 32, "pcCifr_ramp_config must be 32 bytes");

/* ================================================================== */
/*  Public API                                                        */
/* ================================================================== */

/**
 * @brief Initialise/reset the force-feedback loader context.
 * @param ctx the single FF loader/active context.
 * @details Clears the active flag and project handle, resets all 6 effect slots (boundEffectId=-1,
 *          configValue=-1, per-slot DIEFFECT init via pcCifr_InitEffectSlot), then caches the
 *          DirectInput device handles from di_JoystickData[0]. No-op while FF is locked.
 */
void __cdecl pcCifr_InitContext_4DD500(pcCifr_context *ctx);
/**
 * @brief Tear down the currently-loaded effect project: release all 6 device effects, release the
 *        I-Force project (if loaded), then re-init the context.
 * @param ctx the FF loader context.
 * @details No-op while FF is locked.
 */
void __cdecl pcCifr_UnloadProject_4DD5EC(pcCifr_context *ctx);
/**
 * @brief Load an I-Force effect project file and seed the 6 effect slots.
 * @param ctx the FF loader context.
 * @param projectPath BUNDLE.003 project file path.
 * @param slotIdRanges per-slot effect-id range-max table (6 entries).
 * @param effectNames effect-name string table indexed by name id.
 * @return 6 on success, -1 if the project failed to load, 0 if FF locked.
 * @details Stores the project handle, and for each slot copies the default effect name
 *          (effectNames[idx]) and the id-range boundary (slotIdRanges[i]) into the slot record.
 */
int  __cdecl pcCifr_LoadProject_4DD62F(pcCifr_context *ctx, const char *projectPath,
                                       int *slotIdRanges, const char **effectNames);
/**
 * @brief Create/download all 6 slot effects onto the device (loops pcCifr_CreateEffect per slot).
 * @param ctx the FF loader context.
 * @return count of effects successfully created, 0 if FF locked, -1 if no device or no loaded project.
 * @details Requires a loaded project + device.
 */
int  __cdecl pcCifr_CreateAllEffects_4DD70C(pcCifr_context *ctx);
/**
 * @brief Release all 6 slot effects from the device (loops pcCifr_ReleaseEffect per slot).
 * @param ctx the FF loader context.
 * @details No-op while FF locked or when no device / project is present.
 *
 * Original: pc_cifr.c
 */
int __cdecl pcCifr_ReleaseAllEffects_4DD7A2(pcCifr_context *ctx);
/**
 * @brief Create a single I-Force effect for a slot.
 * @param slot the effect slot to populate.
 * @param effectName I-Force effect name to instantiate.
 * @param projectHandle the loaded I-Force project handle.
 * @return 1 on success, 0 on failure / FF locked / null slot.
 * @details Releases any prior effect, calls IFCreateEffects(projectHandle, effectName), then downloads
 *          each sub-effect's parameters (GetParameters, DIEP all). On an out-of-buffer error code,
 *          allocates the type-specific param buffer (gsys_Malloc, size from
 *          DIEFFECT.cbTypeSpecificParams) and retries.
 *
 * Original: pc_cifr.c
 */
char __cdecl pcCifr_CreateEffect_4DD82E(pcCifr_effect_slot *slot, const char *effectName, void *projectHandle);
/**
 * @brief Release a single slot's I-Force effect (IFReleaseEffects) and clear its effects handle.
 * @param slot the effect slot.
 * @param projectHandle the loaded I-Force project handle.
 * @return the IFReleaseEffects result, 0 if nothing to release.
 * @details No-op while FF locked or if not created.
 *
 * Original: pc_cifr.c
 */
char __cdecl pcCifr_ReleaseEffect_4DD9AE(pcCifr_effect_slot *slot, int projectHandle);
/**
 * @brief Start (play) a slot's effect via IDirectInputEffect::Start on each sub-effect (numEffects;
 *        compound effects have several).
 * @param slot the effect slot.
 * @param force when 0, no-op if the effect is already playing.
 * @return 1 started, 0 skipped (already playing), -1 on failure / locked.
 * @details Skips if already playing unless forced.
 */
int  __cdecl pcCifr_StartEffect_4DD9F3(pcCifr_effect_slot *slot, char force);
/**
 * @brief Stop a slot's effect via IDirectInputEffect::Stop on each sub-effect.
 * @param slot the effect slot.
 * @details No-op while FF locked or if not created.
 */
char __cdecl pcCifr_StopEffect_4DDAA0(pcCifr_effect_slot *slot);
/**
 * @brief Query whether a slot's effect is currently playing (IDirectInputEffect::GetEffectStatus,
 *        DIEGES_PLAYING bit).
 * @param slot the effect slot.
 * @return 1 if any sub-effect is playing; 0 otherwise / locked / on error.
 *
 * Original: pc_cifr.c
 */
char __cdecl pcCifr_IsEffectPlaying_4DDB17(pcCifr_effect_slot *slot);
/**
 * @brief Get a slot's current polar direction in degrees (rglDirection[0] / 100).
 * @param slot the effect slot.
 * @return direction in degrees, or -1 if FF locked / effect not created.
 */
int  __cdecl pcCifr_GetDirection_4DDBA3(pcCifr_effect_slot *slot);
/**
 * @brief Set a slot's polar direction (DIEP_DIRECTION).
 * @param slot the effect slot.
 * @param directionDeg direction in degrees (0..360).
 * @param restart non-zero -> DIEP_START (restart), 0 -> DIEP_NORESTART.
 * @return 1 applied; 2 unchanged (already this value); 0 on failure / locked.
 * @details Stores directionDeg*100 (centidegrees) into rglDirection[0] and applies it to every
 *          sub-effect.
 */
int  __cdecl pcCifr_SetDirection_4DDBD6(pcCifr_effect_slot *slot, unsigned int directionDeg, char restart);
/**
 * @brief Get a slot's current gain percentage (DIEFFECT.dwGain / 100).
 * @param slot the effect slot.
 * @return gain percentage, or -1 if FF locked / effect not created.
 */
unsigned int __cdecl pcCifr_GetGain_4DDCB9(pcCifr_effect_slot *slot);
/**
 * @brief Set a slot's gain (DIEP_GAIN).
 * @param slot the effect slot.
 * @param gainPct gain percentage (0..100).
 * @param restart non-zero -> DIEP_START (restart), 0 -> DIEP_NORESTART.
 * @return 1 applied; 2 unchanged; 0 on failure / locked.
 * @details Stores gainPct*100 into DIEFFECT.dwGain (0..10000) and applies it to every sub-effect.
 */
int  __cdecl pcCifr_SetGain_4DDCEB(pcCifr_effect_slot *slot, unsigned int gainPct, char restart);
/**
 * @brief Get a slot's current duration in milliseconds (DIEFFECT.dwDuration / 1000).
 * @param slot the effect slot.
 * @return duration in ms, or -1 if FF locked / effect not created.
 */
unsigned int __cdecl pcCifr_GetDuration_4DDDC8(pcCifr_effect_slot *slot);
/**
 * @brief Set a slot's duration (DIEP_DURATION).
 * @param slot the effect slot.
 * @param durationMs duration in milliseconds.
 * @param restart non-zero -> DIEP_START (restart), 0 -> DIEP_NORESTART.
 * @return 1 applied; 2 unchanged; 0 on failure / locked.
 * @details Stores durationMs*1000 into DIEFFECT.dwDuration (microseconds) and applies it to every
 *          sub-effect.
 */
int  __cdecl pcCifr_SetDuration_4DDDFA(pcCifr_effect_slot *slot, int durationMs, char restart);
/**
 * @brief Return the slot's type-specific parameter buffer.
 * @param slot Effect slot.
 * @return slot->typeSpecificParams, or NULL.
 * @details NULL while force feedback is locked or the slot has no effects. No callers in the shipped
 *          game.
 */
void *__cdecl pcCifr_GetTypeSpecificParams_4DDED0(pcCifr_effect_slot *slot);
/**
 * @brief Replace a slot's DIEFFECT type-specific parameter block (DIEP_TYPESPECIFICPARAMS).
 * @param slot the effect slot.
 * @param size size of the type-specific block (asserts > 0).
 * @param src source bytes to copy.
 * @param restart non-zero -> DIEP_START (restart), 0 -> DIEP_NORESTART.
 * @return true if SetParameters succeeded; false on failure / locked.
 * @details Frees the old buffer, allocates+copies the new one, updates
 *          cbTypeSpecificParams/lpvTypeSpecificParams, and re-applies to the first sub-effect.
 *
 * Original: pc_cifr.c
 */
bool __cdecl pcCifr_SetTypeSpecificParams_4DDEFA(pcCifr_effect_slot *slot, size_t size, void *src, char restart);
/**
 * @brief Read the GUID of the slot's first DirectInput effect.
 * @param slot Effect slot.
 * @param outGuid Receives the effect GUID.
 * @return true on success; false while FF is locked, without effects or when
 *         IDirectInputEffect::GetEffectGuid fails.
 * @details No callers in the shipped game.
 */
bool __cdecl pcCifr_GetEffectGuid_4DDFE8(pcCifr_effect_slot *slot, GUID *outGuid);
/**
 * @brief Reset a slot's embedded DIEFFECT descriptor to defaults: dwSize=52, dwFlags=0x21
 *        (DIEFF_POLAR|DIEFF_OBJECTOFFSETS), cAxes=32, wires the inline rgdwAxes / rglDirection /
 *        lpEnvelope pointers to the slot's own storage, sets DIENVELOPE.dwSize=20, and frees any prior
 *        type-specific params buffer.
 * @param slot the effect slot.
 *
 * Original: pc_cifr.c
 */
void __cdecl pcCifr_InitEffectSlot_4DE035(pcCifr_effect_slot *slot);
/**
 * @brief Public API: select and load the force-feedback effect set for a craft type.
 * @param effectSetId target effect-set id (0..8), or negative to disable.
 * @return 1 if loaded (or already current / disabled), 0 on load failure.
 * @details Unloads the current project, clears the active flags, loads the BUNDLE.003 project, creates
 *          the effects, and records the new set id. A negative id disables FF (set id = 9).
 *
 * Original: pc_cifr.c
 */
char __cdecl pcCifr_LoadEffectSet_4DE0E0(int effectSetId);
/**
 * @brief Public hot entry: trigger/update a force-feedback effect by id.
 * @param effectId effect id; mapped to a slot via the id-range table.
 * @param gainPct gain 0..100, or <0 to leave unchanged.
 * @param directionDeg polar direction 0..360 deg, or <0 to leave unchanged.
 * @param durationMs effect duration in ms, or <0 to leave unchanged.
 * @param rampFlags bit0 -> axis-ramp X, bit1 -> axis-ramp Y; 0 = no ramp.
 * @return 1 if triggered or skipped (locked/gated); 0 on bind/start failure.
 * @details Binds the effect to its slot, stops a stale instance, applies any of gain/direction/duration
 *          that are >= 0, then starts it. When rampFlags is set, drives the device axis-ramp output
 *          from the effect duration (infinite duration -> 3.0s, else clamped to 2.5s). No-op (returns
 *          1) while FF is locked or gated by game_Options_704240.
 */
char __cdecl pcCifr_PlayEffect_4DE1DD(unsigned int effectId, signed int gainPct, signed int directionDeg,
                                      int durationMs, char rampFlags);
/**
 * @brief Stop an effect by id: clear its active flag and, if the effect is created and currently bound
 *        to this id, stop it.
 * @param effectId the effect id to stop.
 */
char __cdecl pcCifr_StopEffectById_4DE3AE(unsigned int effectId);
/**
 * @brief Stop every slot's currently-bound effect (iterates the 6 slots, calling pcCifr_StopEffectById
 *        on each boundEffectId).
 */
void __cdecl pcCifr_StopAllEffects_4DE423(void);
/**
 * @brief Map an effect id to its slot index by walking the 6 slots' id-range boundaries
 *        (slot.configValue) until effectId fits.
 * @param effectId the effect id to locate.
 * @return slot index 0..5, or -1 if no slot covers the id.
 *
 * Original: pc_cifr.c
 */
int  __cdecl pcCifr_EffectIdToSlot_4DE45D(unsigned int effectId);
/**
 * @brief Classify how slot[slotIndex]'s current binding relates to a requested effect id (compares
 *        boundEffectId + the slot name vs the effect-name table).
 * @param slotIndex target slot index (0..5); negative -> -1.
 * @param effectId requested effect id.
 * @return -1 invalid; 0 already bound to this id; 1 name matches; 2 slot empty; 3 bound id below; 4
 *         bound id above.
 *
 * Original: pc_cifr.c
 */
int  __cdecl pcCifr_MatchSlotEffect_4DE49F(int slotIndex, unsigned int effectId);
/**
 * @brief Ensure an effect id is bound to its slot.
 * @param effectId effect id to bind.
 * @param forceRebind when 0, abort if the slot is currently playing a conflicting effect; when
 *       non-zero, rebind regardless.
 * @return 1 on success (bound or already current); 0 on failure / busy.
 * @details Maps id -> slot, classifies via pcCifr_MatchSlotEffect; if a rebind is needed, copies the
 *          effect name and (re)creates the device effect.
 *
 * Original: pc_cifr.c
 */
char __cdecl pcCifr_BindEffect_4DE53A(unsigned int effectId, char forceRebind);
/**
 * @brief Set the spring coefficients of a condition effect.
 * @param effectId the effect id whose params to patch.
 * @param coefficient coefficient for both directions of both axes (0..10000).
 * @details The type-specific block is a DICONDITION[2] (one per axis); a copy gets lPositiveCoefficient
 *          = lNegativeCoefficient = coefficient on both axes and is uploaded via
 *          pcCifr_SetTypeSpecificParams (restart only when the effect is not playing).
 *          craft_TickThrottleFfAndPitch_41A183 calls it on effect 0 ("GForce", a spring).
 */
char __cdecl pcCifr_PatchEffectParams_4DE601(unsigned int effectId, LONG coefficient);
/**
 * @brief Apply the force-feedback axis ramp to the active joystick's output axes.
 * @param rampFlags bit0 = latch X channel, bit1 = latch Y channel.
 * @param effectId effect id; selects the ramp config variant (1 or 2).
 * @details Gated by FF-lock, the IDF-enabled config flag, and the game FF-gating bits
 *          (game_Options_704240 0x20/0x40). Loads per-effect-set clamp constants from the ramp config
 *          table, then for each of the two ramp channels (X = axisRampX, Y = secondary) clamps the
 *          joystick axis value (rising vs falling band) and writes it back to the preferred joystick's
 *          axis output.
 *
 * Original: pc_cifr.c
 */
void __cdecl pcCifr_ApplyAxisRamp_4DE6DE(char rampFlags, int effectId);

#ifdef __cplusplus
}
#endif
