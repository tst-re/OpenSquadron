/**
 * @file game_module_table.c
 * @brief The LecShare boot tables of the application object file:
 *        lec_ModuleInitTable_60D450 (52 module registrars + terminator),
 *        game_LecShareInterfaces_60D320 (24 interface slots + terminator),
 *        game_ModuleFlags_658830 (device variant selector) and the LecShare
 *        instance lec_ShareInstance_708614.
 *
 * The init-table param column holds pointers to the FILIO / ANIMRES
 * chain-to config strings (e.g. "FILIO=insane_bundle") so each module's
 * Startup can GetService the correct lower-layer variant -- the bytes the
 * binary stores at 0x60D450 (param column = &string).
 *
 * Original source file: unknown (application object file, no assert string).
 */

#include <stdlib.h>      /* malloc / free */
#include <string.h>      /* strcat */

#include "game/module_table.h"
#include "game/builtins.h"          /* script_builtin_const (layout only; no snd pull) */

#include "lecshare/lifecycle.h"     /* lec_Initialize / lec_Startup */
#include "lecshare/subscribe.h"     /* lec_BatchSubscribe / lec_Share */
#include "lecshare/log.h"           /* lec_LogMessage_550950 */

#include "insane/services.h"        /* the insane_* slot globals (incl. insane_VirtHerc_708618) */
#include "insane/stdfile.h"          /* insane_File_708644 slot */
#include "modfilio/modfilio.h"

/* ------------------------------------------------------------------ */
/*  Module Init registrars (52).                                       */
/*                                                                     */
/*  The table-element signature is (lec_share*, int); the real         */
/*  registrars are (lec_share*, void*). Both are 4-byte cdecl args --  */
/*  the initialiser casts each function pointer to the table type,     */
/*  mirroring the binary's verbatim address column.                    */
/* ------------------------------------------------------------------ */

typedef int (__cdecl *lec_init_fn)(struct lec_share *, int);

extern int __cdecl memory_InitMemoryModule_5501C0(struct lec_share *, void *);
extern int __cdecl bitmap_InitBitmapModule_50D1D0(struct lec_share *, void *);
extern int __cdecl timer_InitTimerModule_5528D0(struct lec_share *, void *);
extern int __cdecl registry_InitRegistryModule_552420(struct lec_share *, void *);
extern int __cdecl rogueVideo_InitVideoModule_4E7640(struct lec_share *, void *);
extern int __cdecl rogueMemory_InitMemoryModule_4EA020(struct lec_share *, void *);
extern int __cdecl rogueMouse_InitMouseModule_4E93B0(struct lec_share *, void *);
extern int __cdecl rogueKeyboard_InitKeyboardModule_4E8920(struct lec_share *, void *);
extern int __cdecl rogueJoystick_InitJoystickModule_4E8350(struct lec_share *, void *);
extern int __cdecl directory_InitDirectoryModule_520B50(struct lec_share *, void *);
extern int __cdecl stdio_InitStdioModule_520A20(struct lec_share *, void *);
extern int __cdecl cache_InitCacheModule_51FBE0(struct lec_share *, void *);
extern int __cdecl bundle_InitBundleModule_51E6D8(struct lec_share *, void *);
extern int __cdecl zfilio_InitZFilioModule_51E020(struct lec_share *, void *);
extern int __cdecl streamer_InitStreamerModule_51D5F0(struct lec_share *, void *);
extern int __cdecl stdfile_InitStdfileModule_51D2A0(struct lec_share *, void *);
extern int __cdecl text_InitTextModule_5532F0(struct lec_share *, void *);
extern int __cdecl imagebank_InitImagebankModule_5515D0(struct lec_share *, void *);
extern int __cdecl readauto_Init_53C9A0(struct lec_share *, void *);
extern int __cdecl readilbm_Init_53BB00(struct lec_share *, void *);
extern int __cdecl readflic_Init_53A570(struct lec_share *, void *);
extern int __cdecl readpcx_Init_539D80(struct lec_share *, void *);
extern int __cdecl readgif_Init_5392F0(struct lec_share *, void *);
extern int __cdecl readbm_Init_5381F0(struct lec_share *, void *);
extern int __cdecl readtga_Init_5374B0(struct lec_share *, void *);
extern int __cdecl readjpeg_Init_536D90(struct lec_share *, void *);
extern int __cdecl writeauto_Init_536830(struct lec_share *, void *);
extern int __cdecl writetga_Init_536070(struct lec_share *, void *);
extern int __cdecl resource_InitResourceModule_5513A0(struct lec_share *, void *);
extern int __cdecl pageres_InitPageresModule_50AB10(struct lec_share *, void *);
extern int __cdecl gui_Init_556710(struct lec_share *, void *);
extern int __cdecl animplay_InitAnimplayModule_509C60(struct lec_share *, void *);
extern int __cdecl animframe_InitAnimFrameModule_508D40(struct lec_share *, void *);
extern int __cdecl blocky16_Init_52C5A0(struct lec_share *, void *);
extern int __cdecl symtable_InitClamiSymtableModule_511800(struct lec_share *, void *);
extern int __cdecl script_InitClamiScriptModule_50DB50(struct lec_share *, void *);
extern int __cdecl virtherc_InitVirthercModule_5B87D0(struct lec_share *, void *);
extern int __cdecl game_Init_4DC980(struct lec_share *, void *);
extern int __cdecl polyglot_InitPolyglotModule_550D40(struct lec_share *, void *);
extern int __cdecl dirtyrect_Init_502EE0(struct lec_share *, void *);
extern int __cdecl sgfx_Init_4FF1F0(struct lec_share *, void *);
extern int __cdecl stxt_Init_4FC5E0(struct lec_share *, void *);
extern int __cdecl sfld_Init_4FBFD0(struct lec_share *, void *);
extern int __cdecl sarr_Init_4FAE40(struct lec_share *, void *);
extern int __cdecl srad_Init_4F9BB0(struct lec_share *, void *);
extern int __cdecl smapn_Init_4F5BB0(struct lec_share *, void *);
extern int __cdecl sscr_Init_4F3AC0(struct lec_share *, void *);
extern int __cdecl sanim_Init_4F2C20(struct lec_share *, void *);
extern int __cdecl sobj_Init_4EC790(struct lec_share *, void *);
extern int __cdecl sdbg_Init_4F26B0(struct lec_share *, void *);
extern int __cdecl slnk_Init_4F1370(struct lec_share *, void *);

