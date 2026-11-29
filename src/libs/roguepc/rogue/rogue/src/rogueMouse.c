/**
 * @file rogueMouse.c
 * @brief Rogue mouse / hardware-cursor module (Pcmousi.c).
 *
 * Faithful 1:1 port of rogueMouse.c (Factor 5 / LucasArts). Bridges the
 * DirectInput mouse-state buffer (@c game_MouseState_7041F0) to a 6-frame
 * hardware-style cursor sprite drawn through the @c SPRITE=rogue service.
 *
 * The module registers @c LECMODULE=rogue_mouse (lifecycle) and
 * @c MOUSE=rogue (the 8-slot service vtable). Startup acquires the
 * @c SPRITE.pointer / @c VIDEO.getbounds / @c BITMAP.setimage services and
 * initialises the cursor. The per-frame @c Poll -> @c Update path reads the
 * DirectInput deltas, clamps the accumulated position to the screen bounds,
 * and moves the cursor sprite when it changes.
 *
 * Service-name strings are reproduced verbatim. Register-side names use
 * writable static char[] storage (lecshare strips whitespace in place).
 */

#include "rogue/input.h"        /* registrars + rogueMouse_vtable */

#include <insane/bitmap.h>      /* struct insane_bitmap, insane_bitmap_vtable */
#include <lecshare/types.h>

#include "rogue/video.h"        /* struct rogueSprite_vtable (SPRITE service) */

#include <stdarg.h>
#include <string.h>             /* memcpy (substitutes memcpy_lib_sub_5506D0) */
#include <windows.h>            /* GetCursorPos / ScreenToClient (windowed dev abs pos) */

/* memcpy_lib_sub_5506D0 -- the binary's inlined byte-copy helper. */
#define memcpy_lib_sub_5506D0(d, s, n)  ((void)memcpy((d), (s), (size_t)(n)))

/* ------------------------------------------------------------------ */
/*  DirectInput mouse-state buffer (owned by input.lib at 0x7041F0).   */
/* ------------------------------------------------------------------ */

/* Mirrors input.lib's struct input_mouse_state (16 bytes). Declared
 * locally to avoid a rogue -> input layer edge; the symbol resolves at
 * the final exe link (app links both rogue and input). */
struct rogueMouse_input_delta { int x; int y; int z; };
struct rogueMouse_input_state
{
    struct rogueMouse_input_delta delta;
    unsigned char buttons;
    unsigned char dataReady;
    unsigned char pad[2];
};

extern struct rogueMouse_input_state game_MouseState_7041F0; /* 0x7041F0 */

/* ------------------------------------------------------------------ */
/*  Cursor-service vtable views.                                       */
/* ------------------------------------------------------------------ */

/* The VIDEO service is cast to a single-slot view here (only GetBounds is
 * used). Original type: rogueMouse_VideoService_vtable. The registered
 * object is rogueVideo_VideoVtable_609A50, whose slot 0 is GetBounds. */
struct rogueMouse_VideoService_vtable
{
    void (__cdecl *GetBounds)(int *outWidth, int *outHeight);
};
_Static_assert(sizeof(struct rogueMouse_VideoService_vtable) == 4, "rogueMouse_VideoService_vtable must be 4 bytes");

/* ------------------------------------------------------------------ */
/*  Mouse state struct (0x658784). Original: rogueMouse_State.          */
/* ------------------------------------------------------------------ */

struct rogueMouse_State
{
    int cursorReady;          /* +0x00 */
    int updating;             /* +0x04 */
    int cursorSet;            /* +0x08 */
    int hotspotX;             /* +0x0C */
    int hotspotY;             /* +0x10 */
    int visibleFlags[16];     /* +0x14 */
    int visibleStackIndex;    /* +0x54 */
    int refCount;             /* +0x58 */
    int posX;                 /* +0x5C */
    int posY;                 /* +0x60 */
    int buttonsHeld;          /* +0x64 */
    int buttonsPressed;       /* +0x68 */
    int posZ;                 /* +0x6C */
    int cursorX;              /* +0x70 */
    int cursorY;              /* +0x74 */
    unsigned char _unused78[4]; /* +0x78 */
    int sprite;               /* +0x7C */
    int moved;                /* +0x80 movement flag */
    int newSprite;            /* +0x84 */
    int newSprite2;           /* +0x88 */
    int prevPosX;             /* +0x8C */
    int prevPosY;             /* +0x90 */
};
_Static_assert(sizeof(struct rogueMouse_State) == 148, "rogueMouse_State must be 148 bytes");

/* ------------------------------------------------------------------ */
/*  Service-name constants (binary .rdata; see data.c).                */
/* ------------------------------------------------------------------ */

static char LECMODULE_ROGUE_MOUSE_60B264[] = "LECMODULE=rogue_mouse";
static char MOUSE_ROGUE_60B27C[]           = "MOUSE=rogue";
static char LECMODULE_ROGUE_MOUSE_60B288[] = "LECMODULE=rogue_mouse";
static char MOUSE_ROGUE_60B2A0[]           = "MOUSE=rogue";
static char SPRITE_POINTER_60B2AC[]        = "SPRITE.pointer";
static char VIDEO_GETBOUNDS_60B2BC[]       = "VIDEO.getbounds";
static char BITMAP_SETIMAGE_60B2CC[]       = "BITMAP.setimage";

static const char MOUSE_MODULE_CANNOT_ALLOCATE_SPRITE_SERVICES_60B2DC[] =
    "Mouse Module: Cannot allocate sprite services.";
static const char MOUSE_MODULE_CANNOT_ALLOCATE_VIDEO_SERVICES_60B30C[] =
    "Mouse Module: Cannot allocate video services.";
static const char MOUSE_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_60B33C[] =
    "Mouse Module: Cannot allocate bitmap services.";

/* ------------------------------------------------------------------ */
/*  Cursor art tables (binary .data).                                  */
/* ------------------------------------------------------------------ */

