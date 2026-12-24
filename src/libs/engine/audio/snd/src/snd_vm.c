/**
 * @file snd_vm.c
 * @brief SoundMacro bytecode VM: the opcode handlers and the dispatch
 *        engine.
 *
 * snd_VmStep_59257C runs one tick of a voice's program: the delayed voice
 * start, the key-off trap, the wait countdown and the op dispatch loop.
 * Each op is an 8-byte word copied into snd_VmCurrentOp_6E18E0; a handler
 * result of 0 fetches the next op, non-zero ends the tick. Ops without a
 * handler are no-ops that continue.
 *
 * Op word bytes: byte0 opcode, byte1 = op->flags, bytes2-3 = op->imm0,
 * bytes4-5 = op->imm1, bytes6-7 = op->imm2.
 *
 * Time unit: the VM fixed time unit is 1/256 ms (snd_VmMsToFixedTime_58F8AF);
 * every tick subtracts snd_PortamentoStep_6E14C8.
 *
 * Address clusters 0x58F8AF..0x591483 (opcode handlers) and
 * 0x59257C..0x592E44 (dispatch engine).
 *
 * Original source file: snd.c (binary).
 */

#include <stdbool.h>

#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

extern uint8_t snd_Initialized_6E1940;
char __fastcall snd_ChanIface_IsActive_598587(uint8_t channelIdx);
static int __fastcall snd_VoiceArmKeyOff_590033(unsigned int vid);
static void __fastcall snd_VmSetPortamentoStartPitch_59064F(snd_Voice *vox,
                                                            unsigned int sampleRootRate);
static unsigned int __fastcall snd_VmShiftRight8_590D6D(unsigned int x);

/* Sample descriptor filled by op 0x10 STARTSAMPLE (snd_FindSample_58D5ED). */
static snd_SampleDesc snd_VmSampleDesc_6E1488;

snd_SoundMacroOp_t snd_VmCurrentOp_6E18E0;

/* The binary table holds 16 entries; op 0x32 writes with an unmasked byte
 * id, so all 256 ids are declared here. */
uint8_t snd_ChannelFlags_7D1F60[256];

void __fastcall snd_VmMsToFixedTime_58F8AF(unsigned int *duration) {
    *duration <<= 8;
}

unsigned int __fastcall snd_VmTicksToFixedTime_58F8C7(unsigned int *duration, snd_Voice *vox) {
    unsigned int scaled = 32000 * *duration;
    unsigned int result = 8 * (scaled / snd_LookupTempoScalar_58BAD4(vox));
    *duration = result;
    return result;
}

/* 8-byte opcode word as two 32-bit words. */
static inline uint32_t snd_vm_w0(const snd_SoundMacroOp_t *op) {
    return (uint32_t)op->opcode | ((uint32_t)op->flags << 8) | ((uint32_t)op->imm0 << 16);
}

static inline uint32_t snd_vm_w1(const snd_SoundMacroOp_t *op) {
    return (uint32_t)op->imm1 | ((uint32_t)op->imm2 << 16);
}

/** @brief Op 0x04 WAITTICKS: arm the wait countdown (waitTimer). */
static bool __fastcall snd_VmOp04_WaitTicks_58F8FC(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    uint32_t w1 = snd_vm_w1(op);

    if ((w0 >> 8) & 1) {
        if ((vox->flags & 0x30) == 0) {
            return 0;
        }
        vox->flags |= 4u;
    } else {
        vox->flags &= ~4u;
    }
    if (w0 & 0x1000000) {
        if ((vox->flags & 0x20) == 0 && !snd_ChanIface_IsActive_598587((uint8_t)vox->vidHandle)) {
            return 0;
        }
        vox->flags |= 0x80000u;
    } else {
        vox->flags &= ~0x80000u;
    }
    if (w0 & 0x10000) {
        vox->waitTimer = (int)(snd_RandomU32_58B9BE() & 0xFFFF) % (int)(uint16_t)(w1 >> 16);
    } else {
        vox->waitTimer = (uint16_t)(w1 >> 16);
    }
    if (vox->waitTimer != 0xFFFF) {
        if ((w1 >> 8) & 1) {
            snd_VmMsToFixedTime_58F8AF((unsigned int *)&vox->waitTimer);
        } else {
            snd_VmTicksToFixedTime_58F8C7((unsigned int *)&vox->waitTimer, vox);
        }
    }
    return vox->waitTimer != 0;
}

/** @brief Op 0x07 WAITMS: force the ms switch (high byte of imm1 = 1) in the op copy and run op 0x04. */
static bool __fastcall snd_VmOp07_WaitMs_58FA54(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    op->imm1 = (uint16_t)((op->imm1 & 0x00FF) | 0x0100);
    return snd_VmOp04_WaitTicks_58F8FC(vox, op);
}

/** @brief Op 0x00 END: stop the macro and free the voice slot. */
static char __fastcall snd_VmOp00_End_58FA76(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    (void)op;
    vox->programBase = NULL;
    vox->priority = 0;
    snd_DetachVoice_58D82C(vox);
    vox->vidHandle = 0xFFFFFFFFu;
    return 1;
}

/** @brief Op 0x01 STOP / RETURN. */
static char __fastcall snd_VmOp01_StopOrReturn_58FAAA(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    if (!op->flags || !vox->returnBase) {
        return snd_VmOp00_End_58FA76(vox, op);
    }
    vox->programBase = vox->returnBase;
    vox->programPC = vox->returnPC;
    return 0;
}

/** @brief Op 0x02 SPLITKEY: branch to macro imm0, step imm1 when currentNote >= byte1. */
static char __fastcall snd_VmOp02_SplitKey_58FAFB(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    snd_SoundMacroOp_t *target;
    if (vox->currentNote >= (int)(uint8_t)op->flags) {
        target = snd_FindProgram_58D53C((int16_t)op->imm0);
        if (target) {
            vox->programBase = target;
            vox->programPC = &target[op->imm1];
        }
    }
    return 0;
}