/* ------------------------------------------------------------------ */
/*  Module-init param strings (FILIO / ANIMRES chain-to config).       */
/*  Verbatim from 0x60D764.. in the data segment. Each is the @c param */
/*  for the module whose Startup resolves a lower-layer service.       */
/* ------------------------------------------------------------------ */

static char FILIO_INSANE_BUNDLE_60D764[]   = "FILIO=insane_bundle";   /* directory */
static char FILIO_INSANE_STDIO_60D78C[]    = "FILIO=insane_stdio";    /* bundle */
static char FILIO_INSANE_ZFILIO_60D7B4[]   = "FILIO=insane_zfilio";   /* streamer */
static char FILIO_INSANE_CACHE_60D7C8[]    = "FILIO=insane_cache";    /* stdfile */
static char ANIMRES_EQ_SWE_LINK_TEXT_60D7DC[] = "ANIMRES=swe_link_text"; /* text */

/* Port change: files of mods come before those of the bundles. The original gives cache and zfilio the bundle layer as
 * their next one; now it is the layer for mods, and that one has the bundle layer. */
static char game_NextOfModfilio[] = "FILIO=insane_bundle";
static char game_NextOfCache[] = "FILIO=modfilio";
static char game_NextOfZfilio[] = "FILIO=modfilio";

/* ------------------------------------------------------------------ */
/*  lec_ModuleInitTable_60D450 -- 52 registrars + NULL terminator.     */
/* ------------------------------------------------------------------ */