/* 0x60AAD0: 256-entry BGRA cursor palette (assigned to bitmap->rSlot.palette). */
static const unsigned char rogueMouse_CursorPalette_60AAD0[0x400] = {
    0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x6A, 0xFF, 0x00, 0x85, 0x00, 0xFF, 0x73, 0x9D, 0xA5, 0xFF,
    0xA1, 0x38, 0x38, 0xFF, 0x7A, 0x00, 0x70, 0xFF, 0xD0, 0xB0, 0xB8, 0xFF, 0xD6, 0xD6, 0xD6, 0xFF,
    0xAA, 0xAD, 0xAC, 0xFF, 0x55, 0x55, 0x95, 0xFF, 0x00, 0xBC, 0x00, 0xFF, 0xBD, 0xC4, 0xC8, 0xFF,
    0xEB, 0x00, 0x00, 0xFF, 0xFF, 0x7F, 0xC0, 0xFF, 0xEA, 0xDB, 0xDF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0x35, 0x1F, 0xFF, 0x35, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x3E, 0x5B, 0x61, 0xFF,
    0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xA0, 0x60, 0x70, 0xFF, 0x00, 0x00, 0x00, 0xFF,
    0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF,
    0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xEA, 0xCF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF,
    0x4A, 0x4A, 0x4A, 0xFF, 0x8E, 0xAE, 0xC9, 0xFF, 0xA9, 0x98, 0xBB, 0xFF, 0x66, 0x98, 0xB8, 0xFF,
    0x4A, 0x4A, 0x4A, 0xFF, 0x4A, 0x4A, 0x4A, 0xFF, 0xCD, 0xCD, 0xCD, 0xFF, 0xF5, 0xC2, 0xF3, 0xFF,
    0xF5, 0xC0, 0xF3, 0xFF, 0xF4, 0xB7, 0xF3, 0xFF, 0xF3, 0xB4, 0xF2, 0xFF, 0xF4, 0xB9, 0xF3, 0xFF,
    0xC1, 0xC5, 0xE8, 0xFF, 0xE4, 0xD3, 0xD5, 0xFF, 0xE5, 0xBC, 0xC1, 0xFF, 0x4A, 0x4A, 0x4A, 0xFF,
    0x4A, 0x4A, 0x4A, 0xFF, 0xB7, 0x6A, 0x60, 0xFF, 0xAE, 0xA0, 0xD4, 0xFF, 0x4A, 0x4A, 0x4A, 0xFF,
    0x8E, 0x8D, 0xCA, 0xFF, 0xA2, 0x99, 0xC2, 0xFF, 0xE3, 0xCD, 0x7C, 0xFF, 0xC0, 0xE6, 0xC8, 0xFF,
    0x4A, 0x4A, 0x4A, 0xFF, 0xF4, 0xBD, 0xF2, 0xFF, 0xF3, 0xB2, 0xF2, 0xFF, 0xE6, 0xDF, 0xA2, 0xFF,
    0xAE, 0xBC, 0xC2, 0xFF, 0xA7, 0xB6, 0xBD, 0xFF, 0xA0, 0xB0, 0xB7, 0xFF, 0x98, 0xAA, 0xB1, 0xFF,
    0x4A, 0x4A, 0x4A, 0xFF, 0x4A, 0x4A, 0x4A, 0xFF, 0x4A, 0x4A, 0x4A, 0xFF, 0xE6, 0xDF, 0xA2, 0xFF,
    0xE6, 0xFB, 0xA2, 0xFF, 0xA0, 0xDB, 0xC7, 0xFF, 0xF5, 0xC4, 0xF3, 0xFF, 0xF2, 0xAF, 0xF1, 0xFF,
    0xF2, 0xAD, 0xF1, 0xFF, 0xC6, 0xC6, 0xC6, 0xFF, 0xCF, 0xCF, 0xCF, 0xFF, 0x4A, 0x4A, 0x4A, 0xFF,
    0x77, 0x90, 0xAE, 0xFF, 0xEC, 0xC7, 0xA4, 0xFF, 0xCF, 0xCF, 0xCF, 0xFF, 0x53, 0xBC, 0x98, 0xFF,
    0x76, 0xCB, 0xAE, 0xFF, 0xCF, 0x86, 0x89, 0xFF, 0xCF, 0x86, 0x8F, 0xFF, 0xCF, 0x86, 0x92, 0xFF,
    0xCF, 0x86, 0x97, 0xFF, 0xCF, 0x86, 0x9C, 0xFF, 0xCF, 0x86, 0xA0, 0xFF, 0xCF, 0x86, 0xA5, 0xFF,
    0xCF, 0x86, 0xAA, 0xFF, 0xCF, 0x86, 0xAE, 0xFF, 0xCF, 0x86, 0xB3, 0xFF, 0xCF, 0x86, 0xB8, 0xFF,
    0xCF, 0x86, 0xBB, 0xFF, 0xCF, 0x86, 0xC0, 0xFF, 0xCF, 0x86, 0xC6, 0xFF, 0xCF, 0x86, 0xC9, 0xFF,
    0xCF, 0x86, 0xCE, 0xFF, 0xC9, 0x86, 0xCF, 0xFF, 0xC6, 0x86, 0xCF, 0xFF, 0xC0, 0x86, 0xCF, 0xFF,
    0xBB, 0x86, 0xCF, 0xFF, 0xB8, 0x86, 0xCF, 0xFF, 0xB3, 0x86, 0xCF, 0xFF, 0xAE, 0x86, 0xCF, 0xFF,
    0xAA, 0x86, 0xCF, 0xFF, 0xA5, 0x86, 0xCF, 0xFF, 0xA0, 0x86, 0xCF, 0xFF, 0x9C, 0x86, 0xCF, 0xFF,
    0x97, 0x86, 0xCF, 0xFF, 0x92, 0x86, 0xCF, 0xFF, 0x8F, 0x86, 0xCF, 0xFF, 0x89, 0x86, 0xCF, 0xFF,
    0x86, 0x86, 0xCF, 0xFF, 0x86, 0x94, 0xCF, 0xFF, 0x86, 0xA1, 0xCF, 0xFF, 0x86, 0xAF, 0xCF, 0xFF,
    0x86, 0xBD, 0xCF, 0xFF, 0x86, 0xCB, 0xCF, 0xFF, 0x86, 0xCF, 0xC6, 0xFF, 0x86, 0xCF, 0xB8, 0xFF,
    0x86, 0xCF, 0xAA, 0xFF, 0x86, 0xCF, 0x9C, 0xFF, 0x86, 0xCF, 0x8F, 0xFF, 0x8B, 0xCF, 0x86, 0xFF,
    0x99, 0xCF, 0x86, 0xFF, 0xA7, 0xCF, 0x86, 0xFF, 0xB4, 0xCF, 0x86, 0xFF, 0xC2, 0xCF, 0x86, 0xFF,
    0xD0, 0xCF, 0x86, 0xFF, 0xCF, 0xC9, 0x86, 0xFF, 0xCF, 0xC4, 0x86, 0xFF, 0xCF, 0xBF, 0x86, 0xFF,
    0xCF, 0xBB, 0x86, 0xFF, 0xCF, 0xB4, 0x86, 0xFF, 0xCF, 0xAF, 0x86, 0xFF, 0xCF, 0xAC, 0x86, 0xFF,
    0xCF, 0xA5, 0x86, 0xFF, 0xCF, 0xA1, 0x86, 0xFF, 0xCF, 0x9C, 0x86, 0xFF, 0xCF, 0x97, 0x86, 0xFF,
    0xCF, 0x92, 0x86, 0xFF, 0xCF, 0x8F, 0x86, 0xFF, 0xCF, 0x89, 0x86, 0xFF, 0xCF, 0x86, 0x86, 0xFF,
    0x32, 0x32, 0x7F, 0xFF, 0x35, 0x35, 0x86, 0xFF, 0x38, 0x38, 0x8F, 0xFF, 0x3B, 0x4E, 0x96, 0xFF,
    0x3E, 0x54, 0x9D, 0xFF, 0x40, 0x5F, 0xA5, 0xFF, 0x44, 0x6B, 0xAD, 0xFF, 0x48, 0x7A, 0xB7, 0xFF,
    0x4F, 0x86, 0xBA, 0xFF, 0x57, 0x92, 0xBC, 0xFF, 0x5E, 0x9E, 0xBF, 0xFF, 0x66, 0xAC, 0xC3, 0xFF,
    0x6E, 0xB4, 0xC5, 0xFF, 0x75, 0xBF, 0xC8, 0xFF, 0x7C, 0xC6, 0xCB, 0xFF, 0x86, 0xD0, 0xCF, 0xFF,
    0x70, 0x53, 0x53, 0xFF, 0x77, 0x56, 0x58, 0xFF, 0x80, 0x5B, 0x62, 0xFF, 0x8A, 0x5F, 0x65, 0xFF,
    0x93, 0x64, 0x6E, 0xFF, 0x9C, 0x65, 0x77, 0xFF, 0xA3, 0x68, 0x80, 0xFF, 0xA9, 0x6C, 0x8A, 0xFF,
    0xAF, 0x72, 0x92, 0xFF, 0xB4, 0x77, 0x9B, 0xFF, 0xB9, 0x78, 0xA3, 0xFF, 0xBF, 0x7A, 0xAB, 0xFF,
    0xC3, 0x7C, 0xB5, 0xFF, 0xC8, 0x7F, 0xBD, 0xFF, 0xCC, 0x83, 0xC6, 0xFF, 0xCF, 0x86, 0xCE, 0xFF,
    0x58, 0x58, 0x58, 0xFF, 0x33, 0x33, 0x84, 0xFF, 0x37, 0x37, 0x8C, 0xFF, 0x3A, 0x3A, 0x95, 0xFF,
    0x3D, 0x3D, 0x9C, 0xFF, 0x40, 0x40, 0xA3, 0xFF, 0x43, 0x43, 0xAA, 0xFF, 0x47, 0x47, 0xB4, 0xFF,
    0x4D, 0x4D, 0xB8, 0xFF, 0x54, 0x54, 0xBB, 0xFF, 0x5B, 0x5B, 0xBE, 0xFF, 0x66, 0x66, 0xC3, 0xFF,
    0x6E, 0x6E, 0xC5, 0xFF, 0x75, 0x75, 0xC8, 0xFF, 0x7C, 0x7C, 0xCB, 0xFF, 0x86, 0x86, 0xCF, 0xFF,
    0x58, 0x58, 0x58, 0xFF, 0x33, 0x84, 0x33, 0xFF, 0x37, 0x8C, 0x37, 0xFF, 0x3A, 0x95, 0x3A, 0xFF,
    0x3D, 0x9C, 0x3D, 0xFF, 0x40, 0xA3, 0x40, 0xFF, 0x43, 0xAA, 0x43, 0xFF, 0x47, 0xB4, 0x47, 0xFF,
    0x4D, 0xB8, 0x4D, 0xFF, 0x54, 0xBB, 0x54, 0xFF, 0x5B, 0xBE, 0x5B, 0xFF, 0x66, 0xC3, 0x66, 0xFF,
    0x6E, 0xC5, 0x6E, 0xFF, 0x75, 0xC8, 0x75, 0xFF, 0x7C, 0xCB, 0x7C, 0xFF, 0x86, 0xCF, 0x86, 0xFF,
    0x7F, 0x32, 0x32, 0xFF, 0x86, 0x35, 0x35, 0xFF, 0x8F, 0x38, 0x38, 0xFF, 0x96, 0x4C, 0x3B, 0xFF,
    0x9D, 0x54, 0x3E, 0xFF, 0xA5, 0x5F, 0x40, 0xFF, 0xAD, 0x69, 0x44, 0xFF, 0xB7, 0x77, 0x48, 0xFF,
    0xBA, 0x84, 0x4F, 0xFF, 0xBC, 0x92, 0x57, 0xFF, 0xBF, 0x9E, 0x5E, 0xFF, 0xC3, 0xAA, 0x66, 0xFF,
    0xC5, 0xB2, 0x6E, 0xFF, 0xC8, 0xBD, 0x75, 0xFF, 0xCB, 0xC5, 0x7C, 0xFF, 0xD0, 0xCF, 0x86, 0xFF,
    0x58, 0x58, 0x58, 0xFF, 0x84, 0x33, 0x33, 0xFF, 0x8C, 0x37, 0x37, 0xFF, 0x95, 0x3A, 0x3A, 0xFF,
    0x9C, 0x3D, 0x3D, 0xFF, 0xA3, 0x40, 0x40, 0xFF, 0xAA, 0x43, 0x43, 0xFF, 0xB4, 0x47, 0x47, 0xFF,
    0xB8, 0x4D, 0x4D, 0xFF, 0xBB, 0x54, 0x54, 0xFF, 0xBE, 0x5B, 0x5B, 0xFF, 0xC3, 0x66, 0x66, 0xFF,
    0xC5, 0x6E, 0x6E, 0xFF, 0xC8, 0x75, 0x75, 0xFF, 0xCB, 0x7C, 0x7C, 0xFF, 0xCF, 0x86, 0x86, 0xFF,
    0x00, 0x00, 0x00, 0xFF, 0x0F, 0x0F, 0x0F, 0xFF, 0xEF, 0xE9, 0xD8, 0xFF, 0xE8, 0xDA, 0xC5, 0xFF,
    0xE8, 0xDA, 0xC5, 0xFF, 0xE8, 0xDA, 0xA9, 0xFF, 0xF2, 0xDD, 0xE0, 0xFF, 0xF2, 0xDD, 0xE0, 0xFF,
    0xF2, 0xDD, 0xE0, 0xFF, 0xF2, 0xDD, 0xE0, 0xFF, 0xB4, 0xB4, 0xB4, 0xFF, 0xBD, 0xBD, 0xBD, 0xFF,
    0xCA, 0xCA, 0xCA, 0xFF, 0xE5, 0xBD, 0xEA, 0xFF, 0xEA, 0xEA, 0xEA, 0xFF, 0x80, 0x80, 0x80, 0x00
};