/** @brief Op 0x03 SPLITVEL: branch when the velocity (high word of volume) >= byte1. */
static char __fastcall snd_VmOp03_SplitVel_58FB5A(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    snd_SoundMacroOp_t *target;
    if ((vox->volume >> 16) >= (uint8_t)op->flags) {
        target = snd_FindProgram_58D53C((int16_t)op->imm0);
        if (target) {
            vox->programBase = target;
            vox->programPC = &target[op->imm1];
        }
    }
    return 0;
}

/** @brief Op 0x0A SPLITMOD: branch when the mod wheel (CC route 4 >> 7) >= byte1. */
static char __fastcall snd_VmOp0A_SplitMod_58FBB9(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    snd_SoundMacroOp_t *target;
    if (vox->keygroupId != 255 &&
        (uint8_t)((int)snd_VoiceGetCcRoute4_58C695(vox) >> 7) >= (int)(uint8_t)op->flags) {
        target = snd_FindProgram_58D53C((int16_t)op->imm0);
        if (target) {
            vox->programBase = target;
            vox->programPC = &target[op->imm1];
        }
    }
    return 0;
}

/** @brief Op 0x13 SPLITRND: branch when (rand & 0xFF) >= byte1. */
static char __fastcall snd_VmOp13_SplitRnd_58FC3C(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    snd_SoundMacroOp_t *target;
    if (vox->keygroupId != 255 &&
        (uint8_t)snd_RandomU32_58B9BE() >= (int)(uint8_t)op->flags) {
        target = snd_FindProgram_58D53C((int16_t)op->imm0);
        if (target) {
            vox->programBase = target;
            vox->programPC = &target[op->imm1];
        }
    }
    return 0;
}

/** @brief Op 0x06 GOTO with return point (CALL). */
static char __fastcall snd_VmOp06_Call_58FCB2(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    snd_SoundMacroOp_t *target = snd_FindProgram_58D53C((int16_t)op->imm0);
    if (!target) {
        return snd_VmOp00_End_58FA76(vox, op);
    }
    vox->returnBase = vox->programBase;
    vox->returnPC = vox->programPC;
    vox->programBase = target;
    vox->programPC = &target[op->imm1];
    return 0;
}

/** @brief Op 0x28 TRAPEVENT: arm the key-off trap at macro imm0, step imm1. */
static char __fastcall snd_VmOp28_TrapEvent_58FD1B(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    snd_SoundMacroOp_t *target = snd_FindProgram_58D53C((int16_t)op->imm0);
    if (target) {
        vox->trapBase = target;
        vox->trapPC = &target[op->imm1];
    }
    return 0;
}

/** @brief Op 0x29 UNTRAPEVENT: clear the key-off trap. */
static char __fastcall snd_VmOp29_UntrapEvent_58FD61(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    (void)op;
    vox->trapPC = NULL;
    vox->trapBase = NULL;
    return 0;
}

/** @brief Op 0x05 LOOP: jump back to step imm1 a counted number of times. */
static char __fastcall snd_VmOp05_Loop_58FD87(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    uint32_t w1 = snd_vm_w1(op);

    if (vox->loopCountdown) {
        goto dec;
    }
    if (w0 & 0x10000) {
        vox->loopCountdown =
            (uint16_t)((int)(snd_RandomU32_58B9BE() & 0xFFFF) % (int)(uint16_t)(w1 >> 16));
    } else {
        vox->loopCountdown = (uint16_t)(w1 >> 16);
    }
    if (vox->loopCountdown != 0xFFFF) {
        ++vox->loopCountdown;
    dec:
        if (!--vox->loopCountdown) {
            return 0;
        }
    }
    if (((w0 >> 8) & 1) && (vox->flags & 0x4000000) == 0 && (vox->flags & 8) != 0) {
        vox->loopCountdown = 0;
        return 0;
    }
    vox->programPC = &vox->programBase[op->imm1];
    return 0;
}

/** @brief Op 0x08 PLAYMACRO: start a child macro voice. */
static char __fastcall snd_VmOp08_PlayMacro_58FE88(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    int16_t clampedWord = 0;
    uint8_t clampedNote;
    uint8_t noteByte;
    int rawNote;

    rawNote = (signed char)op->flags + (uint16_t)vox->keyOnNote;
    if (rawNote >= 0) {
        if (rawNote <= 127) {
            clampedWord = (int16_t)((signed char)op->flags + vox->keyOnNote);
        } else {
            clampedWord = (int16_t)((clampedWord & 0xFF00) | 127); /* LOBYTE = 127 */
        }
        clampedNote = (uint8_t)clampedWord;
    } else {
        clampedNote = 0;
    }
    noteByte = clampedNote;
    if (vox->streamFlag) {
        noteByte = clampedNote | 0x80;
    }
    vox->childHandle = (int)snd_KeyOnSoundMacro_58E3C4(
        (int)((uint8_t)(op->imm1 >> 8) | ((uint8_t)(op->imm2) << 8) | ((uint16_t)op->imm0 << 16)),
        (int16_t)vox->rootObjectId,
        noteByte,
        (char)(uint8_t)(vox->volume >> 16),
        (char)(uint8_t)((unsigned int)vox->pan >> 16),
        (char)vox->keygroupId,
        (char)vox->keygroupVariant,
        op->imm1,
        (char)vox->voiceCcOverrideIdx,
        0,
        (char)vox->volumeGroup);
    /* A failed key-on returns -1; the binary then writes
     * snd_Voices_7D1F80[255].parentHandle, past the 64-entry table. The
     * write is skipped for an index outside the table. */
    if ((uint8_t)vox->childHandle < 64) {
        snd_Voices_7D1F80[(uint8_t)vox->childHandle].parentHandle = (int)vox->vidHandle;
    }
    return 0;
}

