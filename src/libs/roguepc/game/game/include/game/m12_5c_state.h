#pragma once

/**
 * @file m12_5c_state.h
 * @brief M12.5c -- struct typedefs + cross-namespace global declarations
 *        for the swe / sobj / database / app namespaces touched by the
 *        M12.5c builtin wrappers.
 *
 * The owning sub-libs (swe.lib / sobj.lib / database.lib / app.lib)
 * don't exist in the port yet; until they land, the typedefs +
 * globals live here so M12.5c handler bodies can compile + access
 * them. When the publishers come up (M12.5c+ / M13 / M16+) the
 * relevant declarations migrate to their natural lib's public
 * header.
 *
 * Original source files: swe.c, sobj.c, database.c, app.c, gui.c,
 *                        rogueKeyboard.c (input_ScanCodeTable).
 */

#include <stddef.h>              /* offsetof */
#include <windows.h>             /* HINSTANCE / LPSTR / HWND */

#include "insane/bitmap.h"       /* struct insane_bitmap, struct rect_xywh */
#include "list/list.h"    /* struct list_head */
#include "database/database.h"   /* struct database_handle + database_* globals */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  GUI types                                                          */
/* ------------------------------------------------------------------ */

/* gui_file_filter and gui_window are defined in gui/gui.h; this header only
 * needs the pointer / extern declarations. */
struct gui_file_filter;
struct gui_window;

/* ------------------------------------------------------------------ */
/*  SOBJ types                                                         */
/* ------------------------------------------------------------------ */

/* sobj_point, scrobject_vtable, sobj_instance_base and sobj_instance are
 * owned by swe.lib ("swe/sobj.h"). This header only needs the pointer type;
 * it is also included by test projects without the swe include path. */
struct sobj_instance;

/* ------------------------------------------------------------------ */
/*  SWE types                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief One entry of the 256-slot sound table behind the FCode sou_* builtins.
 *
 * Original: swe_sound_slot (typelib).
 */
struct swe_sound_slot {
    int state;       /**< +0x00 -- 0 = free, 1 = registered (sou_SoundLoad), 2 = set by the unused 0x5033C5 */
    int soundPageId; /**< +0x04 -- snd page id keyed on by SoundStart / PlaySound (-1 = none) */
};
_Static_assert(sizeof(struct swe_sound_slot) == 8, "swe_sound_slot must be 8 bytes");
_Static_assert(offsetof(struct swe_sound_slot, state) == 0x00, "swe_sound_slot.state @ 0x00");
_Static_assert(offsetof(struct swe_sound_slot, soundPageId) == 0x04, "swe_sound_slot.soundPageId @ 0x04");

/* DATABASE types (struct database_handle + database_Handles_6A6AC8 /
 * database_FieldBuffer_6ABA08) now live in database.lib --
 * "database/database.h" (included above). */

/* ------------------------------------------------------------------ */
/*  APP types                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Forward placeholder for the system-info struct embedded in
 *        @c app_instance. Full field layout lives in boot/app_state.h;
 *        here only the size matters so the following @c app_instance
 *        fields land at the correct byte. The decompiler's @c app_system_info is
 *        32 B (7 ints + platformType/processorType chars + u16
 *        processorFreq), so @c isActive is at +0x30.
 */
struct app_system_info {
    char _opaque[32];
};
_Static_assert(sizeof(struct app_system_info) == 32, "app_system_info must be 32 bytes");

/**
 * @brief 64-byte process-wide app state.
 *
 * Original: app_instance (typelib; instance @c app_Instance_796620).
 */
/* Packed, exactly as boot/app_state.h declares it: systemInfo is 32 B, so
 * the trailing three flag bytes sit at +0x30..+0x32 and sizeof is 51. Left
 * unpacked this mirror was 52 B and the shared global had two layouts. */
#pragma pack(push, 1)
struct app_instance {
    HINSTANCE              instance;            /* +0x00 */
    LPSTR                  commandLine;         /* +0x04 */
    HWND                   handle;              /* +0x08 */
    unsigned short         debugWindow;         /* +0x0C */
    unsigned char          _pad0E[2];           /* +0x0E */
    struct app_system_info systemInfo;          /* +0x10 (32 B) */
    unsigned char          isActive;            /* +0x30 */
    char                   debugWindowEnabled;  /* +0x31 */
    unsigned char          logEnabled;          /* +0x32 */
};
_Static_assert(sizeof(struct app_instance) == 51, "app_instance must be 51 bytes");
#pragma pack(pop)

