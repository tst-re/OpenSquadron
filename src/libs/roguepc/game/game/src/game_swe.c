/**
 * @file game_swe.c
 * @brief SWE builtin back-ends compiled into game.lib: ctl_KeyboardRead, the
 *        256-entry sound-slot table (sou_SoundLoad / sou_SoundLoadAllSounds
 *        and the three unreferenced slot helpers), wor_CursorFree,
 *        wor_FontFree and the font-list loader.
 *
 * Original source files: Fett\source\Gui.c (fonts, cursor), the sound-slot
 * compilation unit at 0x503320, game.c (ctl_KeyboardRead).
 */

#include <stdio.h>      /* sprintf */

#include "game/builtins.h"
#include "game/m12_5c_state.h"
#include "game/state.h"
#include "swe/swe_editor.h"   /* swe_Font* slots */
#include "insane/services.h"

#include "game/menu_app.h"       /* own Gui.c prototypes */
#include "internal/game_helper_decls.h"

/* ------------------------------------------------------------------ */
/*  swe_KeyboardRead -- read game_State.keyCode.                       */
/* ------------------------------------------------------------------ */

int __cdecl swe_KeyboardRead_4EC10E(void) {
    return game_State_658DF0.keyCode;
}

/* ------------------------------------------------------------------ */
/*  Sound-slot table.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl swe_ResetSoundSlots_503320(void) {
    int i;

    for (i = 0; i < 256; ++i) {
        swe_SoundSlots_6A62C0[i].state = 0;
        swe_SoundSlots_6A62C0[i].soundPageId = -1;
    }
    return 0;
}

int __cdecl swe_RegisterSoundSlot_503407(int slotIndex, int soundPageId) {
    if ((unsigned int)slotIndex >= 0x100) {
        return -105;
    }
    swe_ClearSoundSlot_503456(slotIndex);
    swe_SoundSlots_6A62C0[slotIndex].soundPageId = soundPageId;
    swe_SoundSlots_6A62C0[slotIndex].state = 1;
    return 0;
}

void __cdecl swe_ClearSoundSlot_503456(int slotIndex) {
    swe_SoundSlots_6A62C0[slotIndex].state = 0;
}

int __cdecl swe_RegisterAllSoundSlots_5035D2(void) {
    int result;
    int slotIndex;

    result = 0;
    for (slotIndex = 1; slotIndex < 148; ++slotIndex) {
        swe_RegisterSoundSlot_503407(slotIndex, slotIndex);
        result = slotIndex + 1;
    }
    return result;
}

void __cdecl swe_ClearAllSoundSlots_503363(void) {
    int slotIndex;

    for (slotIndex = 0; slotIndex < 256; ++slotIndex) {
        swe_ClearSoundSlot_503456(slotIndex);
    }
}

void __cdecl swe_ClearAllSoundSlots_503394(void) {
    int slotIndex;

    for (slotIndex = 0; slotIndex < 256; ++slotIndex) {
        swe_ClearSoundSlot_503456(slotIndex);
    }
}

int __cdecl swe_SetSoundSlotState2_5033C5(int slotIndex) {
    if ((unsigned int)slotIndex >= 0x100) {
        return -105;
    }
    swe_ClearSoundSlot_503456(slotIndex);
    swe_SoundSlots_6A62C0[slotIndex].state = 2;
    return 0;
}

/* ------------------------------------------------------------------ */
/*  swe_CursorLoad / swe_UnloadCursorAnim.                             */
/* ------------------------------------------------------------------ */

/* swe_CursorLoad_5070CC (wor_CursorLoad) is defined in swe.lib (swe_editor_dialogs.c). */

int swe_UnloadCursorAnim_507136(void) {
    game_AnimOption_6AE69C = 0;
    if (game_AnimResHandle_6AE694) {
        insane_AnimRes_708664->Close((void **)&game_AnimResHandle_6AE694);
    }
    if (game_CursorBitmap_6AE690) {
        insane_Bitmap_70860C->Free_50DAE8(&game_CursorBitmap_6AE690);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  swe_FontLoad / swe_FontFree.                                       */
/* ------------------------------------------------------------------ */

/* swe_FontLoad_5072BD (wor_FontLoad) is defined in swe.lib (swe_editor_dialogs.c). */

int __cdecl swe_FontFree_507372(int clearAll) {
    int v2;
    int i;

    if (!swe_FontCount_6AE6A0) {
        return -1;
    }
    if (clearAll) {
        swe_FontCount_6AE6A0 = 0;
    } else {
        --swe_FontCount_6AE6A0;
    }
    insane_Text_70862C->ClearFontList_553618(0);
    if (!swe_FontCount_6AE6A0) {
        return 0;
    }
    for (i = 0; i < swe_FontCount_6AE6A0; ++i) {
        sprintf(swe_FontFullPaths_6AF9A0[i], "%s%s",
                swe_FontPaths_6AEF50[i], swe_FontNames_6AF720[i]);
    }
    v2 = insane_Text_70862C->LoadFontList_55351D(
            0,
            swe_FontCount_6AE6A0,
            swe_FontFullPaths_6AF9A0[0],
            swe_FontFullPaths_6AF9A0[1],
            swe_FontFullPaths_6AF9A0[2],
            swe_FontFullPaths_6AF9A0[3],
            swe_FontFullPaths_6AF9A0[4],
            swe_FontFullPaths_6AF9A0[5],
            swe_FontFullPaths_6AF9A0[6],
            swe_FontFullPaths_6AF9A0[7],
            swe_FontFullPaths_6AF9A0[8]);  /* 9 path pointers for up to 10 fonts */
    if (swe_EditorToolbar_6AE734) {
        insane_Gui_708640->InvalidateRect_566EE7(swe_EditorToolbar_6AE734, 0, 0);
        insane_Gui_708640->RepaintRect_567119(swe_EditorToolbar_6AE734, 0, 0);
    }
    return v2;
}

int __cdecl swe_LoadFonts_5080B6(const char *basePath, const char *fileName)
{
    int v3;

    if (swe_FontCount_6AE6A0 >= 10)
        return -1;
    sprintf(swe_FontFullPaths_6AF9A0[swe_FontCount_6AE6A0], "%s%s", basePath, fileName);
    ++swe_FontCount_6AE6A0;
    insane_Text_70862C->ClearFontList_553618(0);
    v3 = insane_Text_70862C->LoadFontList_55351D(
            0,
            swe_FontCount_6AE6A0,
            swe_FontFullPaths_6AF9A0[0],
            swe_FontFullPaths_6AF9A0[1],
            swe_FontFullPaths_6AF9A0[2],
            swe_FontFullPaths_6AF9A0[3],
            swe_FontFullPaths_6AF9A0[4],
            swe_FontFullPaths_6AF9A0[5],
            swe_FontFullPaths_6AF9A0[6],
            swe_FontFullPaths_6AF9A0[7],
            swe_FontFullPaths_6AF9A0[8]);  /* 9 path pointers for up to 10 fonts */
    if (swe_EditorToolbar_6AE734) {
        insane_Gui_708640->InvalidateRect_566EE7(swe_EditorToolbar_6AE734, 0, 0);
        insane_Gui_708640->RepaintRect_567119(swe_EditorToolbar_6AE734, 0, 0);
    }
    return v3;
}