/** @brief Op 0x09 SENDKEYOFF: key off the voices whose vid matches. */
static char __fastcall snd_VmOp09_SendKeyOff_58FFA7(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    unsigned int slot;
    int vidBase;
    vidBase = ((int)(uint16_t)op->imm0 << 16) | (((int)(uint8_t)op->flags << 8) + (uint16_t)vox->keyOnNote);
    for (slot = 0; slot < (unsigned int)snd_MaxChannels_7DA3A0; ++slot) {
        if (snd_Voices_7D1F80[slot].vidHandle == (slot | (unsigned int)vidBase)) {
            snd_VoiceArmKeyOff_590033(slot | (unsigned int)vidBase);
        }
    }
    return 0;
}

/** @brief Set the key-off flag (0x8) on the voice whose vidHandle equals vid.
 *  Original: snd.c */
static int __fastcall snd_VoiceArmKeyOff_590033(unsigned int vid) {
    if (!snd_Initialized_6E1940 || vid == 0xFFFFFFFFu ||
        snd_Voices_7D1F80[(uint8_t)vid].vidHandle != vid) {
        return -1;
    }
    snd_Voices_7D1F80[(uint8_t)vid].flags |= 8u;
    return 0;
}

/** @brief Op 0x30 ADDAGECOUNT: age += (int16)imm0 << 16, integer part clamped to 0..0xFFFF. */
static char __fastcall snd_VmOp30_AddAgeCount_590099(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    int newAge = (int16_t)op->imm0 + (int)(vox->age >> 16);
    if (newAge >= 0) {
        vox->age = (newAge <= 0xFFFF) ? ((unsigned int)newAge << 16) : 0xFFFF0000u;
    } else {
        vox->age = 0;
    }
    return 0;
}

/** @brief Op 0x31 SETAGECOUNT: age = imm0 << 16. */
static char __fastcall snd_VmOp31_SetAgeCount_5900FC(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    vox->age = (uint32_t)op->imm0 << 16;
    return 0;
}

/** @brief Op 0x38 AGECNTSPEED: ageCountSpeed = (age >> 8) / time (time = imm dword, 0 -> 0). */
static char __fastcall snd_VmOp38_AgeCntSpeed_590125(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t time = snd_vm_w1(op);
    if (time) {
        vox->ageCountSpeed = (uint16_t)((vox->age >> 8) / time);
    } else {
        vox->ageCountSpeed = 0;
    }
    return 0;
}

/** @brief Op 0x37 ADDPRIORITY: priority += (int16)imm0, clamped 0..255. */
static char __fastcall snd_VmOp37_AddPriority_590166(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    int16_t newPriority = (int16_t)(op->imm0 + vox->priority);
    if (newPriority >= 0) {
        vox->priority = (newPriority <= 255) ? (uint8_t)newPriority : 0xFF;
    } else {
        vox->priority = 0;
    }
    return 0;
}

/** @brief Op 0x36 SETPRIORITY: priority = byte1. */
static char __fastcall snd_VmOp36_SetPriority_5901C5(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    vox->priority = op->flags;
    return 0;
}

/** @brief Op 0x32 SENDFLAG: snd_ChannelFlags_7D1F60[byte1] = byte2. */
static char __fastcall snd_VmOp32_SendFlag_5901E5(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    (void)vox;
    snd_ChannelFlags_7D1F60[op->flags] = (uint8_t)(op->imm0 & 0xFF);
    return 0;
}

/** @brief Op 0x33 PITCHWHEELR: pitch-wheel range down = byte2, up = byte1 (semitones). */
static char __fastcall snd_VmOp33_PitchWheelR_590212(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    vox->pitchWheelRange[0] = (uint8_t)(op->imm0 & 0xFF);
    vox->pitchWheelRange[1] = op->flags;
    return 0;
}

/** @brief Shared tail of the note ops: targetPitch <<= 16, then wait. */
static bool __fastcall snd_VmCommitPitchAndWait_590240(snd_Voice *vox, snd_SoundMacroOp_t *op,
                                                       int prevPitch) {
    (void)prevPitch;
    vox->targetPitch = (int)((unsigned int)vox->targetPitch << 16);
    op->opcode = 4;
    op->flags = 0;
    op->imm0 = 0;
    return snd_VmOp04_WaitTicks_58F8FC(vox, op);
}

/** @brief Detune offset for the pitch ratio in targetPitch (low word). */
static int __fastcall snd_VmComputeDetuneOffset_590275(snd_Voice *vox) {
    if (!vox->detune) {
        return 0;
    }
    if (vox->detune <= 0) {
        return vox->detune *
               (vox->targetPitch - (uint16_t)snd_PitchSemitoneDown_598BD2((uint16_t)vox->targetPitch)) / 100;
    }
    return vox->detune *
           ((uint16_t)snd_PitchSemitoneUp_598BBB((uint16_t)vox->targetPitch) - vox->targetPitch) / 100;
}

/** @brief Op 0x19 SETNOTE: currentNote = byte1, detune = byte2, then wait. */
static bool __fastcall snd_VmOp19_SetNote_590316(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    int prevPitch = vox->targetPitch;
    vox->currentNote = op->flags;
    vox->targetPitch = (uint16_t)snd_NoteToPitchRatio_598B60((uint8_t)vox->currentNote, vox->rootKeyRate);
    vox->detune = (int8_t)(uint8_t)op->imm0;
    vox->targetPitch += snd_VmComputeDetuneOffset_590275(vox);
    return snd_VmCommitPitchAndWait_590240(vox, op, prevPitch);
}