/* ------------------------------------------------------------------ */
/*  Input types                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Element of the scancode-to-name lookup table consumed by
 *        @ref rogueKeyboard_ScanToString_4E933B.
 *
 * Original: input_scancode_entry (typelib).
 */
struct input_scancode_entry {
    int   scanCode;
    char *name;
};
_Static_assert(sizeof(struct input_scancode_entry) == 8, "input_scancode_entry must be 8 bytes");

/* ------------------------------------------------------------------ */
/*  Globals (M12.5c)                                                   */
/* ------------------------------------------------------------------ */

/* SWE sound-slot table (the font-slot arrays are declared in swe/swe_editor.h). */
extern struct swe_sound_slot swe_SoundSlots_6A62C0[256];

/* SWE sound-slot functions (the FCode sou_* builtins). ResetSoundSlots /
 * RegisterSoundSlot / RegisterAllSoundSlots live in game_swe.c, ClearSoundSlot
 * in game_helper_stubs.c, the rest in swe.lib (swe_sound.c). */

/**
 * @brief Resets all 256 slots (state 0, soundPageId -1).
 */
int  __cdecl swe_ResetSoundSlots_503320(void);
/**
 * @brief @c sou_SoundLoad(slotIndex, soundPageId) builtin -- binds a slot to a sound page id (state =
 *        1).
 * @param slotIndex Slot 0..255 (unsigned compare).
 * @param soundPageId Sound page id passed later to snd_KeyOnPageLocked_58EE59.
 * @return 0, or -105 when @p slotIndex is out of range.
 * @details Clears the slot (swe_ClearSoundSlot_503456), stores @p soundPageId and sets state = 1.
 */
int  __cdecl swe_RegisterSoundSlot_503407(int slotIndex, int soundPageId);
/**
 * @brief Sets swe_SoundSlots_6A62C0[slotIndex].state = 0 (no range check; soundPageId is kept).
 * @param slotIndex Slot index (unchecked).
 */
void __cdecl swe_ClearSoundSlot_503456(int slotIndex);
/**
 * @brief FCode builtin sou_SoundStop: key-off of a playing voice when @p voiceHandle > -1.
 * @param voiceHandle Voice handle returned by sou_SoundStart; -1 or less is ignored.
 * @return 0.
 */
int  __cdecl swe_SoundStop_503469(int voiceHandle);
/**
 * @brief sou_SoundStopAll: does nothing.
 */
int  __cdecl swe_SoundStopAll_50347E(void);
/**
 * @brief sou_SoundSetHVol: does nothing.
 */
int  __cdecl swe_SoundSetHVol_503485(void);
/**
 * @brief sou_SoundGetHVol: does nothing.
 */
int  __cdecl swe_SoundGetHVol_50348C(void);
/**
 * @brief FCode builtin sou_SoundStart: plays the sound page bound to a slot.
 * @param slotIndex Slot 0..255 (unsigned compare).
 * @param keygroupId Key group (low byte).
 * @param keygroupVariant Key group variant (low byte; 0x40 in most scripts).
 * @return Voice handle, -1 when the slot is free or has no page, -105 when @p slotIndex is out of
 *         range.
 * @details snd_KeyOnPageLocked_58EE59(slot.soundPageId, keygroupId, keygroupVariant) when the slot is
 *          registered and soundPageId != -1. The callee is __fastcall; only the low bytes of the two
 *          keygroup values are used.
 */
int  __cdecl swe_SoundStart_503493(int slotIndex, int keygroupId, int keygroupVariant);
/**
 * @brief FCode builtin sou_SoundSetVol: only validates the slot (no volume is changed).
 * @param slotIndex Slot 0..255 (unsigned compare).
 * @return 0 when registered, -1 when free, -105 when out of range.
 */
int  __cdecl swe_SoundSetVol_5034E9(int slotIndex);
/**
 * @brief FCode builtin sou_SoundGetVol: only validates the slot (no volume is returned).
 * @param slotIndex Slot 0..255 (unsigned compare).
 * @return 0 when registered, -1 when free, -105 when out of range.
 */
