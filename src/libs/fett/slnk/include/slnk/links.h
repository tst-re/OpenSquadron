#pragma once

/**
 * @file links.h
 * @brief SWE text-hyperlink (LINK) module: keyword index, explicit links,
 *        owner ids, the hooked ANIMRES copy that underlines and records
 *        link hotspots while text is drawn, and the mouse hit test.
 *
 * Namespace prefix: slnk_
 * Original source file: D:\Scoundrel\Code\Fett\source\Link.c
 *
 * Three lists hold the module state:
 * - slnk_TrackList1_6599E8: keyword index (slnk_LoadIndexFile_4F1564), plus the
 *   two-character fast-reject table slnk_KeywordLookup_659A00.
 * - slnk_TrackList2_669A00: "user" index entries of explicit links
 *   (slnk_AddExplicitLink_4F1DA8), one per link.
 * - slnk_TrackList3_6599D0: live links (struct slnk_link_entry).
 *
 * Page text marks an explicit link as @c <KEY@VISIBLE>: KEY is returned by
 * slnk_HitTest_4F1FC1, VISIBLE is the drawn (underlined) text.
 */

#include <stddef.h>             /* size_t, offsetof */

#include "list/list.h"          /* struct list_head, struct list_node */
#include "rect/rect.h"          /* struct rect_xywh */
#include "hal/types.h"          /* struct hal_color_rgba */
#include "insane/services.h"    /* struct insane_animres_vtable, struct insane_debug_vtable */
#include "lecshare/types.h"     /* struct lec_share, struct lec_module_vtable */