/** @brief Op 0x18 ADDNOTE: transpose by byte1, detune = byte2, then wait. */
static bool __fastcall snd_VmOp18_AddNote_59039A(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    int prevPitch = vox->targetPitch;
    uint16_t newNote;
    if (w0 >> 24) {
        newNote = (uint16_t)(op->flags + vox->keyOnNote);
    } else {
        newNote = (uint16_t)(op->flags + vox->currentNote);
    }
    vox->currentNote = newNote;
    vox->targetPitch = (uint16_t)snd_NoteToPitchRatio_598B60((uint8_t)vox->currentNote, vox->rootKeyRate);
    vox->detune = (int8_t)(uint8_t)op->imm0;
    vox->targetPitch += snd_VmComputeDetuneOffset_590275(vox);
    return snd_VmCommitPitchAndWait_590240(vox, op, prevPitch);
}

/** @brief Op 0x1A LASTNOTE: currentNote = lastNote + byte1, detune = byte2, then wait. */
static bool __fastcall snd_VmOp1A_LastNote_59045B(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    int prevPitch = vox->targetPitch;
    vox->currentNote = (uint16_t)(op->flags + vox->lastNote);
    vox->targetPitch = (uint16_t)snd_NoteToPitchRatio_598B60((uint8_t)vox->currentNote, vox->rootKeyRate);
    vox->detune = (int8_t)(uint8_t)op->imm0;
    vox->targetPitch += snd_VmComputeDetuneOffset_590275(vox);
    return snd_VmCommitPitchAndWait_590240(vox, op, prevPitch);
}

/** @brief Op 0x10 STARTSAMPLE: load sample (u16 at op+1) into the voice channel. */
static bool __fastcall snd_VmOp10_StartSample_5904ED(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    int prevPitch;
    uint8_t channelIdx;

    if (snd_FindSample_58D5ED((int16_t)(w0 >> 8), &snd_VmSampleDesc_6E1488)) {
        return 0;
    }
    if (w0 >> 24) {
        snd_VmSampleDesc_6E1488.startSample =
            (int32_t)(snd_vm_w1(op) * (127u - (vox->volume >> 16)) / 0x7Fu);
    } else {
        snd_VmSampleDesc_6E1488.startSample = (int32_t)snd_vm_w1(op);
    }
    if ((uint32_t)snd_VmSampleDesc_6E1488.startSample >= snd_VmSampleDesc_6E1488.endSample) {
        snd_VmSampleDesc_6E1488.startSample = (int32_t)(snd_VmSampleDesc_6E1488.endSample - 1);
    }
    channelIdx = (uint8_t)vox->vidHandle;
    if (vox->flags & 0x200) {
        snd_ChanIface_LoadSample_5985A1(channelIdx, &snd_VmSampleDesc_6E1488, 0);
    } else {
        snd_ChanIface_LoadSample_5985A1(channelIdx, &snd_VmSampleDesc_6E1488, 1);
    }
    snd_VmSetPortamentoStartPitch_59064F(vox, (unsigned int)snd_VmSampleDesc_6E1488.rateAndRootKey);
    vox->rootKeyRate = (unsigned int)snd_VmSampleDesc_6E1488.rateAndRootKey;
    vox->sampleDataBase = snd_VmSampleDesc_6E1488.dataBase;
    vox->flags |= 0x20u;
    if (vox->flags & 0x100) {
        return 0;
    }
    prevPitch = vox->targetPitch;
    vox->targetPitch = (uint16_t)snd_NoteToPitchRatio_598B60((uint8_t)vox->currentNote, vox->rootKeyRate);
    vox->targetPitch += snd_VmComputeDetuneOffset_590275(vox);
    return snd_VmCommitPitchAndWait_590240(vox, op, prevPitch);
}

/** @brief portamentoStartPitch = NoteToPitchRatio(lastNote, sampleRootRate) << 16.
 *  Original: snd.c */
static void __fastcall snd_VmSetPortamentoStartPitch_59064F(snd_Voice *vox,
                                                            unsigned int sampleRootRate) {
    vox->portamentoStartPitch =
        (int)((unsigned int)(uint16_t)snd_NoteToPitchRatio_598B60(vox->lastNote, sampleRootRate) << 16);
}

/** @brief Op 0x11 STOPSAMPLE: release the voice channel. */
static char __fastcall snd_VmOp11_StopSample_590686(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    (void)op;
    snd_ChanIface_StopSample_5985C2((uint8_t)vox->vidHandle, 1);
    return 0;
}

/** @brief Op 0x12 KEYOFF: request a key-off of this voice (flags |= 0x80). */
static char __fastcall snd_VmOp12_KeyOff_5906AB(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    (void)op;
    vox->flags |= 0x80u;
    return 0;
}

/** @brief Op 0x1C VIBRATO: set up the vibrato LFO. */
static char __fastcall snd_VmOp1C_Vibrato_5906CC(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    unsigned int step;
    signed char levelNote;

    if (w0 & 0x3000000) {
        vox->flags |= 0x4000u;
    } else {
        vox->flags &= ~0x4000u;
    }
    step = (unsigned int)op->imm2;
    if ((snd_vm_w1(op) >> 8) & 1) {
        snd_VmMsToFixedTime_58F8AF(&step);
    } else {
        snd_VmTicksToFixedTime_58F8C7(&step, vox);
    }
    if (step) {
        vox->flags |= 0x2000u;
        vox->mod.vibratoLfo.period = (int)step;
        levelNote = (signed char)op->flags;
        vox->mod.vibratoCents = (uint8_t)op->imm0;
        if (levelNote >= 0) {
            vox->mod.vibratoSemitones = (uint8_t)levelNote;
            vox->mod.vibratoLfo.phase = 0;
        } else {
            vox->mod.vibratoSemitones = (uint8_t)(-levelNote);
            vox->mod.vibratoLfo.phase = (int)((unsigned int)vox->mod.vibratoLfo.period >> 1);
        }
    } else {
        vox->flags &= ~0x2000u;
    }
    return 0;
}