/* 0x60AF28: three 16x16 indexed cursor bitmaps (256 bytes each).
 * Transcribed from the executable. The pseudocode export renders this
 * region empty (the known control-character stripping artefact), and the
 * port had taken that at face value -- leaving every cursor blank. */
static unsigned char rogue_mouse_CursorPixels_60AF28[768] =
{
    0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x0F, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x0F,
    0x0F, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x0F, 0x0F, 0x0F, 0x00, 0xFF, 0xFF, 0x00, 0x0F, 0x0F, 0x0F,
    0x0F, 0x00, 0xFF, 0x00, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x00, 0x00, 0x0F, 0x0F, 0x0F, 0x00, 0x00,
    0x00, 0x00, 0x0F, 0x00, 0x0F, 0x0F, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x00, 0xFF, 0xFF,
    0xFF, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x0F, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00,
    0x0F, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x0F, 0x00, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x0F, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
    0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x0F, 0x0F, 0x0F, 0xFF, 0xFF, 0xFF, 0x0F, 0x0F,
    0x0F, 0x0F, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF,
    0xFF, 0x00, 0x0F, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x0F, 0x00, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x0F, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x00, 0x0F, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x08, 0x07, 0x07,
    0x0F, 0x0F, 0x0F, 0x07, 0x08, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08,
    0x00, 0xFF, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x08,
    0x06, 0x06, 0x06, 0x07, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x08, 0x0E, 0x07, 0x00, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x07, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0x08, 0x00, 0x07, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x08, 0x00, 0x00, 0x00, 0x07,
    0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x08, 0x00, 0x00, 0x06, 0x06, 0x00, 0x07, 0x00, 0xFF, 0x00, 0x08,
    0x06, 0x06, 0x06, 0x06, 0x0E, 0x06, 0x06, 0x08, 0x00, 0x00, 0x08, 0x08, 0x07, 0x07, 0x0F, 0x0F,
    0x0F, 0x07, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

/* 0x60B228 / 0x60B238 / 0x60B248 / 0x60B258: per-cursor geometry. */
static const int rogue_mouse_CursorWidths_60B228[4]  = { 7, 11, 11, 0 };
static const int rogue_mouse_CursorHeights_60B238[4] = { 10, 11, 13, 0 };
static const int rogue_mouse_HotspotXs_60B248[4]     = { 0, 5, 6, 0 };
static const int rogue_mouse_HotspotYs_60B258[3]     = { 0, 5, 5 };

/* ------------------------------------------------------------------ */
/*  Module-private globals.                                            */
/* ------------------------------------------------------------------ */

struct lec_share *rogueMouse_Share_658744;
void             *rogueMouse_Config_65876C;

/* 0x658734: scratch cursor bitmap handle (Create/Free per SetCursor). */
static struct insane_bitmap *rogueMouse_CursorBitmap_658734;

/* 0x658738: pointer to the DirectInput mouse-state buffer. */
static struct rogueMouse_input_state *rogueMouse_StatePtr_658738;

/* Cached service vtables (real types). */
static struct rogueSprite_vtable            *rogueMouse_SpriteService_658780;
static struct rogueMouse_VideoService_vtable *rogueMouse_VideoService_65877C;
static struct insane_bitmap_vtable          *rogueMouse_BitmapService_658740;

/* Poll accumulators / previous-position cache (module scope in binary). */
static int rogueMouse_AccumZ_65874C;
static int rogueMouse_PrevX_658750;
static int rogueMouse_AccumY_658754;
static int rogueMouse_PrevZ_658758;
static int rogueMouse_PrevY_658764;
static int rogueMouse_AccumX_658768;
static int rogueMouse_Enabled_658774;

/* WaitButton / GetState scratch outputs. */
static int rogueMouse_TempY_65875C;
static int rogueMouse_TempButtons_658770;
static int rogueMouse_TempX_658778;

/* 0x658784: the cursor state block. NOT static -- swe.lib's rogueMouse_GetWheel_4E9F82
 * and the app-layer menu glue (menu_app_leaves.c, via swe/loop.h's mirrored
 * extern declaration) read this same instance. A `static` here previously
 * created a second, permanently-zero copy at the app layer that the linker
 * could not flag as a duplicate (see project_rogue_mouse_state_split_brain). */
struct rogueMouse_State rogueMouse_State_658784;

/* Last cursor position cache (reset to -1 by Init). */
int rogue_mouse_LastX_60AF00 = -1;
int rogue_mouse_LastY_60AF04 = -1;

/* Screen bounds + clamping (binary .data defaults). */
static int rogue_mouse_BoundsWidth_60AF08  = 320;
static int rogue_mouse_BoundsHeight_60AF0C = 200;
static int rogue_mouse_MaxX_60AF10         = 320;
static int rogue_mouse_MaxY_60AF14         = 200;
static int rogue_mouse_ClampX_60AF18       = 640;
static int rogue_mouse_ClampY_60AF1C       = 480;
static int rogue_mouse_SpriteWidth_60AF20  = 16;
static int rogue_mouse_SpriteHeight_60AF24 = 16;

/* ------------------------------------------------------------------ */
/*  [WINDOWED-DEV] Absolute-position sync.                             */
/* ------------------------------------------------------------------ */

/* [WINDOWED-DEV] NOT in the binary. In windowed dev mode the cursor is driven by relative
 * DirectInput deltas clamped to the game bounds -- which drift from the OS
 * pointer because the window is presented SCALED (d3d_FlipSurface Blt's the
 * dd_CurrentWidth x dd_CurrentHeight back buffer into the window client rect).
 * When set, rogueMouse_Update derives posX/posY from the OS pointer mapped into
 * game-logical coords so the in-window cursor tracks the desktop pointer 1:1 and
 * menu hit-testing agrees with it. Set to 0 for the faithful (fullscreen)
 * relative-delta path. Cross-layer externs (resolved at the exe link):
 * app_Instance_796620 (boot.lib) + dd_CurrentWidth/Height (d3d.lib).
 * A faithful fullscreen build (d3d_WindowedMode_dev == 0) would set this to 0. */
int rogueMouse_DevAbsolutePos = 1;

extern struct { void *instance; void *commandLine; HWND handle; } app_Instance_796620;
extern short d3d_CurrentWidth_73A500;
extern short d3d_CurrentHeight_73A502;

/* Last OS-pointer sample taken by rogueMouse_Update, in game-logical coords.
 * The override below is applied only when this sample CHANGES, so a
 * programmatic rogueMouse_SetPosition write (the ctl_MouseSetXY builtin) is
 * not undone on the following frame. */
static int rogueMouse_DevOsPrevX;
static int rogueMouse_DevOsPrevY;
static int rogueMouse_DevOsPosValid;

/* Read the OS pointer and map it into game-logical coords (0..dd_CurrentWidth,
 * 0..dd_CurrentHeight). Returns 1 on success. */
static int rogueMouse_DevReadOsPointer(int *outX, int *outY)
{
    POINT pt;
    RECT  rc;
    int   cw, ch;
    HWND  hwnd = app_Instance_796620.handle;

    if ( !hwnd || !IsWindow(hwnd) )   /* .data inits handle to 0xFFFFFFFF pre-CreateWindow */
        return 0;
    if ( !GetCursorPos(&pt) )
        return 0;
    ScreenToClient(hwnd, &pt);
    if ( !GetClientRect(hwnd, &rc) )
        return 0;
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;
    if ( cw <= 0 || ch <= 0 || d3d_CurrentWidth_73A500 <= 0 || d3d_CurrentHeight_73A502 <= 0 )
        return 0;
    *outX = pt.x * (int)d3d_CurrentWidth_73A500  / cw;
    *outY = pt.y * (int)d3d_CurrentHeight_73A502 / ch;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Forward declarations of the MOUSE service slots.                   */
/* ------------------------------------------------------------------ */

static int  __cdecl rogueMouse_SetPosition_4E9993(int x, int y, int buttons);
static void __cdecl rogueMouse_SetCursor_4E9A09(int cursorType);
static int  __cdecl rogueMouse_SetCursorBitmap_4E9BCC(struct insane_bitmap *bitmap, int imageParam, int hotspotX, int hotspotY);
static int  __cdecl rogueMouse_Show_4E9D03(void);
static int  __cdecl rogueMouse_Hide_4E9D62(void);
static int  __cdecl rogueMouse_RestoreVisible_4E9DC1(void);
static int  __cdecl rogueMouse_GetState_4E9E6F(int *outX, int *outY, int *outButtons, int buttonMask);
static int  __cdecl rogueMouse_WaitButton_4E9E33(int waitForPress);

static int rogueMouse_InitCursor_4E97F2(int maxX, int maxY);
static int rogueMouse_FreeCursor_4E9952(void);
static int rogueMouse_Update_4E95C8(void);

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                */
/* ------------------------------------------------------------------ */

struct lec_module_vtable rogue_mouse_ModuleVtable_60AED0 =
{
    &rogueMouse_InitMouseModule_4E93B0,
    &rogueMouse_Shutdown_4E9477,
    &rogueMouse_Startup_4E949D,
    &rogueMouse_Cleanup_4E957D
};

struct rogueMouse_vtable rogue_mouse_MouseVtable_60AEE0 =
{
    &rogueMouse_SetPosition_4E9993,
    &rogueMouse_SetCursor_4E9A09,
    &rogueMouse_SetCursorBitmap_4E9BCC,
    &rogueMouse_Show_4E9D03,
    &rogueMouse_Hide_4E9D62,
    &rogueMouse_RestoreVisible_4E9DC1,
    &rogueMouse_GetState_4E9E6F,
    &rogueMouse_WaitButton_4E9E33
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                         */
/* ------------------------------------------------------------------ */

int __cdecl rogueMouse_InitMouseModule_4E93B0(struct lec_share *share, void *param)
{
    rogueMouse_Share_658744 = share;
    rogueMouse_Config_65876C = param;
    share->RegisterService_50BB16(LECMODULE_ROGUE_MOUSE_60B264, &rogue_mouse_ModuleVtable_60AED0);
    rogueMouse_Share_658744->RegisterService_50BB16(MOUSE_ROGUE_60B27C, &rogue_mouse_MouseVtable_60AEE0);
    rogue_mouse_LastX_60AF00 = -1;
    rogue_mouse_LastY_60AF04 = -1;
    return 0;
}

int rogueMouse_Shutdown_4E9477(void)
{
    rogueMouse_Share_658744->UnregisterService_50BBDE(LECMODULE_ROGUE_MOUSE_60B288);
    return rogueMouse_Share_658744->UnregisterService_50BBDE(MOUSE_ROGUE_60B2A0);
}

int rogueMouse_Startup_4E949D(void)
{
    rogueMouse_SpriteService_658780 = (struct rogueSprite_vtable *)rogueMouse_Share_658744->GetService_50BC78(
                                          SPRITE_POINTER_60B2AC, rogueMouse_Config_65876C);
    rogueMouse_VideoService_65877C = (struct rogueMouse_VideoService_vtable *)rogueMouse_Share_658744->GetService_50BC78(
                                          VIDEO_GETBOUNDS_60B2BC, rogueMouse_Config_65876C);
    rogueMouse_BitmapService_658740 = (struct insane_bitmap_vtable *)rogueMouse_Share_658744->GetService_50BC78(
                                          BITMAP_SETIMAGE_60B2CC, rogueMouse_Config_65876C);
    if ( rogueMouse_SpriteService_658780 )
    {
        if ( rogueMouse_VideoService_65877C )
        {
            if ( rogueMouse_BitmapService_658740 )
            {
                rogueMouse_VideoService_65877C->GetBounds(&rogue_mouse_BoundsWidth_60AF08, &rogue_mouse_BoundsHeight_60AF0C);
                return rogueMouse_InitCursor_4E97F2(rogue_mouse_BoundsWidth_60AF08, rogue_mouse_BoundsHeight_60AF0C);
            }
            else
            {
                rogueMouse_Share_658744->Printf_50C66C(MOUSE_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_60B33C);
                return -1;
            }
        }
        else
        {
            rogueMouse_Share_658744->Printf_50C66C(MOUSE_MODULE_CANNOT_ALLOCATE_VIDEO_SERVICES_60B30C);
            return -1;
        }
    }
    else
    {
        rogueMouse_Share_658744->Printf_50C66C(MOUSE_MODULE_CANNOT_ALLOCATE_SPRITE_SERVICES_60B2DC);
        return -1;
    }
}

int rogueMouse_Cleanup_4E957D(void)
{
    rogueMouse_Share_658744->ReleaseService_50BDBD(rogueMouse_SpriteService_658780);
    rogueMouse_Share_658744->ReleaseService_50BDBD(rogueMouse_VideoService_65877C);
    rogueMouse_Share_658744->ReleaseService_50BDBD(rogueMouse_BitmapService_658740);
    return rogueMouse_FreeCursor_4E9952();
}

/* ------------------------------------------------------------------ */
/*  Per-frame poll / update.                                           */
/* ------------------------------------------------------------------ */

int rogueMouse_Poll_4E95BE(void)
{
    return rogueMouse_Update_4E95C8();
}

/** @brief Update mouse position and button state from DirectInput.
 *  Original: rogueMouse.c */
static int rogueMouse_Update_4E95C8(void)
{
    int activity;

    int useAbs = 0;   /* windowed-dev: OS-pointer absolute position applied */

    activity = 0;
    if ( rogueMouse_State_658784.cursorReady )
    {
        rogueMouse_AccumX_658768 = rogueMouse_State_658784.posX;
        rogueMouse_AccumY_658754 = rogueMouse_State_658784.posY;
        rogueMouse_AccumZ_65874C = rogueMouse_State_658784.posZ;
        /* [WINDOWED-DEV] Drive position from the OS pointer (mapped to game-logical
         * coords) instead of accumulating relative DI deltas, so the cursor tracks
         * the desktop pointer 1:1. Buttons still come from DirectInput below.
         *
         * The override fires only when the desktop pointer actually MOVED.
         * rogueMouse_State.posX/posY has a second writer -- rogueMouse_SetPosition,
         * behind the ctl_MouseSetXY builtin, which is how the frontend scripts
         * steer the cursor with the joystick. Re-applying a stationary OS pointer
         * every frame overwrote that write one frame later, so joystick input
         * nudged the cursor and it immediately snapped back. */
        if ( rogueMouse_DevAbsolutePos )
        {
            int osx, osy;
            if ( rogueMouse_DevReadOsPointer(&osx, &osy) )
            {
                if ( !rogueMouse_DevOsPosValid
                  || osx != rogueMouse_DevOsPrevX
                  || osy != rogueMouse_DevOsPrevY )
                {
                    rogueMouse_AccumX_658768 = osx;
                    rogueMouse_AccumY_658754 = osy;
                    useAbs = 1;
                }
                rogueMouse_DevOsPrevX     = osx;
                rogueMouse_DevOsPrevY     = osy;
                rogueMouse_DevOsPosValid  = 1;
            }
        }
        if ( rogueMouse_StatePtr_658738->dataReady == 1 )
        {
            rogueMouse_StatePtr_658738->dataReady = 0;
            if ( rogueMouse_StatePtr_658738->delta.x
              || rogueMouse_StatePtr_658738->delta.y
              || rogueMouse_StatePtr_658738->delta.z )
            {
                if ( !useAbs )
                {
                    rogueMouse_AccumX_658768 += rogueMouse_StatePtr_658738->delta.x;
                    rogueMouse_AccumY_658754 += rogueMouse_StatePtr_658738->delta.y;
                }
                rogueMouse_AccumZ_65874C += rogueMouse_StatePtr_658738->delta.z;
                rogueMouse_State_658784.moved = 1;
                activity = 1;
            }
            else
            {
                rogueMouse_State_658784.moved = 0;
            }
            if ( rogueMouse_AccumX_658768 >= 0 )
            {
                if ( rogueMouse_AccumX_658768 >= rogue_mouse_MaxX_60AF10 )
                    rogueMouse_AccumX_658768 = rogue_mouse_MaxX_60AF10 - 1;
            }
            else
            {
                rogueMouse_AccumX_658768 = 0;
            }
            if ( rogueMouse_AccumY_658754 >= 0 )
            {
                if ( rogueMouse_AccumY_658754 >= rogue_mouse_MaxY_60AF14 )
                    rogueMouse_AccumY_658754 = rogue_mouse_MaxY_60AF14 - 1;
            }
            else
            {
                rogueMouse_AccumY_658754 = 0;
            }
            if ( rogueMouse_StatePtr_658738->buttons )
            {
                rogueMouse_State_658784.buttonsPressed = rogueMouse_StatePtr_658738->buttons;
                rogueMouse_State_658784.buttonsHeld = rogueMouse_State_658784.buttonsPressed;
                activity = 1;
            }
            else
            {
                rogueMouse_State_658784.buttonsHeld = 0;
            }
        }
        rogueMouse_State_658784.posX = rogueMouse_AccumX_658768;
        rogueMouse_State_658784.posY = rogueMouse_AccumY_658754;
        rogueMouse_State_658784.posZ = rogueMouse_AccumZ_65874C;
        if ( rogueMouse_AccumX_658768 != rogueMouse_PrevX_658750 || rogueMouse_AccumY_658754 != rogueMouse_PrevY_658764 )
            rogueMouse_State_658784.cursorSet = 1;
        rogueMouse_PrevX_658750 = rogueMouse_AccumX_658768;
        rogueMouse_PrevY_658764 = rogueMouse_AccumY_658754;
        rogueMouse_PrevZ_658758 = rogueMouse_AccumZ_65874C;
    }
    if ( !rogueMouse_State_658784.updating && rogueMouse_State_658784.cursorSet )
    {
        rogueMouse_SpriteService_658780->SetPosition_4E66A6(
            rogueMouse_State_658784.sprite,
            rogueMouse_State_658784.posX - rogueMouse_State_658784.hotspotX,
            rogueMouse_State_658784.posY - rogueMouse_State_658784.hotspotY,
            0);
        rogueMouse_State_658784.cursorSet = 0;
    }
    return activity;
}

/* ------------------------------------------------------------------ */
/*  Cursor init / free.                                                */
/* ------------------------------------------------------------------ */

/** @brief Initialize the mouse cursor subsystem.
 *  Original: rogueMouse.c */
static int rogueMouse_InitCursor_4E97F2(int maxX, int maxY)
{
    int clampY;
    int clampX;
    int spriteResult;

    if ( rogueMouse_State_658784.refCount++ )
        return 0;
    rogueMouse_StatePtr_658738 = &game_MouseState_7041F0;
    rogue_mouse_SpriteHeight_60AF24 = 16;
    rogue_mouse_SpriteWidth_60AF20 = 16;
    spriteResult = rogueMouse_SpriteService_658780->Create_4E5E00(&rogueMouse_State_658784.sprite, 16, 16, 0);
    if ( spriteResult )
    {
        --rogueMouse_State_658784.refCount;
        return spriteResult;
    }
    else
    {
        rogueMouse_State_658784.cursorX = 0;
        rogueMouse_State_658784.cursorY = 0;
        rogueMouse_Enabled_658774 = 1;
        rogue_mouse_MaxX_60AF10 = maxX;
        rogue_mouse_MaxY_60AF14 = maxY;
        if ( maxX <= 640 )
            clampX = 640;
        else
            clampX = maxX;
        rogue_mouse_ClampX_60AF18 = clampX;
        if ( maxY <= 400 )
            clampY = 400;
        else
            clampY = maxY;
        rogue_mouse_ClampY_60AF1C = clampY;
        rogueMouse_State_658784.posY = 0;
        rogueMouse_State_658784.posX = 0;
        rogueMouse_State_658784.buttonsHeld = 0;
        rogueMouse_State_658784.buttonsPressed = 0;
        rogueMouse_State_658784.cursorReady = 1;
        rogueMouse_State_658784.visibleFlags[0] = 0;
        rogueMouse_State_658784.visibleStackIndex = 0;
        rogueMouse_SetCursor_4E9A09(0);
        rogueMouse_SetPosition_4E9993(0, 0, -1);
        rogueMouse_State_658784.moved = 0;
        return 0;
    }
}

/** @brief Ref-counted cursor teardown -- frees the sprite when the last reference is released.
 *  Original: rogueMouse.c */
static int rogueMouse_FreeCursor_4E9952(void)
{
    int result;

    result = --rogueMouse_State_658784.refCount;
    if ( !rogueMouse_State_658784.refCount )
    {
        if ( rogueMouse_State_658784.sprite )
            result = rogueMouse_SpriteService_658780->Free_4E5FFD(&rogueMouse_State_658784.sprite);
        rogueMouse_State_658784.cursorReady = 0;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  MOUSE service slots.                                               */
/* ------------------------------------------------------------------ */

/** @brief Set the cursor position and optionally the button state.
 *  Original: rogueMouse.c */
static int __cdecl rogueMouse_SetPosition_4E9993(int x, int y, int buttons)
{
    int result;

    if ( x < 0 )
        x = 0;
    if ( y < 0 )
        y = 0;
    result = x;
    if ( x >= rogue_mouse_MaxX_60AF10 )
        x = rogue_mouse_MaxX_60AF10 - 1;
    if ( y >= rogue_mouse_MaxY_60AF14 )
    {
        result = rogue_mouse_MaxY_60AF14 - 1;
        y = rogue_mouse_MaxY_60AF14 - 1;
    }
    rogueMouse_State_658784.posX = x;
    rogueMouse_State_658784.posY = y;
    if ( buttons != -1 )
    {
        result = buttons;
        rogueMouse_State_658784.buttonsHeld = buttons;
    }
    rogueMouse_State_658784.cursorSet = 1;
    return result;
}

/** @brief Set the cursor type (0-2) and update the sprite image.
 *  Original: rogueMouse.c */
static void __cdecl rogueMouse_SetCursor_4E9A09(int cursorType)
{
    if ( (unsigned int)cursorType <= 2
      && !rogueMouse_BitmapService_658740->Create_50D2C7(
             &rogueMouse_CursorBitmap_658734,
             rogue_mouse_CursorWidths_60B228[cursorType],
             rogue_mouse_CursorHeights_60B238[cursorType],
             0) )
    {
        if ( (rogue_mouse_SpriteWidth_60AF20 != 16 || rogue_mouse_SpriteHeight_60AF24 != 16)
          && !rogueMouse_SpriteService_658780->Create_4E5E00(&rogueMouse_State_658784.newSprite, 16, 16, 0) )
        {
            rogue_mouse_SpriteWidth_60AF20 = 16;
            rogue_mouse_SpriteHeight_60AF24 = 16;
            if ( rogueMouse_State_658784.sprite )
                rogueMouse_SpriteService_658780->Free_4E5FFD(&rogueMouse_State_658784.sprite);
            rogueMouse_State_658784.sprite = rogueMouse_State_658784.newSprite;
            rogueMouse_State_658784.updating = 1;
            if ( rogueMouse_State_658784.visibleFlags[rogueMouse_State_658784.visibleStackIndex] )
                rogueMouse_SpriteService_658780->Show_4E662C(rogueMouse_State_658784.sprite);
            else
                rogueMouse_SpriteService_658780->Hide_4E6669(rogueMouse_State_658784.sprite);
            rogueMouse_State_658784.updating = 0;
        }
        rogueMouse_State_658784.hotspotX = rogue_mouse_HotspotXs_60B248[cursorType];
        rogueMouse_State_658784.hotspotY = rogue_mouse_HotspotYs_60B258[cursorType];
        memcpy_lib_sub_5506D0(
            rogueMouse_CursorBitmap_658734->pixels,
            &rogue_mouse_CursorPixels_60AF28[256 * cursorType],
            rogue_mouse_CursorHeights_60B238[cursorType] * rogue_mouse_CursorWidths_60B228[cursorType]);
        rogueMouse_CursorBitmap_658734->rSlot.palette = (struct hal_color_rgba *)&rogueMouse_CursorPalette_60AAD0;
        rogueMouse_SpriteService_658780->SetImage_4E636D(
            rogueMouse_State_658784.sprite, rogueMouse_CursorBitmap_658734, 0);
        rogueMouse_SpriteService_658780->SetPosition_4E66A6(
            rogueMouse_State_658784.sprite,
            rogueMouse_State_658784.posX - rogueMouse_State_658784.hotspotX,
            rogueMouse_State_658784.posY - rogueMouse_State_658784.hotspotY,
            0);
        rogueMouse_BitmapService_658740->Free_50DAE8(&rogueMouse_CursorBitmap_658734);
        rogueMouse_State_658784.cursorSet = 1;
    }
}

/** @brief Set the cursor from a bitmap with a custom hotspot.
 *  Original: rogueMouse.c */
static int __cdecl rogueMouse_SetCursorBitmap_4E9BCC(struct insane_bitmap *bitmap, int imageParam, int hotspotX, int hotspotY)
{
    rogueMouse_State_658784.hotspotX = hotspotX;
    rogueMouse_State_658784.hotspotY = hotspotY;
    if ( (rogue_mouse_SpriteWidth_60AF20 != bitmap->width || rogue_mouse_SpriteHeight_60AF24 != bitmap->height)
      && !rogueMouse_SpriteService_658780->Create_4E5E00(&rogueMouse_State_658784.newSprite2, bitmap->width, bitmap->height, 0) )
    {
        rogue_mouse_SpriteWidth_60AF20 = bitmap->width;
        rogue_mouse_SpriteHeight_60AF24 = bitmap->height;
        if ( rogueMouse_State_658784.sprite )
            rogueMouse_SpriteService_658780->Free_4E5FFD(&rogueMouse_State_658784.sprite);
        rogueMouse_State_658784.sprite = rogueMouse_State_658784.newSprite2;
        rogueMouse_State_658784.updating = 1;
        if ( rogueMouse_State_658784.visibleFlags[rogueMouse_State_658784.visibleStackIndex] )
            rogueMouse_SpriteService_658780->Show_4E662C(rogueMouse_State_658784.sprite);
        else
            rogueMouse_SpriteService_658780->Hide_4E6669(rogueMouse_State_658784.sprite);
        rogueMouse_State_658784.updating = 0;
    }
    rogueMouse_SpriteService_658780->SetImage_4E636D(rogueMouse_State_658784.sprite, bitmap, (struct rect_xywh *)imageParam);
    rogueMouse_SpriteService_658780->SetPosition_4E66A6(
        rogueMouse_State_658784.sprite,
        rogueMouse_State_658784.posX - rogueMouse_State_658784.hotspotX,
        rogueMouse_State_658784.posY - rogueMouse_State_658784.hotspotY,
        0);
    rogueMouse_State_658784.cursorSet = 1;
    return 0;
}

/** @brief Show the cursor and push the visible state onto the stack.
 *  Original: rogueMouse.c */
static int __cdecl rogueMouse_Show_4E9D03(void)
{
    int result;

    rogueMouse_State_658784.updating = 1;
    rogueMouse_SpriteService_658780->Show_4E662C(rogueMouse_State_658784.sprite);
    rogueMouse_State_658784.updating = 0;
    if ( rogueMouse_State_658784.visibleStackIndex >= 15 )
        rogueMouse_State_658784.visibleStackIndex = 0;
    else
        ++rogueMouse_State_658784.visibleStackIndex;
    result = rogueMouse_State_658784.visibleStackIndex;
    rogueMouse_State_658784.visibleFlags[rogueMouse_State_658784.visibleStackIndex] = 1;
    return result;
}

/** @brief Hide the cursor and push the hidden state onto the stack.
 *  Original: rogueMouse.c */
static int __cdecl rogueMouse_Hide_4E9D62(void)
{
    int result;

    rogueMouse_State_658784.updating = 1;
    rogueMouse_SpriteService_658780->Hide_4E6669(rogueMouse_State_658784.sprite);
    rogueMouse_State_658784.updating = 0;
    if ( rogueMouse_State_658784.visibleStackIndex >= 15 )
        rogueMouse_State_658784.visibleStackIndex = 0;
    else
        ++rogueMouse_State_658784.visibleStackIndex;
    result = rogueMouse_State_658784.visibleStackIndex;
    rogueMouse_State_658784.visibleFlags[rogueMouse_State_658784.visibleStackIndex] = 0;
    return result;
}

/** @brief Pop the visibility stack and restore the prior show/hide state.
 *  Original: rogueMouse.c */
static int __cdecl rogueMouse_RestoreVisible_4E9DC1(void)
{
    int result;

    if ( rogueMouse_State_658784.visibleStackIndex )
        --rogueMouse_State_658784.visibleStackIndex;
    else
        rogueMouse_State_658784.visibleStackIndex = 15;
    rogueMouse_State_658784.updating = 1;
    if ( rogueMouse_State_658784.visibleFlags[rogueMouse_State_658784.visibleStackIndex] )
        result = rogueMouse_SpriteService_658780->Show_4E662C(rogueMouse_State_658784.sprite);
    else
        result = rogueMouse_SpriteService_658780->Hide_4E6669(rogueMouse_State_658784.sprite);
    rogueMouse_State_658784.updating = 0;
    return result;
}

/** @brief Block until a mouse button is pressed or released.
 *  Original: rogueMouse.c */
static int __cdecl rogueMouse_WaitButton_4E9E33(int waitForPress)
{
    int result;

    do
    {
        do
            result = rogueMouse_GetState_4E9E6F(
                         &rogueMouse_TempX_658778,
                         &rogueMouse_TempY_65875C,
                         &rogueMouse_TempButtons_658770,
                         0);
        while ( rogueMouse_TempButtons_658770 && !waitForPress );
    }
    while ( !rogueMouse_TempButtons_658770 && waitForPress );
    return result;
}

/** @brief Return the mouse position and button state.
 *  Original: rogueMouse.c */
static int __cdecl rogueMouse_GetState_4E9E6F(int *outX, int *outY, int *outButtons, int buttonMask)
{
    int result;
    int posY;            /* [ebp-Ch] */
    int posX;            /* [ebp-8h] */
    int buttonsPressed;  /* [ebp-4h] */

    posX = rogueMouse_State_658784.posX;
    posY = rogueMouse_State_658784.posY;
    if ( rogueMouse_State_658784.visibleFlags[rogueMouse_State_658784.visibleStackIndex] )
    {
        if ( (buttonMask & 0x80) != 0 )
        {
            if ( rogueMouse_State_658784.prevPosX == rogueMouse_State_658784.posX
              && rogueMouse_State_658784.prevPosY == rogueMouse_State_658784.posY )
            {
                if ( outX )
                    *outX = -1;
                if ( outY )
                    *outY = -1;
            }
            else
            {
                if ( outX )
                    *outX = rogueMouse_State_658784.posX;
                if ( outY )
                    *outY = posY;
            }
        }
        else
        {
            if ( outX )
                *outX = rogueMouse_State_658784.posX;
            if ( outY )
                *outY = posY;
        }
        rogueMouse_State_658784.prevPosX = posX;
        rogueMouse_State_658784.prevPosY = posY;
    }
    else
    {
        if ( outX )
            *outX = -100;
        if ( outY )
            *outY = -100;
    }
    result = rogueMouse_State_658784.buttonsPressed;
    buttonsPressed = rogueMouse_State_658784.buttonsPressed;
    rogueMouse_State_658784.buttonsPressed = 0;
    if ( outButtons )
    {
        result = buttonMask & buttonsPressed;
        *outButtons = buttonMask & buttonsPressed | ~buttonMask & rogueMouse_State_658784.buttonsHeld;
    }
    return result;
}

int rogueMouse_HasMoved_4EA013(void)
{
    return rogueMouse_State_658784.moved;
}

/**
 * @brief Reads the mouse wheel (z) value, hidden-cursor aware, with an optional
 *        change filter.
 *
 * While the cursor is hidden *outZ is -100 and nothing else changes.
 * Otherwise, with bit 0x80 in flags *outZ is -1 when posZ equals
 * rogueMouse_PrevWheel_658818 (no change since the last visible call) and posZ
 * otherwise; without the bit it is posZ. The previous value is updated on every
 * visible call. Called from swe_RenderFrame_4EAC82.
 *
 * @param outZ   Receives the wheel value, -1 or -100 (may be NULL).
 * @param flags  Bit 0x80 enables the change filter.
 * @return A leftover register with no meaning.
 *
 * Original: rogueMouse_GetWheel (rogueMouse.c @ 0x4E9F82)
 */
int rogueMouse_PrevWheel_658818;

int __cdecl rogueMouse_GetWheel_4E9F82(int *outZ, char flags)
{
    int result;
    int posZ;

    result = rogueMouse_State_658784.posZ;
    posZ = rogueMouse_State_658784.posZ;
    if ( rogueMouse_State_658784.visibleFlags[rogueMouse_State_658784.visibleStackIndex] )
    {
        result = flags & 0x80;
        if ( flags < 0 )
        {
            if ( rogueMouse_PrevWheel_658818 == rogueMouse_State_658784.posZ )
            {
                if ( outZ )
                    *outZ = -1;
            }
            else if ( outZ )
            {
                result = rogueMouse_State_658784.posZ;
                *outZ = rogueMouse_State_658784.posZ;
            }
        }
        else if ( outZ )
        {
            result = rogueMouse_State_658784.posZ;
            *outZ = rogueMouse_State_658784.posZ;
        }
        rogueMouse_PrevWheel_658818 = posZ;
    }
    else if ( outZ )
    {
        *outZ = -100;
    }
    return result;
}

char __cdecl rogueMouse_IsVisible_4EA002(void)
{
    return (char)rogueMouse_State_658784.visibleFlags[rogueMouse_State_658784.visibleStackIndex];
}

int __cdecl rogueMouse_sub_4E9405(int tag, ...)
{
    va_list args;

    va_start(args, tag);
    while ( tag != 0 )
    {
        if ( tag != 2 )
        {
            va_end(args);
            return -1;
        }
        rogue_mouse_LastX_60AF00 = va_arg(args, int);
        rogue_mouse_LastY_60AF04 = va_arg(args, int);
        tag = va_arg(args, int);
    }
    va_end(args);
    return 0;
}