#ifdef __cplusplus
extern "C" {
#endif

struct insane_bitmap;

/**
 * @brief Index entry: a 32-byte header followed by the inline value and key
 *        strings (allocation = valueLen + keyLen + 35 bytes, Link.c line 122).
 *
 * Created by @ref slnk_AddIndexEntry_4F1485. @c valueText points at the inline
 * text (this + 0x20) and @c keyText at the key string right behind the value's
 * NUL (valueText + valueLen + 1). Keyword entries (TrackList1) leave uniqueId
 * and nodeInstance 0; the "user" entries of explicit links (TrackList2) carry
 * the owner id and the node instance.
 *
 * Original: game_index_entry.
 */
struct game_index_entry {
    struct list_node node;          /**< +0x00 list node */
    char            *valueText;     /**< +0x08 value string (matched in page text) */
    char            *keyText;       /**< +0x0C key string (returned by slnk_HitTest_4F1FC1) */
    int              valueLen;      /**< +0x10 value length */
    int              keyLen;        /**< +0x14 key length */
    int              uniqueId;      /**< +0x18 owner id (explicit links; 0 otherwise) */
    int              nodeInstance;  /**< +0x1C node instance (explicit links; 0 otherwise) */
    char             text[1];       /**< +0x20 inline value + key strings */
};
_Static_assert(offsetof(struct game_index_entry, node)         == 0x00, "game_index_entry.node offset");
_Static_assert(offsetof(struct game_index_entry, valueText)    == 0x08, "game_index_entry.valueText offset");
_Static_assert(offsetof(struct game_index_entry, keyText)      == 0x0C, "game_index_entry.keyText offset");
_Static_assert(offsetof(struct game_index_entry, valueLen)     == 0x10, "game_index_entry.valueLen offset");
_Static_assert(offsetof(struct game_index_entry, keyLen)       == 0x14, "game_index_entry.keyLen offset");
_Static_assert(offsetof(struct game_index_entry, uniqueId)     == 0x18, "game_index_entry.uniqueId offset");
_Static_assert(offsetof(struct game_index_entry, nodeInstance) == 0x1C, "game_index_entry.nodeInstance offset");
_Static_assert(offsetof(struct game_index_entry, text)         == 0x20, "game_index_entry header must be 32 bytes");

/**
 * @brief Live hyperlink (72 bytes, Link.c lines 356 and 413), on slnk_TrackList3_6599D0.
 *
 * The parser fills indexEntry, the text span [textStart, textEnd), the two
 * colours and the owner id; rects / rectCount are recorded by the render hook
 * (@ref slnk_AnimresRenderHook_4F2265) and read by the hit test
 * (@ref slnk_HitTest_4F1FC1), which also owns bit 0 of @c flags.
 *
 * Original: slnk_link_entry.
 */
struct slnk_link_entry {
    struct list_node         node;        /**< +0x00 list node */
    struct rect_xywh         rects[2];    /**< +0x08 screen hotspots (at most 2, one per drawn line) */
    struct game_index_entry *indexEntry;  /**< +0x28 index entry (keyword or "user") */
    int                      rectCount;   /**< +0x2C number of valid rects; 0 = not hit-testable */
    int                      flags;       /**< +0x30 bit 0 = mouse over the link (color2 is drawn) */
    char                    *textStart;   /**< +0x34 first source byte of the link text */
    char                    *textEnd;     /**< +0x38 one past the last source byte */
    struct hal_color_rgba    color1;      /**< +0x3C normal colour */
    struct hal_color_rgba    color2;      /**< +0x40 hover colour */
    int                      uniqueId;    /**< +0x44 owner id */
};
_Static_assert(sizeof(struct slnk_link_entry) == 72, "slnk_link_entry must be 72 bytes");
_Static_assert(offsetof(struct slnk_link_entry, node)       == 0x00, "slnk_link_entry.node offset");
_Static_assert(offsetof(struct slnk_link_entry, rects)      == 0x08, "slnk_link_entry.rects offset");
_Static_assert(offsetof(struct slnk_link_entry, indexEntry) == 0x28, "slnk_link_entry.indexEntry offset");
_Static_assert(offsetof(struct slnk_link_entry, rectCount)  == 0x2C, "slnk_link_entry.rectCount offset");
_Static_assert(offsetof(struct slnk_link_entry, flags)      == 0x30, "slnk_link_entry.flags offset");
_Static_assert(offsetof(struct slnk_link_entry, textStart)  == 0x34, "slnk_link_entry.textStart offset");
_Static_assert(offsetof(struct slnk_link_entry, textEnd)    == 0x38, "slnk_link_entry.textEnd offset");
_Static_assert(offsetof(struct slnk_link_entry, color1)     == 0x3C, "slnk_link_entry.color1 offset");
_Static_assert(offsetof(struct slnk_link_entry, color2)     == 0x40, "slnk_link_entry.color2 offset");
_Static_assert(offsetof(struct slnk_link_entry, uniqueId)   == 0x44, "slnk_link_entry.uniqueId offset");

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

/** @brief LECMODULE=swe_link vtable. Original: slnk_ModuleVtable_60E8D8. */
extern struct lec_module_vtable      slnk_ModuleVtable_60E8D8;
/** @brief DEBUG=swe_link_debug vtable. Original: slnk_DebugVtable_60E8E8. */
extern struct insane_debug_vtable    slnk_DebugVtable_60E8E8;
/** @brief ANIMRES=swe_link_text: copy of insane_AnimRes_708664 with Render and
 *  GetFrameWidth hooked (filled at Startup). Original: slnk_AnimresVtable_6599B0. */
extern struct insane_animres_vtable  slnk_AnimresVtable_6599B0;
/** @brief LecShare registry and module parameter stored at Init. */
extern struct lec_share             *slnk_Share_6599E0;
extern void                         *slnk_Config_6599F8;

/** @brief Keyword index entries. */
extern struct list_head slnk_TrackList1_6599E8;
/** @brief "user" index entries of explicit links. */
extern struct list_head slnk_TrackList2_669A00;
/** @brief Live links (struct slnk_link_entry). */
extern struct list_head slnk_TrackList3_6599D0;

/**
 * @brief 64 KB two-character fast-reject table of the keyword index, indexed
 *        by (first byte << 8) | second byte; non-zero = some keyword starts so.
 */
extern char slnk_KeywordLookup_659A00[65536];

/** @brief Last owner id handed out (slnk_AllocUniqueId_4F1E90). */
extern int slnk_NextUniqueId_669A14;
/** @brief Owner id of the link under the mouse (last slnk_HitTest_4F1FC1), 0 = none. */
extern int slnk_CurrentLinkId_669A18;
/** @brief 1 when the last slnk_HitTest_4F1FC1 hit a different link than the one before. */
extern int slnk_CurrentLinkParam_669A1C;

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief LECMODULE Init of swe_link: registers LECMODULE, ANIMRES and DEBUG.
 * @param share LecShare service registry.
 * @param param Module parameter, stored unchanged.
 * @return Always 0.
 */
int __cdecl slnk_Init_4F1370(struct lec_share *share, void *param);

/**
 * @brief LECMODULE Shutdown of swe_link: unregisters DEBUG, LECMODULE and ANIMRES.
 * @return Result of the last UnregisterService call.
 */
int __cdecl slnk_Shutdown_4F13C6(void);

/**
 * @brief LECMODULE Startup of swe_link: builds the hooked ANIMRES copy and initialises the three lists.
 * @return 0, or -1 when insane_AnimRes_708664 already is the swe_link copy.
 */
int __cdecl slnk_Startup_4F13FD(void);

/**
 * @brief LECMODULE Cleanup of swe_link: frees all links and the keyword index.
 */
void __cdecl slnk_Cleanup_4F1476(void);

/* ------------------------------------------------------------------ */
/*  Index and links.                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocates an index entry with inline value and key strings and inserts it after the list head.
 * @param list Index list (TrackList1 or TrackList2).
 * @param outEntry Receives the entry.
 * @param value Value text.
 * @param valueLen Value length.
 * @param key Key text.
 * @param keyLen Key length.
 * @return 0, or -1 when the allocation failed.
 *
 * Original: Link.c
 */
int __cdecl slnk_AddIndexEntry_4F1485(struct list_head *list, struct game_index_entry **outEntry,
                                      char *value, size_t valueLen, char *key, size_t keyLen);

/**
 * @brief Loads a keyword index file into TrackList1 and slnk_KeywordLookup_659A00.
 * @param path Directory prefix.
 * @param fileName Index file name.
 * @return 0, or -1 when the file cannot be opened.
 */
int __cdecl slnk_LoadIndexFile_4F1564(const char *path, const char *fileName);

/**
 * @brief Frees all links, zeroes slnk_KeywordLookup_659A00 and frees the keyword index.
 *
 * Original: Link.c
 */
void __cdecl slnk_ClearIndex_4F19AB(void);

/**
 * @brief Frees every live link (TrackList3) and every explicit-link index entry (TrackList2).
 *
 * Original: Link.c
 */
void __cdecl slnk_FreeAllLinks_4F1A14(void);

/**
 * @brief Registers the explicit (@c <KEY@VISIBLE>) and keyword links of a page text.
 * @param text Page text, modified in place (markup bytes become CR).
 * @param color1 Normal link colour.
 * @param color2 Hover link colour.
 * @param uniqueId Owner id (slnk_AllocUniqueId_4F1E90).
 * @param nodeInstance Node instance stored in the explicit-link index entries.
 * @return Always 0.
 *
 * Original: Link.c
 */
int __cdecl slnk_ParseTextLinks_4F1AAE(char *text, struct hal_color_rgba color1,
                                       struct hal_color_rgba color2, int uniqueId,
                                       int nodeInstance);

/**
 * @brief Adds one explicit link: a "user" index entry (TrackList2) plus a live link (TrackList3).
 * @param textStart First byte of the link text.
 * @param textLength Link text length.
 * @param key Key text (returned by slnk_HitTest_4F1FC1).
 * @param keyLen Key length.
 * @param color1 Normal link colour.
 * @param color2 Hover link colour.
 * @param uniqueId Owner id.
 * @param nodeInstance Node instance returned through slnk_HitTest_4F1FC1.
 * @return Always 0.
 *
 * Original: Link.c
 */
int __cdecl slnk_AddExplicitLink_4F1DA8(char *textStart, int textLength, char *key, size_t keyLen,
                                        struct hal_color_rgba color1, struct hal_color_rgba color2,
                                        int uniqueId, int nodeInstance);

/**
 * @brief Returns the next owner id (++slnk_NextUniqueId_669A14; the first call returns 1).
 * @return New owner id.
 */
int __cdecl slnk_AllocUniqueId_4F1E90(void);

/**
 * @brief Frees the explicit-link index entries and the live links of one owner id.
 * @param uniqueId Owner id.
 *
 * Original: Link.c
 */
void __cdecl slnk_FreeUniqueId_4F1EA7(int uniqueId);

/**
 * @brief Clears the hotspot count of every link of one owner id (frees nothing).
 * @param uniqueId Owner id.
 */
void __cdecl slnk_FreeLinksForId_4F1F87(int uniqueId);

/**
 * @brief Hit-tests the mouse against the hotspot rects of the live links.
 * @param mouseX Mouse x.
 * @param mouseY Mouse y.
 * @param outNodeInstance Receives the hit link's node instance, may be NULL.
 * @return Key string of the hit link, or NULL.
 */
char *__cdecl slnk_HitTest_4F1FC1(int mouseX, int mouseY, int *outNodeInstance);

/**
 * @brief Returns the owner id of the link under the mouse (last slnk_HitTest_4F1FC1).
 * @param outIsNewHit Receives slnk_CurrentLinkParam_669A1C, may be NULL.
 * @return slnk_CurrentLinkId_669A18 (0 = none).
 */
int __cdecl slnk_GetCurrentLinkId_4F220A(int *outIsNewHit);

/* ------------------------------------------------------------------ */
/*  ANIMRES hooks.                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief ANIMRES.GetFrameWidth hook: frames '[' and ']' have no width in fonts with more than 256
 *        frames.
 * @param resource ANIMRES handle.
 * @param frameType Frame index.
 * @return Frame width.
 */
int __cdecl slnk_AnimresGetFrameWidthHook_4F2225(void *resource, int frameType);

/**
 * @brief ANIMRES.Render hook: draws a glyph, records and underlines hyperlinks.
 * @param resource ANIMRES handle of the font.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle, NULL = whole bitmap.
 * @param penX Glyph x.
 * @param penY Glyph y.
 * @param colorKey Glyph colour.
 * @param unused Passed through to the original Render.
 * @param frameIndex Glyph frame.
 * @param blitMode Blit mode, passed through.
 * @param srcCharPtr Address of the glyph's source byte (NULL from text_DrawChar).
 * @return Always 0.
 */
int __cdecl slnk_AnimresRenderHook_4F2265(void *resource, struct insane_bitmap *bitmap,
                                          struct rect_xywh *clipRect, int penX, int penY,
                                          unsigned int colorKey, int unused, int frameIndex,
                                          int blitMode, char *srcCharPtr);

/* ------------------------------------------------------------------ */
/*  DEBUG service.                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief DEBUG GetInfo: 0 = name, 1 = short, 2 = long description.
 * @param cmd Info selector.
 * @return String, or "" for other values.
 */
char *__cdecl slnk_DebugQuery_4F265A(int cmd);

/**
 * @brief DEBUG SetFlags: stores slnk_DebugFlags_669A10 (0xC0000000 enables the HitTest "Local Links"
 *        dump).
 * @param flags New debug flags.
 * @return flags.
 */
int __cdecl slnk_dbg_SetFlags_4F2696(int flags);

/**
 * @brief DEBUG GetFlags: returns slnk_DebugFlags_669A10.
 * @return Current debug flags.
 */
int __cdecl slnk_dbg_GetFlags_4F26A3(void);

#ifdef __cplusplus
}
#endif