/** @brief Op 0x50 SETUPLFO: LFO[byte1].period = imm0 ms << 8. */
static char __fastcall snd_VmOp50_SetupLfo_5907D7(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint8_t lfoIdx = op->flags;
    unsigned int step = (unsigned int)op->imm0;
    snd_VoiceLfo *lfo = &(&vox->lfo0)[lfoIdx];
    snd_VmMsToFixedTime_58F8AF(&step);
    if (lfo->period) {
        lfo->phase = 0;
    }
    lfo->period = step;
    return 0;
}

/** @brief Op 0x1F SETPITCH: targetPitch = snd_RateToQ12PitchRatio_599249(u16 at op+1) << 16. */
static char __fastcall snd_VmOp1F_SetPitch_590857(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    vox->flags |= 0x100u;
    vox->targetPitch =
        (int)((unsigned int)(uint16_t)snd_RateToQ12PitchRatio_599249((uint16_t)(w0 >> 8)) << 16);
    return 0;
}

/** @brief Op 0x0C SETADSR: load ADSR table (u16 at op+1) into the channel. */
static char __fastcall snd_VmOp0C_SetAdsr_59089D(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    snd_EnvelopePacket *found = (snd_EnvelopePacket *)snd_FindEnvelope_58D6CA((int16_t)(w0 >> 8));
    if (found) {
        snd_EnvelopePacket envelope = *found;
        snd_ChanIface_SetEnvelope_598606((uint8_t)vox->vidHandle, &envelope);
        vox->flags |= 0x200u;
    }
    return 0;
}

/** @brief Ops 0x1D / 0x1E PITCHSWEEP1/2: arm pitch sweep sweepIdx, then wait. */
static char __fastcall snd_VmOp1D_PitchSweep_590913(snd_Voice *vox, snd_SoundMacroOp_t *op,
                                                    int sweepIdx) {
    vox->pitchSweep[sweepIdx] = 0;
    vox->pitchSweepTimes[sweepIdx] = op->flags;
    vox->fade.pitchSweepCountdown[sweepIdx] = vox->pitchSweepTimes[sweepIdx];
    vox->mod.pitchSweepAdd[sweepIdx] =
        (int)((unsigned int)(uint16_t)snd_RateToQ12PitchRatio_599249((uint16_t)op->imm0) << 16);
    op->opcode = 0;
    op->flags = 0;
    op->imm0 = 0;
    return snd_VmOp04_WaitTicks_58F8FC(vox, op);
}

/** @brief Op 0x0E PANNING: start a linear pan sweep. */
static char __fastcall snd_VmOp0E_PanSweep_5909A4(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    unsigned int timeRaw;
    int width;

    vox->flags |= 0x8000u;
    vox->fade.panFadeTime = op->imm0;
    timeRaw = vox->fade.panFadeTime;
    snd_VmMsToFixedTime_58F8AF(&vox->fade.panFadeTime);
    width = (signed char)(uint8_t)op->imm1;
    vox->pan = (int)((unsigned int)op->flags << 16);
    vox->fade.panFadeTarget = (int)((unsigned int)vox->pan + ((unsigned int)width << 16));
    if (vox->fade.panFadeTime) {
        vox->panFadeSlope = (int)(((unsigned int)width << 16) / timeRaw);
    } else {
        vox->panFadeSlope = (int)((unsigned int)width << 16);
    }
    return 0;
}

/** @brief Op 0x0B PIANOPAN: pan from the note position. */
static char __fastcall snd_VmOp0B_SetPanFromNote_590A57(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    int pan;
    pan = ((int)(uint8_t)(op->imm0 >> 8) << 16) +
          (signed char)op->flags * (((int)vox->currentNote << 16) - ((int)(uint8_t)op->imm0 << 16)) / 128;
    if (pan >= 0) {
        if (pan > 8323072) {
            pan = 8323072;
        }
    } else {
        pan = 0;
    }
    vox->pan = pan;
    return 0;
}

/** @brief Map a 16.16 value through a 128-entry byte curve table. */
static int __fastcall snd_VmEvalCurve_590AEC(unsigned int value, uint8_t curveId) {
    if (curveId) {
        uint8_t *curve = (uint8_t *)snd_FindEnvelope_58D6CA(curveId);
        if (curve) {
            unsigned int idx = value >> 16;
            if (idx >= 0x7Fu) {
                return curve[idx] << 16;
            }
            return (int)((uint16_t)value * (curve[idx + 1] - curve[idx]) + (curve[idx] << 16));
        }
    }
    return (int)value;
}

/** @brief Op 0x0D SCALEVOLUME: scale and offset the voice volume. */
static char __fastcall snd_VmOp0D_ScaleVolume_590B7C(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    if ((op->imm1 >> 8) & 0xFF) {
        vox->volume = ((unsigned int)(uint8_t)op->flags * vox->startVolume) >> 7;
    } else {
        vox->volume = ((unsigned int)(uint8_t)op->flags * vox->volume) >> 7;
    }
    vox->volume += (unsigned int)(uint8_t)(w0 >> 16) << 16;
    if (vox->volume > 0x7F0000u) {
        vox->volume = 8323072;
    }
    vox->volume = (unsigned int)snd_VmEvalCurve_590AEC(vox->volume, (uint8_t)(op->imm0 >> 8));
    return 0;
}