/* The columns of the table stay. */
/* clang-format off */
struct lec_module_def lec_ModuleInitTable_60D450[53] = {
    { (lec_init_fn)&memory_InitMemoryModule_5501C0,            0 },
    { (lec_init_fn)&bitmap_InitBitmapModule_50D1D0,           0 },
    { (lec_init_fn)&timer_InitTimerModule_5528D0,             0 },
    { (lec_init_fn)&registry_InitRegistryModule_552420,       0 },
    { (lec_init_fn)&rogueVideo_InitVideoModule_4E7640,        0 },
    { (lec_init_fn)&rogueMemory_InitMemoryModule_4EA020,      0 },
    { (lec_init_fn)&rogueMouse_InitMouseModule_4E93B0,        0 },
    { (lec_init_fn)&rogueKeyboard_InitKeyboardModule_4E8920,  0 },
    { (lec_init_fn)&rogueJoystick_InitJoystickModule_4E8350,  0 },
    { (lec_init_fn)&directory_InitDirectoryModule_520B50,     (int)(intptr_t)FILIO_INSANE_BUNDLE_60D764 },
    { (lec_init_fn)&stdio_InitStdioModule_520A20,             0 },
    /* Port change: not in the original. The modules stop from the last row to the first, and the cache closes its files
     * when it stops, so this row comes before that of the cache. */
    { (lec_init_fn)&modfilio_Init,                            (int)(intptr_t)game_NextOfModfilio },
    { (lec_init_fn)&cache_InitCacheModule_51FBE0,             (int)(intptr_t)game_NextOfCache },
    { (lec_init_fn)&bundle_InitBundleModule_51E6D8,           (int)(intptr_t)FILIO_INSANE_STDIO_60D78C },
    { (lec_init_fn)&zfilio_InitZFilioModule_51E020,           (int)(intptr_t)game_NextOfZfilio },
    { (lec_init_fn)&streamer_InitStreamerModule_51D5F0,       (int)(intptr_t)FILIO_INSANE_ZFILIO_60D7B4 },
    { (lec_init_fn)&stdfile_InitStdfileModule_51D2A0,         (int)(intptr_t)FILIO_INSANE_CACHE_60D7C8 },
    { (lec_init_fn)&text_InitTextModule_5532F0,               (int)(intptr_t)ANIMRES_EQ_SWE_LINK_TEXT_60D7DC },
    { (lec_init_fn)&imagebank_InitImagebankModule_5515D0,     0 },
    { (lec_init_fn)&readauto_Init_53C9A0,                     0 },
    { (lec_init_fn)&readilbm_Init_53BB00,                     0 },
    { (lec_init_fn)&readflic_Init_53A570,                     0 },
    { (lec_init_fn)&readpcx_Init_539D80,                      0 },
    { (lec_init_fn)&readgif_Init_5392F0,                      0 },
    { (lec_init_fn)&readbm_Init_5381F0,                       0 },
    { (lec_init_fn)&readtga_Init_5374B0,                      0 },
    { (lec_init_fn)&readjpeg_Init_536D90,                     0 },
    { (lec_init_fn)&writeauto_Init_536830,                    0 },
    { (lec_init_fn)&writetga_Init_536070,                     0 },
    { (lec_init_fn)&resource_InitResourceModule_5513A0,       0 },
    { (lec_init_fn)&pageres_InitPageresModule_50AB10,          0 },
    { (lec_init_fn)&gui_Init_556710,                          0 },
    { (lec_init_fn)&animplay_InitAnimplayModule_509C60,       0 },
    { (lec_init_fn)&animframe_InitAnimFrameModule_508D40,     0 },
    { (lec_init_fn)&blocky16_Init_52C5A0,                     0 },
    { (lec_init_fn)&symtable_InitClamiSymtableModule_511800,  0 },
    { (lec_init_fn)&script_InitClamiScriptModule_50DB50,      0 },
    { (lec_init_fn)&virtherc_InitVirthercModule_5B87D0,       0 },
    { (lec_init_fn)&game_Init_4DC980,                         0 },
    { (lec_init_fn)&polyglot_InitPolyglotModule_550D40,       0 },
    { (lec_init_fn)&dirtyrect_Init_502EE0,                0 },
    { (lec_init_fn)&sgfx_Init_4FF1F0,                         0 },
    { (lec_init_fn)&stxt_Init_4FC5E0,                         0 },
    { (lec_init_fn)&sfld_Init_4FBFD0,                         0 },
    { (lec_init_fn)&sarr_Init_4FAE40,                         0 },
    { (lec_init_fn)&srad_Init_4F9BB0,                         0 },
    { (lec_init_fn)&smapn_Init_4F5BB0,                        0 },
    { (lec_init_fn)&sscr_Init_4F3AC0,                         0 },
    { (lec_init_fn)&sanim_Init_4F2C20,                        0 },
    { (lec_init_fn)&sobj_Init_4EC790,                         0 },
    { (lec_init_fn)&sdbg_Init_4F26B0,                         0 },
    { (lec_init_fn)&slnk_Init_4F1370,                         0 },
    { NULL,                                                   0 }
};
/* clang-format on */

/* ------------------------------------------------------------------ */
/*  game_LecShareInterfaces_60D320 -- 24 interface slots + terminator. */
/*  Per-entry fallbackConfig matches the binary: FILIO -> insane_stdio, */
/*  ANIMRES -> insane_page; all others NULL.                            */
/* ------------------------------------------------------------------ */

