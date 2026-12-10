/**
 * @file swe_sound.c
 * @brief Sound-slot builtins (the FCode sou_* family) over the snd song-page
 *        key-on / key-off API.
 *
 * Each wrapper validates the requested slot against swe_SoundSlots_6A62C0
 * (owned by game.lib's shared-state header), then routes playback through the
 * mixer-locked snd song-page API. The hardware-volume and stop-all entries
 * are empty bodies in the binary.
 *
 * Original source file: unconfirmed (sound-slot CU at 0x503320, no assert string).
 */

#include <stdint.h>

#include "game/m12_5c_state.h"  /* struct swe_sound_slot, swe_SoundSlots_6A62C0, prototypes */
#include "snd/snd_songpage.h"   /* snd_KeyOnPageLocked_58EE59, snd_BroadcastKeyOffLocked_58F878 */

int __cdecl swe_SoundStop_503469(int voiceHandle) {
    if (voiceHandle > -1) {
        snd_BroadcastKeyOffLocked_58F878((unsigned int)voiceHandle);
    }
    return 0;
}

int __cdecl swe_SoundStopAll_50347E(void) {
    return 0;
}

int __cdecl swe_SoundSetHVol_503485(void) {
    return 0;
}

int __cdecl swe_SoundGetHVol_50348C(void) {
    return 0;
}

int __cdecl swe_SoundStart_503493(int slotIndex, int keygroupId, int keygroupVariant) {
    if ((unsigned int)slotIndex >= 0x100) {
        return -105;
    }
    if (!swe_SoundSlots_6A62C0[slotIndex].state) {
        return -1;
    }
    if (swe_SoundSlots_6A62C0[slotIndex].soundPageId == -1) {
        return -1;
    }
    return snd_KeyOnPageLocked_58EE59((int16_t)swe_SoundSlots_6A62C0[slotIndex].soundPageId,
                                      (char)keygroupId, (uint8_t)keygroupVariant);
}

int __cdecl swe_SoundSetVol_5034E9(int slotIndex) {
    if ((unsigned int)slotIndex >= 0x100) {
        return -105;
    }
    if (swe_SoundSlots_6A62C0[slotIndex].state) {
        return 0;
    }
    return -1;
}

int __cdecl swe_SoundGetVol_503518(int slotIndex) {
    if ((unsigned int)slotIndex >= 0x100) {
        return -105;
    }
    if (swe_SoundSlots_6A62C0[slotIndex].state) {
        return 0;
    }
    return -1;
}

int __cdecl swe_PlaySound_503547(int slotIndex, int keygroupId, int keygroupVariant) {
    if ((unsigned int)slotIndex >= 0x100) {
        return -105;
    }
    if (!swe_SoundSlots_6A62C0[slotIndex].state) {
        return -1;
    }
    if ((unsigned int)keygroupId >= 0x80 && keygroupId != 255) {
        keygroupId = (int)(((unsigned int)keygroupId & 0xFFFFFF00u) | 0xFFu);
    }
    if ((unsigned int)keygroupVariant >= 0x80 && keygroupVariant != 255) {
        keygroupVariant = (int)(((unsigned int)keygroupVariant & 0xFFFFFF00u) | 0xFFu);
    }
    if (swe_SoundSlots_6A62C0[slotIndex].soundPageId != -1) {
        snd_KeyOnPageLocked_58EE59((int16_t)swe_SoundSlots_6A62C0[slotIndex].soundPageId,
                                   (char)keygroupId, (uint8_t)keygroupVariant);
    }
    return 0;
}