/** @brief Op 0x0F ENVELOPE: start a linear volume ramp. */
static char __fastcall snd_VmOp0F_FadeVolumeToTarget_590C49(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    int target;
    int ticks;
    unsigned int value;

    vox->fade.volFadeTime = (int)op->imm2;
    if ((snd_vm_w1(op) >> 8) & 1) {
        snd_VmMsToFixedTime_58F8AF((unsigned int *)&vox->fade.volFadeTime);
    } else {
        snd_VmTicksToFixedTime_58F8C7((unsigned int *)&vox->fade.volFadeTime, vox);
    }
    ticks = (int)snd_VmShiftRight8_590D6D((unsigned int)vox->fade.volFadeTime);
    if (!ticks) {
        ticks = 1;
    }
    value = ((unsigned int)(uint8_t)(w0 >> 16) << 16) +
            (((unsigned int)(uint8_t)op->flags * vox->volume) >> 7);
    if (value > 0x7F0000) {
        value = 8323072;
    }
    target = snd_VmEvalCurve_590AEC(value, (uint8_t)(op->imm0 >> 8));
    vox->mod.volFadeTarget = target;
    vox->mod.volFadeSlope = (int)((unsigned int)target - vox->volume) / ticks;
    vox->flags |= 0x10000u;
    return 0;
}

/** @brief Return x >> 8 (fixed time -> whole ms; used by op 0x0F).
 *  Original: snd.c */
static unsigned int __fastcall snd_VmShiftRight8_590D6D(unsigned int x) {
    return x >> 8;
}

/** @brief Op 0x17 RNDNOTE: pick a random note and execute it as op 0x19 SETNOTE. */
static char __fastcall snd_VmOp17_RandomNote_590D7E(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    uint32_t w0 = snd_vm_w0(op);
    char hiClamped;
    char hiSel;
    char loClamped;
    char loSel;
    int16_t hiRel;
    int16_t loRel;
    uint8_t noteHi;
    uint8_t noteLo;
    uint8_t detune;

    if ((op->imm1 >> 8) & 0xFF) {
        loRel = (int16_t)(vox->currentNote - (uint8_t)op->flags);
        hiRel = (int16_t)((uint8_t)(w0 >> 24) + vox->currentNote);
        if (loRel >= 0) {
            if (loRel <= 127) {
                loClamped = (char)((uint8_t)vox->currentNote - op->flags);
            } else {
                loClamped = 127;
            }
            loSel = loClamped;
        } else {
            loSel = 0;
        }
        noteLo = (uint8_t)loSel;
        if (hiRel >= 0) {
            if (hiRel <= 127) {
                hiClamped = (char)((uint8_t)(w0 >> 24) + (uint8_t)vox->currentNote);
            } else {
                hiClamped = 127;
            }
            hiSel = hiClamped;
        } else {
            hiSel = 0;
        }
        noteHi = (uint8_t)hiSel;
    } else {
        noteLo = op->flags;
        noteHi = (uint8_t)(w0 >> 24);
        if (noteLo > (int)noteHi) {
            noteLo = (uint8_t)(w0 >> 24);
            noteHi = op->flags;
        }
    }
    if ((uint8_t)op->imm1) {
        detune = (uint8_t)((int)(snd_RandomU32_58B9BE() & 0xFFFF) % 201 - 100);
    } else {
        detune = (uint8_t)(w0 >> 16);
    }
    {
        uint32_t newW0 = ((uint32_t)((int)(snd_RandomU32_58B9BE() & 0xFFFF) % (noteHi - noteLo + 1) + noteLo)
                          << 8) |
                         ((uint32_t)detune << 16) | 0x19u;
        op->opcode = (uint8_t)newW0;
        op->flags = (uint8_t)(newW0 >> 8);
        op->imm0 = (uint16_t)(newW0 >> 16);
        op->imm1 = 0;
        op->imm2 = 0;
    }
    snd_VmOp19_SetNote_590316(vox, op);
    return 0;
}

/** @brief Op 0x35: set voice flag 0x20000 (no reader of it in snd). */
static char __fastcall snd_VmOp35_SetFlag20000_590F25(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    (void)op;
    vox->flags |= 0x20000u;
    return 0;
}

/** @brief Op 0x34: set voice flag 0x40000 (one-shot hook snd_null_598649). */
static char __fastcall snd_VmOp34_SetFlag40000_590F49(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    (void)op;
    vox->flags |= 0x40000u;
    return 0;
}

/** @brief Append one source to a controller-selection list (ops 0x40..0x46). */
static void __fastcall snd_VmCtrlSelAddEntry_590F6D(snd_VoiceCcRoutingRecord *sel,
                                                    snd_SoundMacroOp_t *op) {
    uint8_t slot;
    uint8_t source;

    if (sel->entryCount < 4u) {
        slot = sel->entryCount;
        sel->entryCount = (uint8_t)(slot + 1);
        source = op->flags;
        switch (source) {
        case 0x80: source = 0x80; break;
        case 0x81: source = 0x82; break;
        case 0x82: source = 0xA0; break;
        case 0x83: source = 0xA1; break;
        case 0x84: source = 0x83; break;
        case 0x85: source = 0x84; break;
        default: break;
        }
        sel->entries[slot].sourceCode = source;
        sel->entries[slot].combine = (uint8_t)op->imm1;
        sel->entries[slot].weight = (int16_t)(((int16_t)op->imm0 * 256) / 100);
    }
}

/** @brief Op 0x40: add a source to the volume selection list (ccRoutes[0]). */
static char __fastcall snd_VmOp40_VolSelect_59105F(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    if ((vox->flags & 0x100000) == 0 || !(uint8_t)op->imm1) {
        vox->flags |= 0x100000u;
        vox->ccRoutes[0].entryCount = 0;
    }
    snd_VmCtrlSelAddEntry_590F6D(vox->ccRoutes, op);
    return 0;
}

/** @brief Op 0x41: add a source to the pan selection list (ccRoutes[1], flag 0x200000). */
static char __fastcall snd_VmOp41_PanSelect_5910C2(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    if ((vox->flags & 0x200000) == 0 || !(uint8_t)op->imm1) {
        vox->flags |= 0x200000u;
        vox->ccRoutes[1].entryCount = 0;
    }
    snd_VmCtrlSelAddEntry_590F6D(&vox->ccRoutes[1], op);
    return 0;
}

