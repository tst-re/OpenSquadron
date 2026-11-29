/**
 * @file insane_service_slots.c
 * @brief M12.5b -- BSS for the consumer-facing service-slot pointers
 *        declared in @c insane/services.h.
 *
 * The binary's @c BatchSubscribe chain populates these slots during
 * boot (lec.c module-init wiring). Until the publishers land in
 * later milestones the slots stay NULL; consumers (M12.5b script
 * builtins) MUST gate access on a non-NULL pointer or be invoked
 * only from a test harness that pre-installs a fake vtable.
 *
 * Originally these slots live in @c lec.c BSS at addresses
 * @c 0x708608..0x708664 (one DWORD per slot). The OpenSquadron port
 * keeps each binary slot at the same name + address suffix; the
 * physical placement (any .obj) does not matter because the symbols
 * link by name.
 */

#include <stddef.h>     /* NULL */

#include "insane/services.h"

/* Already-published services. */
struct timer_vtable           *insane_Timer_708608;       /* TIMER=insane */
struct registry_vtable        *insane_Registry_708628;    /* REGISTRY=insane */
struct insane_filio_vtable    *insane_Filio_70863C;       /* FILIO=insane_stdio */

/* M12.5b consumers; publishers land in M12.5c+. */
struct rogueMouse_vtable      *insane_Mouse_708634;       /* MOUSE=rogue */
struct rogueKeyboard_vtable   *insane_Keyboard_70864C;    /* KEYBOARD=rogue */
struct rogueVideo_vtable      *insane_Video_70861C;       /* VIDEO=rogue */
struct text_vtable            *insane_Text_70862C;        /* TEXT=insane */
struct insane_animplay_vtable *insane_AnimPlay_708610;    /* ANIMPLAY=insane */
struct game_vtable            *insane_Game_708638;        /* GAME=app */

/* M12.5c: bitmap + memory + directory + gui + animres + script. */
struct insane_bitmap_vtable   *insane_Bitmap_70860C;      /* BITMAP=insane */
struct memory_buffers_vtable  *insane_Memory_708658;      /* MEMORY=workspace */
struct directory_vtable       *insane_Directory_708604;   /* DIRECTORY=insane */
struct gui_vtable             *insane_Gui_708640;         /* GUI=insane (publisher TBD) */
struct insane_animres_vtable  *insane_AnimRes_708664;     /* ANIMRES=insane */
struct insane_script_vtable   *insane_Script_70865C;      /* SCRIPT=insane_clami */
struct insane_symtable_vtable *insane_SymTable_708630;    /* SYMTABLE=insane_clami */
struct polyglot_vtable        *insane_Polyglot_708648;   /* POLYGLOT=insane_polyglot */

/* SWE GRAPHIC driver (sgfx) deps; publishers = imagebank + readauto modules. */
struct insane_imagebank_vtable *insane_ImageBank_708620;  /* IMAGEBANK=insane */
struct insane_readanim_vtable  *insane_ReadAnim_708624;   /* READANIM=insane_auto (readauto) */

/* Phase A2: remaining app-table interface slots wired by BatchSubscribe.
 * These complete the 24-entry game_LecShareInterfaces_60D320 manifest.
 *
 * WriteAnim is typed with the shared WRITEANIM vtable. The binary leaves
 * Joystick as an untyped 4-byte slot and types Resource as
 * insane_resource_vtable*; here both are plain void* BSS, written by
 * BatchSubscribe. */
struct virtherc_vtable         *insane_VirtHerc_708618;    /* VIRTHERC.app (Virtherc.c) */
struct insane_writeanim_vtable *insane_WriteAnim_708650;   /* WRITEANIM.app (writeauto) */
void *insane_Joystick_708654;    /* JOYSTICK=rogue */
void *insane_Resource_708660;    /* RESOURCE=insane (resource.lib) */