static char MEMORY_APP[]    = "MEMORY.app";
static char TIMER_APP[]     = "TIMER.app";
static char REGISTRY_APP[]  = "REGISTRY.app";
static char MOUSE_APP[]     = "MOUSE.app";
static char FILIO_APP[]     = "FILIO.app";
static char FILE_APP[]      = "FILE.app";
static char DIRECTORY_APP[] = "DIRECTORY.app";
static char KEYBOARD_APP[]  = "KEYBOARD.app";
static char VIDEO_APP[]     = "VIDEO.app";
static char BITMAP_APP[]    = "BITMAP.app";
static char TEXT_APP[]      = "TEXT.app";
static char GUI_APP[]       = "GUI.app";
static char READANIM_APP[]  = "READANIM.app";
static char WRITEANIM_APP[] = "WRITEANIM.app";
static char RESOURCE_APP[]  = "RESOURCE.app";
static char ANIMRES_APP[]   = "ANIMRES.app";
static char IMAGEBANK_APP[] = "IMAGEBANK.app";
static char ANIMPLAY_APP[]  = "ANIMPLAY.app";
static char SYMTABLE_APP[]  = "SYMTABLE.app";
static char SCRIPT_APP[]    = "SCRIPT.app";
static char VIRTHERC_APP[]  = "VIRTHERC.app";
static char JOYSTICK_APP[]  = "JOYSTICK.app";
static char GAME_APP[]      = "GAME.app";
static char POLYGLOT_APP[]  = "POLYGLOT.app";

static char FILIO_EQ_INSANE_STDIO[] = "FILIO=insane_stdio";
static char ANIMRES_EQ_INSANE_PAGE[] = "ANIMRES=insane_page";

struct lec_interface_entry game_LecShareInterfaces_60D320[25] = {
    { (void **)&insane_Memory_708658,   MEMORY_APP,    NULL },
    { (void **)&insane_Timer_708608,    TIMER_APP,     NULL },
    { (void **)&insane_Registry_708628, REGISTRY_APP,  NULL },
    { (void **)&insane_Mouse_708634,    MOUSE_APP,     NULL },
    { (void **)&insane_Filio_70863C,    FILIO_APP,     FILIO_EQ_INSANE_STDIO },
    { (void **)&insane_File_708644,     FILE_APP,      NULL },
    { (void **)&insane_Directory_708604,DIRECTORY_APP, NULL },
    { (void **)&insane_Keyboard_70864C, KEYBOARD_APP,  NULL },
    { (void **)&insane_Video_70861C,    VIDEO_APP,     NULL },
    { (void **)&insane_Bitmap_70860C,   BITMAP_APP,    NULL },
    { (void **)&insane_Text_70862C,     TEXT_APP,      NULL },
    { (void **)&insane_Gui_708640,      GUI_APP,       NULL },
    { (void **)&insane_ReadAnim_708624, READANIM_APP,  NULL },
    { (void **)&insane_WriteAnim_708650,WRITEANIM_APP, NULL },
    { (void **)&insane_Resource_708660, RESOURCE_APP,  NULL },
    { (void **)&insane_AnimRes_708664,  ANIMRES_APP,   ANIMRES_EQ_INSANE_PAGE },
    { (void **)&insane_ImageBank_708620,IMAGEBANK_APP, NULL },
    { (void **)&insane_AnimPlay_708610, ANIMPLAY_APP,  NULL },
    { (void **)&insane_SymTable_708630, SYMTABLE_APP,  NULL },
    { (void **)&insane_Script_70865C,   SCRIPT_APP,    NULL },
    { (void **)&insane_VirtHerc_708618, VIRTHERC_APP,  NULL },
    { (void **)&insane_Joystick_708654, JOYSTICK_APP,  NULL },
    { (void **)&insane_Game_708638,     GAME_APP,      NULL },
    { (void **)&insane_Polyglot_708648, POLYGLOT_APP,  NULL },
    { NULL,                             NULL,          NULL }
};

/* ------------------------------------------------------------------ */
/*  game_ModuleFlags_658830 -- device-variant flags (PC = all native). */
/* ------------------------------------------------------------------ */

/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image.
 */
struct game_module_flags game_ModuleFlags_658830 = { 0 };

/* ------------------------------------------------------------------ */
/*  LecShare instance global.                                           */
/* ------------------------------------------------------------------ */

/** @brief LecShare instance returned by lec_Initialize_50B720 and used by
 *  game_InitLecShare_4EA42C / game_InitApplication_4EA726 / game_Shutdown_4EA707.
 *  Original: lec_ShareInstance (0x708614). */
struct lec_share *lec_ShareInstance_708614;