/** @brief Op 0x42: add a source to the pitch wheel selection list (ccRoutes[3], flag 0x400000). */
static char __fastcall snd_VmOp42_PitchWheelSelect_591125(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    if ((vox->flags & 0x400000) == 0 || !(uint8_t)op->imm1) {
        vox->flags |= 0x400000u;
        vox->ccRoutes[3].entryCount = 0;
    }
    snd_VmCtrlSelAddEntry_590F6D(&vox->ccRoutes[3], op);
    return 0;
}

/** @brief Op 0x43: add a source to the mod wheel selection list (ccRoutes[5], flag 0x800000). */
static char __fastcall snd_VmOp43_ModWheelSelect_591188(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    if ((vox->flags & 0x800000) == 0 || !(uint8_t)op->imm1) {
        vox->flags |= 0x800000u;
        vox->ccRoutes[5].entryCount = 0;
    }
    snd_VmCtrlSelAddEntry_590F6D(&vox->ccRoutes[5], op);
    return 0;
}

/** @brief Op 0x44: add a source to the pedal selection list (ccRoutes[6]). */
static char __fastcall snd_VmOp44_PedalSelect_5911EB(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    if ((vox->flags & 0x2000000) == 0 || !(uint8_t)op->imm1) {
        vox->flags |= 0x2000000u;
        vox->ccRoutes[6].entryCount = 0;
    }
    snd_VmCtrlSelAddEntry_590F6D(&vox->ccRoutes[6], op);
    return 0;
}

/** @brief Op 0x45: add a source to the portamento selection list (ccRoutes[7]). */
static char __fastcall snd_VmOp45_PortamentoSelect_59124E(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    if ((vox->flags & 0x2000000) == 0 || !(uint8_t)op->imm1) {
        vox->flags |= 0x2000000u;
        vox->ccRoutes[7].entryCount = 0;
    }
    snd_VmCtrlSelAddEntry_590F6D(&vox->ccRoutes[7], op);
    return 0;
}

/** @brief Op 0x46: add a source to the reverb selection list (ccRoutes[8], flag 0x1000000). */
static char __fastcall snd_VmOp46_ReverbSelect_5912B1(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    if ((vox->flags & 0x1000000) == 0 || !(uint8_t)op->imm1) {
        vox->flags |= 0x1000000u;
        vox->ccRoutes[8].entryCount = 0;
    }
    snd_VmCtrlSelAddEntry_590F6D(&vox->ccRoutes[8], op);
    return 0;
}

void __fastcall snd_VmPortamentoEnable_591314(snd_Voice *vox) {
    if (vox->fade.portamentoMode == 1) {
        vox->portamentoElapsed = 0;
    } else {
        vox->portamentoElapsed = vox->portamentoTotal;
    }
    vox->portamentoStartPitch =
        (int)((unsigned int)(uint16_t)snd_NoteToPitchRatio_598B60(vox->lastNote, vox->rootKeyRate) << 16);
    if (vox->keygroupId != 255) {
        snd_KeygroupSetVoiceState_58BC36(vox->keygroupId, vox->keygroupVariant, 1);
    }
}

/** @brief Op 0x1B PORTAMENTO: set portamento state, mode and time. */
static char __fastcall snd_VmOp1B_Portamento_59139C(snd_Voice *vox, snd_SoundMacroOp_t *op) {
    unsigned int step;
    char portState;

    vox->fade.portamentoMode = (uint8_t)op->imm0;
    step = (unsigned int)op->imm2;
    if ((snd_vm_w1(op) >> 8) & 1) {
        snd_VmMsToFixedTime_58F8AF(&step);
    } else {
        snd_VmTicksToFixedTime_58F8C7(&step, vox);
    }
    vox->portamentoTotal = step;
    portState = (char)op->flags;
    if (portState) {
        if (portState == 1) {
            if ((vox->flags & 0x800) == 0) {
                snd_VmPortamentoEnable_591314(vox);
            }
            vox->flags = 6144; /* 0x1800 */
        }
    } else {
        vox->flags &= ~0x800u;
        vox->flags |= 0x1000u;
        if (vox->keygroupId != 255) {
            snd_KeygroupSetVoiceState_58BC36(vox->keygroupId, vox->keygroupVariant, 0);
        }
    }
    return 0;
}