int  __cdecl swe_SoundGetVol_503518(int slotIndex);
/**
 * @brief Plays the sound page of a slot with clamped key-group values (runtime object sounds,
 *        sobj_EditorInput_4EDE73).
 * @param slotIndex Slot 0..255 (unsigned compare).
 * @param keygroupId Key group, clamped as above.
 * @param keygroupVariant Key group variant, clamped as above.
 * @return 0, -1 when the slot is free, -105 when out of range.
 * @details keygroupId and keygroupVariant outside 0..0x7F become 0xFF in the low byte (0xFF itself is
 *          kept); then snd_KeyOnPageLocked_58EE59(slot.soundPageId, low bytes) when soundPageId != -1.
 *
 */
int  __cdecl swe_PlaySound_503547(int slotIndex, int keygroupId, int keygroupVariant);
/**
 * @brief sou_SoundLoadAllSounds: registers slots 1..147 to themselves.
 */
int  __cdecl swe_RegisterAllSoundSlots_5035D2(void);
/**
 * @brief Clears slots 0..255 (state 0, soundPageId kept); no caller.
 */
void __cdecl swe_ClearAllSoundSlots_503363(void);
/**
 * @brief Byte-identical copy of swe_ClearAllSoundSlots_503363; no caller.
 */
void __cdecl swe_ClearAllSoundSlots_503394(void);
/**
 * @brief Clears a sound slot and sets its state to 2 (soundPageId kept).
 * @param slotIndex Slot 0..255 (unsigned compare).
 * @return 0, or -105 when @p slotIndex is out of range.
 */
int  __cdecl swe_SetSoundSlotState2_5033C5(int slotIndex);
extern struct gui_window *swe_EditorToolbar_6AE734;
/* swe_FontFileFilter_619F28 / swe_CursorFileFilter_619ED0: swe/swe_editor.h. */

/* The database-cursor scratch buffers and the CSV file filter now live in
 * database.c -- "database/database.h" (included above). */

/* Cursor anim + page state (cross-namespace -- swe.c reads from game globals). */
extern int                    game_AnimResHandle_6AE694;   /**< handle into insane_AnimRes */
extern struct insane_bitmap  *game_CursorBitmap_6AE690;    /**< current cursor bitmap */
extern int                    game_CursorFrame_6AE698;     /**< frame shown by swe_SetCursorFrame_507178 */
extern int                    game_AnimOption_6AE69C;
extern char                   game_CursorAnimBasePath_6AEE48[200];
extern char                   game_CursorAnimFileName_6AEF10[64];

/* SOBJ globals -- sentinel-list head, current/hilite instances, input-pass flag. */
extern struct list_head sobj_list_7085F0;
extern char                   sobj_LastSearchName_659680[100];
extern struct sobj_instance  *sobj_CurrentInstance_65998C;
extern struct sobj_instance  *sobj_HiliteInstance_659990;
extern int                    sobj_VerboseLogging_659998;
extern int                    sobj_InputStateValid_65999C;

/* DATABASE globals (database_Handles_6A6AC8 + database_FieldBuffer_6ABA08)
 * now live in database.lib -- "database/database.h" (included above). */

/* APP globals. */
extern struct app_instance app_Instance_796620;

/* INPUT globals -- scancode catalog. Sentinel terminator: scanCode == -1. */
extern struct input_scancode_entry input_ScanCodeTable_609ED8[];

/* String-literal globals consumed by M12.5c bodies. The binary stores
 * these as writable @c .data char[]; same convention as M12.5b. */
extern char F02_LOAD_CURSOR_61A24C[];
extern char F02_LOAD_FONT_61A260[];
extern char OBJECT_C_60E4A0[];
extern char OBJECT_C_60E510[];
extern char FOUND_OBJECT_60E800[];
/* The database.c-owned string constants (DATABASE_C_* / RB_* / WB_* /
 * WT_* / CSI_EXTENSION_* / LD_* / D_LD_D_D_* / PROCESSING_RECORDS_* /
 * CANCEL_* / RECORD_*) now live in database.lib. */

#ifdef __cplusplus
}
#endif