void __fastcall snd_VmStep_59257C(snd_Voice *vox) {
    char stop;

    if ((vox->flags & 3) == 0) {
    dispatch_entry:
        if (vox->trapPC && (vox->flags & 0x4000000) == 0 && (vox->flags & 8) != 0) {
            vox->programPC = vox->trapPC;
            vox->programBase = vox->trapBase;
            vox->waitTimer = 0;
            vox->trapPC = NULL;
            vox->trapBase = NULL;
        }
        if (vox->waitTimer) {
            if ((vox->flags & 4) != 0 && (vox->flags & 0x4000000) == 0 && (vox->flags & 8) != 0) {
                vox->flags &= ~4u;
                vox->waitTimer = 0;
            }
            if ((vox->flags & 0x80000) != 0 && !snd_ChanIface_IsActive_598587((uint8_t)vox->vidHandle)) {
                vox->flags &= ~0x80000u;
                vox->waitTimer = 0;
            }
            if (vox->waitTimer != 0xFFFF) {
                vox->waitTimer -= snd_PortamentoStep_6E14C8;
                if (vox->waitTimer < 0) {
                    vox->waitTimer = 0;
                }
            }
        } else {
            do {
                snd_VmCurrentOp_6E18E0 = *vox->programPC++;
                switch (snd_VmCurrentOp_6E18E0.opcode & 0x7F) {
                case 0x00: stop = snd_VmOp00_End_58FA76(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x01: stop = snd_VmOp01_StopOrReturn_58FAAA(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x02: stop = snd_VmOp02_SplitKey_58FAFB(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x03: stop = snd_VmOp03_SplitVel_58FB5A(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x04: stop = snd_VmOp04_WaitTicks_58F8FC(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x05: stop = snd_VmOp05_Loop_58FD87(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x06: stop = snd_VmOp06_Call_58FCB2(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x07: stop = snd_VmOp07_WaitMs_58FA54(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x08: stop = snd_VmOp08_PlayMacro_58FE88(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x09: stop = snd_VmOp09_SendKeyOff_58FFA7(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x0A: stop = snd_VmOp0A_SplitMod_58FBB9(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x0B: stop = snd_VmOp0B_SetPanFromNote_590A57(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x0C: stop = snd_VmOp0C_SetAdsr_59089D(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x0D: stop = snd_VmOp0D_ScaleVolume_590B7C(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x0E: stop = snd_VmOp0E_PanSweep_5909A4(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x0F: stop = snd_VmOp0F_FadeVolumeToTarget_590C49(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x10: stop = snd_VmOp10_StartSample_5904ED(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x11: stop = snd_VmOp11_StopSample_590686(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x12: stop = snd_VmOp12_KeyOff_5906AB(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x13: stop = snd_VmOp13_SplitRnd_58FC3C(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x17: stop = snd_VmOp17_RandomNote_590D7E(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x18: stop = snd_VmOp18_AddNote_59039A(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x19: stop = snd_VmOp19_SetNote_590316(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x1A: stop = snd_VmOp1A_LastNote_59045B(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x1B: stop = snd_VmOp1B_Portamento_59139C(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x1C: stop = snd_VmOp1C_Vibrato_5906CC(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x1D: stop = snd_VmOp1D_PitchSweep_590913(vox, &snd_VmCurrentOp_6E18E0, 0); break;
                case 0x1E: stop = snd_VmOp1D_PitchSweep_590913(vox, &snd_VmCurrentOp_6E18E0, 1); break;
                case 0x1F: stop = snd_VmOp1F_SetPitch_590857(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x28: stop = snd_VmOp28_TrapEvent_58FD1B(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x29: stop = snd_VmOp29_UntrapEvent_58FD61(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x30: stop = snd_VmOp30_AddAgeCount_590099(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x31: stop = snd_VmOp31_SetAgeCount_5900FC(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x32: stop = snd_VmOp32_SendFlag_5901E5(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x33: stop = snd_VmOp33_PitchWheelR_590212(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x34: stop = snd_VmOp34_SetFlag40000_590F49(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x35: stop = snd_VmOp35_SetFlag20000_590F25(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x36: stop = snd_VmOp36_SetPriority_5901C5(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x37: stop = snd_VmOp37_AddPriority_590166(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x38: stop = snd_VmOp38_AgeCntSpeed_590125(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x40: stop = snd_VmOp40_VolSelect_59105F(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x41: stop = snd_VmOp41_PanSelect_5910C2(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x42: stop = snd_VmOp42_PitchWheelSelect_591125(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x43: stop = snd_VmOp43_ModWheelSelect_591188(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x44: stop = snd_VmOp44_PedalSelect_5911EB(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x45: stop = snd_VmOp45_PortamentoSelect_59124E(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x46: stop = snd_VmOp46_ReverbSelect_5912B1(vox, &snd_VmCurrentOp_6E18E0); break;
                case 0x50: stop = snd_VmOp50_SetupLfo_5907D7(vox, &snd_VmCurrentOp_6E18E0); break;
                default: stop = 0; break;
                }
            } while (!stop);
        }
        return;
    }

    if (vox->flags & 1) {
        vox->flags &= ~1u;
        snd_ChanIface_ReleaseTail_5985F3((uint8_t)vox->vidHandle);
    }
    vox->waitTimer -= snd_PortamentoStep_6E14C8;
    if (vox->waitTimer <= 0) {
        vox->waitTimer = 0;
        if (vox->flags & 0x40) {
            vox->priority = 0;
            vox->programBase = NULL;
            vox->flags = 0;
            return;
        }
        snd_VoiceInitCcRouting_58C191(vox);
        vox->pan = (int)((unsigned int)vox->startPan << 16);
        vox->volume = (unsigned int)vox->velocity << 16;
        vox->startVolume = vox->volume;
        vox->keygroupId = vox->midiChan;
        vox->keygroupVariant = vox->midiVariant;
        vox->voiceCcOverrideIdx = vox->pendingCcOverrideIdx;
        if ((uint8_t)snd_KeygroupGetLastNote_58BBEB(vox->keygroupId, vox->keygroupVariant) == 0xFF) {
            vox->lastNote = (uint8_t)vox->keyOnNote;
        } else {
            vox->lastNote = (uint8_t)snd_KeygroupGetLastNote_58BBEB(vox->keygroupId, vox->keygroupVariant);
        }
        snd_KeygroupSetLastNote_58BB97(vox->keygroupId, vox->keygroupVariant, (uint8_t)vox->keyOnNote);
        vox->volumeGroup = vox->pendingVolumeGroup;
        vox->portamentoElapsed = 0;
        vox->portamentoTotal = 500;
        vox->fade.portamentoMode = 0;
        vox->pitchWheelRange[0] = 2;
        vox->pitchWheelRange[1] = 2;
        vox->loopCountdown = 0;
        vox->pitchSweepTimes[0] = 0;
        vox->pitchSweepTimes[1] = 0;
        vox->pitchSweep[0] = 0;
        vox->pitchSweep[1] = 0;
        vox->lfo0.period = 0;
        vox->lfo0.output = 0;
        vox->lfo1.period = 0;
        vox->lfo1.output = 0;
        vox->trapBase = NULL;
        vox->trapPC = NULL;
        vox->rootKeyRate = 0x4000AC44u; /* root key 0x40, 0xAC44 = 44100 Hz */
        vox->fade.cachedPitchWheel = 0x2000;
        vox->outputVolume = 0;
        vox->flags &= 8u;
        goto dispatch_entry;
    }
}
