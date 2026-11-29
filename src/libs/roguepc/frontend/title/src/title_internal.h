/**
 * @file title_internal.h
 * @brief Internal declarations of the title module (front-end menus,
 *        carousel, ring, credits, tally, high scores, medal helpers).
 *
 * Collects the title-owned types and data globals (title_globals.c), the
 * prototypes of the title functions shared between its source files, and
 * declarations of cross-module data / functions that have no public
 * header in their owning library yet.
 *
 * Original source file: title.c (binary).
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "title/title_menu.h"
#include "hal/types.h"            /* struct hal_color_rgba */
#include "hal/view.h"            /* struct hal_scene_view, struct hal_scene_node */
#include "hal/lighting.h"        /* struct hal_light_node (tally light presets) */
#include "math/types.h"          /* struct math_matrix4x3, struct math_vec3 */
#include "layers/types.h"        /* struct layer (title_slider sub-layers) */
#include "backdrop/types.h"      /* struct backdrop_shadow_info (title_slider) */
#include "audio/audio.h"         /* audio_* song/instrument API (audio.lib) */
#include "snd/snd.h"             /* snd_SendCommand_5933DA + CC-ramp volume API */
#include "game/settings.h"       /* game options / volumes / message + rank globals */
#include "game/game_mission_infra.h" /* loadsave_GetSaveSlot_43B145, high-score helpers */
#include "object/object_types.h" /* hob_*, object_*, hal_object, hal_scene_view */
#include "object/object.h"       /* object_* model / instance / part API */
#include "shadows/shadows_types.h" /* hal_scene_node */
#include "sfxHolger/sfxHolger_types.h" /* sfxHolger_glow_anim */
#include "craftFx/craftFx.h"    /* craftFx_* glow / vapor emitter API */

struct layer;
struct backdrop;
struct layers_pool;
struct game_high_score;
struct object_part;
struct hob_node;
struct hob_object;
struct hal_cache_ref;

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Title-owned aggregate layouts touched by the orchestrator.         */
/*  Verbatim from Rogue Squadron.EXE_types.h (typelib 895/896/897/905);*/
/*  only the fields the orchestrator dereferences are named, the rest  */
/*  are byte-accurate padding so sizeof + offsets match the binary.    */
/* ------------------------------------------------------------------ */

/* hal_scene_node: shadows/shadows_types.h (guarded HAL mirror shared with
 * particle.lib); hob_* / object_* / hal_object: object/object_types.h. */


/* title_flyby_craft (16 B) -- one row of the fly-by craft template table
 * at 0x5F3290 (18 rows). The stepper indexes modelPath via title_FlybyCraftTable_5F3290[4*i],
 * modelName via off_5F3294[4*i], scale via flt_5F3298[4*i] and yOffset via
 * flt_5F329C[4*i] -- i.e. this struct at a 16-byte stride. */
struct title_flyby_craft {
    const char *modelPath; /**< +0x00 (title_FlybyCraftTable_5F3290) -- full HOB model path (preload key). */
    const char *modelName; /**< +0x04 (off_5F3294) -- registered model name (instance key). */
    float       scale;     /**< +0x08 (flt_5F3298). */
    float       yOffset;   /**< +0x0C (flt_5F329C). */
};
_Static_assert(sizeof(struct title_flyby_craft) == 16, "title_flyby_craft must be 16 bytes");

/* title_scene_view (76 B, 0x6497A8) -- the decorative fly-by scene view.
 * NOT a canonical hal_scene_view: the camera transform occupies +0x18
 * (where hal_scene_view keeps centerX/centerY/fov -- exactly the
 * three slots sfxHolger_RenderGlowAnchor_481D18 reads as the camera
 * origin). It is passed to that renderer cast to hal_scene_view*. */
struct title_scene_view {
    struct hal_scene_node *sceneRoot;   /**< +0x00. */
    int                   *lightList[4];/**< +0x04 (dword_6497AC[0..3]). */
    char                   _pad14[4];   /**< +0x14. */
    struct math_matrix4x3  cameraXform; /**< +0x18 (title_CameraOrigin_6497C0, 48 B). */
    struct hal_cache_ref  *cacheRefPtr; /**< +0x48 (title_SceneCacheRefPtr_6497F0). */
};
_Static_assert(sizeof(struct title_scene_view) == 76, "title_scene_view must be 76 bytes");
_Static_assert(offsetof(struct title_scene_view, sceneRoot) == 0x00, "sceneRoot");
_Static_assert(offsetof(struct title_scene_view, lightList) == 0x04, "lightList");
_Static_assert(offsetof(struct title_scene_view, _pad14) == 0x14, "_pad14");
_Static_assert(offsetof(struct title_scene_view, cameraXform) == 0x18, "cameraXform");
_Static_assert(offsetof(struct title_scene_view, cacheRefPtr) == 0x48, "cacheRefPtr");

/* title_glyph_quad (typelib 895) -- one quad in the secondary mesh.
 * 52 B; verbatim from Rogue Squadron.EXE_types.h. UVs are Q4.12. */
struct title_glyph_quad {
    int                   materialId;   /**< +0x00. */
    int                   packedFlags;  /**< +0x04. */
    unsigned int          packedAttr;   /**< +0x08. */
    int16_t               vertIndex[4]; /**< +0x0C. */
    int16_t               uv[4][2];     /**< +0x14. */
    struct hal_color_rgba colors[4];    /**< +0x24. */
};
_Static_assert(sizeof(struct title_glyph_quad) == 52, "title_glyph_quad must be 52 bytes");

/* title_text_mesh (typelib 896) -- the 48-quad scratch mesh used as the
 * swap-state secondary (4964 B / 0x1364). It carries its own scene node
 * (+0x04) whose render list is the embedded HAL object (+0x50). */
struct title_text_mesh {
    int16_t                 quadCount;     /**< +0x00. */
    char                    _pad02[2];     /**< +0x02. */
    struct hal_scene_node   node;          /**< +0x04 scene node (transform at +0x20). */
    struct hal_object       object;        /**< +0x50 HAL object drawn by node. */
    char                    _unk_94[8];    /**< +0x94 mesh-group block (object.meshGroupList). */
    struct title_glyph_quad *entryArray;   /**< +0x9C. */
    int                     entryCount;    /**< +0xA0. */
    struct title_glyph_quad entries[48];   /**< +0xA4. */
    struct math_vec3        vertexPositions[192]; /**< +0xA64 glyph vertices. */
};
_Static_assert(sizeof(struct title_text_mesh) == 4964, "title_text_mesh must be 4964 bytes");
_Static_assert(offsetof(struct title_text_mesh, quadCount) == 0x00, "quadCount");
_Static_assert(offsetof(struct title_text_mesh, _pad02) == 0x02, "_pad02");
_Static_assert(offsetof(struct title_text_mesh, node) == 0x04, "node");
_Static_assert(offsetof(struct title_text_mesh, object) == 0x50, "object");
_Static_assert(offsetof(struct title_text_mesh, _unk_94) == 0x94, "_unk_94");
_Static_assert(offsetof(struct title_text_mesh, entryArray) == 0x9C, "entryArray");
_Static_assert(offsetof(struct title_text_mesh, entryCount) == 0xA0, "entryCount");
_Static_assert(offsetof(struct title_text_mesh, entries) == 0xA4, "entries");
_Static_assert(offsetof(struct title_text_mesh, vertexPositions) == 0xA64, "vertexPositions");

/* title_swap_state (typelib 897) -- 24-byte tile-grid morph state. */
struct title_swap_state {
    float                  t;          /**< +0x00. */
    struct backdrop       *meshA;      /**< +0x04. */
    struct backdrop       *meshB;      /**< +0x08. */
    uint8_t                direction;  /**< +0x0C. */
    char                   _pad0D[3];  /**< +0x0D. */
    int                    cursor;     /**< +0x10. */
    struct title_text_mesh *secondary; /**< +0x14. */
};
_Static_assert(sizeof(struct title_swap_state) == 24, "title_swap_state must be 24 bytes");

/* title_glyph_quad_primary (typelib 898) -- one quad in the ring's
 * primary mesh. 56 B; same prefix as title_glyph_quad plus a glyphIndex
 * tail. Verbatim from Rogue Squadron.EXE_types.h. */
struct title_glyph_quad_primary {
    int                   materialId;   /**< +0x00. */
    int                   packedFlags;  /**< +0x04. */
    unsigned int          packedAttr;   /**< +0x08. */
    int16_t               vertIndex[4]; /**< +0x0C. */
    int16_t               uv[4][2];     /**< +0x14. */
    struct hal_color_rgba colors[4];    /**< +0x24. */
    int16_t               glyphIndex;   /**< +0x34. */
    char                  _pad36[2];    /**< +0x36. */
};
_Static_assert(sizeof(struct title_glyph_quad_primary) == 56, "title_glyph_quad_primary must be 56 bytes");

/* title_text_mesh_primary (typelib 899) -- the 3D rotating-text ring mesh
 * (29 glyphs, 5332 B / 0x14D4): a front and a back scene node (front
 * faces / back faces), each drawing its own embedded HAL object, plus the
 * glyph geometry and the ring animation parameters. */
struct title_text_mesh_primary {
    struct hal_scene_node frontNode;                     /**< +0x00. */
    struct hal_scene_node backNode;                      /**< +0x4C. */
    struct hal_object     frontObject;                   /**< +0x98. */
    struct hal_object     backObject;                    /**< +0xDC. */
    char  _unk_120[8];                                   /**< +0x120 front mesh-group block. */
    struct title_glyph_quad_primary *frontEntriesMirror; /**< +0x128. */
    int   frontCountMirror;                              /**< +0x12C. */
    char  _unk_130[8];                                   /**< +0x130 back mesh-group block. */
    struct title_glyph_quad_primary *backEntriesMirror;  /**< +0x138. */
    int   backCountMirror;                               /**< +0x13C. */
    struct title_glyph_quad_primary entriesFront[29];    /**< +0x140. */
    struct title_glyph_quad_primary entriesBack[29];     /**< +0x798. */
    struct math_vec3 vertexPositions[116];               /**< +0xDF0. */
    struct math_vec3 glyphNormals[29];                   /**< +0x1360. */
    float angVelocity;                                   /**< +0x14BC. */
    float ringAngle;                                     /**< +0x14C0. */
    float highlightPhase;                                /**< +0x14C4. */
    float scale;                                         /**< +0x14C8. */
    float tz;                                            /**< +0x14CC. */
    uint8_t selectedGlyph;                               /**< +0x14D0. */
    char  _pad_tail_15[3];                               /**< +0x14D1. */
};
_Static_assert(sizeof(struct title_text_mesh_primary) == 5332, "title_text_mesh_primary must be 5332 bytes");
_Static_assert(offsetof(struct title_text_mesh_primary, frontNode) == 0x0, "frontNode");
_Static_assert(offsetof(struct title_text_mesh_primary, backNode) == 0x4C, "backNode");
_Static_assert(offsetof(struct title_text_mesh_primary, frontObject) == 0x98, "frontObject");
_Static_assert(offsetof(struct title_text_mesh_primary, backObject) == 0xDC, "backObject");
_Static_assert(offsetof(struct title_text_mesh_primary, _unk_120) == 0x120, "_unk_120");
_Static_assert(offsetof(struct title_text_mesh_primary, frontEntriesMirror) == 0x128, "frontEntriesMirror");
_Static_assert(offsetof(struct title_text_mesh_primary, frontCountMirror) == 0x12C, "frontCountMirror");
_Static_assert(offsetof(struct title_text_mesh_primary, _unk_130) == 0x130, "_unk_130");
_Static_assert(offsetof(struct title_text_mesh_primary, backEntriesMirror) == 0x138, "backEntriesMirror");
_Static_assert(offsetof(struct title_text_mesh_primary, backCountMirror) == 0x13C, "backCountMirror");
_Static_assert(offsetof(struct title_text_mesh_primary, entriesFront) == 0x140, "entriesFront");
_Static_assert(offsetof(struct title_text_mesh_primary, entriesBack) == 0x798, "entriesBack");
_Static_assert(offsetof(struct title_text_mesh_primary, vertexPositions) == 0xDF0, "vertexPositions");
_Static_assert(offsetof(struct title_text_mesh_primary, glyphNormals) == 0x1360, "glyphNormals");
_Static_assert(offsetof(struct title_text_mesh_primary, angVelocity) == 0x14BC, "angVelocity");
_Static_assert(offsetof(struct title_text_mesh_primary, ringAngle) == 0x14C0, "ringAngle");
_Static_assert(offsetof(struct title_text_mesh_primary, highlightPhase) == 0x14C4, "highlightPhase");
_Static_assert(offsetof(struct title_text_mesh_primary, scale) == 0x14C8, "scale");
_Static_assert(offsetof(struct title_text_mesh_primary, tz) == 0x14CC, "tz");
_Static_assert(offsetof(struct title_text_mesh_primary, selectedGlyph) == 0x14D0, "selectedGlyph");
_Static_assert(offsetof(struct title_text_mesh_primary, _pad_tail_15) == 0x14D1, "_pad_tail_15");

/* title_slider (typelib 900) -- the volume-slider widget: a knob
 * (foreground) + track (background) layer pair sharing one atlas plus
 * an embedded drop-shadow record. 120 B (0x78); verbatim from
 * Rogue Squadron.EXE_types.h. */
struct title_slider {
    struct layer                foreground;  /**< +0x00. */
    struct layer                background;  /**< +0x30. */
    struct backdrop_shadow_info shadow;      /**< +0x60. */
    char                        flag_74;     /**< +0x74. */
    char                        _pad75[3];   /**< +0x75. */
};
_Static_assert(sizeof(struct title_slider) == 120, "title_slider must be 120 bytes");

/* title_save_panel (typelib 905) -- one carousel save slot, 72 B. */
struct title_save_panel {
    struct backdrop       *backdrop;     /**< +0x00 panel backdrop (logo tiles). */
    int16_t                screenX;      /**< +0x04. */
    int16_t                screenY;      /**< +0x06. */
    float                  depthScale;   /**< +0x08 carousel depth scale. */
    struct game_save_slot *saveData;     /**< +0x0C slot record, NULL when empty. */
    char                   name[4];      /**< +0x10 three-letter label. */
    uint8_t                rankIndex;    /**< +0x14 rank string index (text 146 + i). */
    uint8_t                isEmptySlot;  /**< +0x15. */
    uint8_t                loadedFlag;   /**< +0x16. */
    char                   _pad_17;      /**< +0x17. */
    float                  animScale;    /**< +0x18. */
    float                  fadeAlpha;    /**< +0x1C. */
    uint8_t                loadId;       /**< +0x20 resource-thread request id. */
    char                   loadName[32]; /**< +0x21 backdrop stem being loaded. */
    uint8_t                loadState;    /**< +0x41 0 idle .. 4 requested. */
    char                   _unk_42[2];   /**< +0x42. */
    float                  logoRotation; /**< +0x44 rebel-logo spin angle (degrees). */
};
_Static_assert(sizeof(struct title_save_panel) == 72, "title_save_panel must be 72 bytes");
_Static_assert(offsetof(struct title_save_panel, backdrop) == 0x00, "title_save_panel.backdrop");
_Static_assert(offsetof(struct title_save_panel, screenX) == 0x04, "title_save_panel.screenX");
_Static_assert(offsetof(struct title_save_panel, screenY) == 0x06, "title_save_panel.screenY");
_Static_assert(offsetof(struct title_save_panel, depthScale) == 0x08, "title_save_panel.depthScale");
_Static_assert(offsetof(struct title_save_panel, saveData) == 0x0C, "title_save_panel.saveData");
_Static_assert(offsetof(struct title_save_panel, name) == 0x10, "title_save_panel.name");
_Static_assert(offsetof(struct title_save_panel, rankIndex) == 0x14, "title_save_panel.rankIndex");
_Static_assert(offsetof(struct title_save_panel, isEmptySlot) == 0x15, "title_save_panel.isEmptySlot");
_Static_assert(offsetof(struct title_save_panel, loadedFlag) == 0x16, "title_save_panel.loadedFlag");
_Static_assert(offsetof(struct title_save_panel, _pad_17) == 0x17, "title_save_panel._pad_17");
_Static_assert(offsetof(struct title_save_panel, animScale) == 0x18, "title_save_panel.animScale");
_Static_assert(offsetof(struct title_save_panel, fadeAlpha) == 0x1C, "title_save_panel.fadeAlpha");
_Static_assert(offsetof(struct title_save_panel, loadId) == 0x20, "title_save_panel.loadId");
_Static_assert(offsetof(struct title_save_panel, loadName) == 0x21, "title_save_panel.loadName");
_Static_assert(offsetof(struct title_save_panel, loadState) == 0x41, "title_save_panel.loadState");
_Static_assert(offsetof(struct title_save_panel, _unk_42) == 0x42, "title_save_panel._unk_42");
_Static_assert(offsetof(struct title_save_panel, logoRotation) == 0x44, "title_save_panel.logoRotation");

/* ------------------------------------------------------------------ */
/*  title_pilot_bio (typelib index 903) -- consumed by case 8 + the    */
/*  option-entry table walk in title_AppendOptionEntries_452006.       */
/* ------------------------------------------------------------------ */

struct title_pilot_bio {
    uint16_t nameStringId;   /**< +0x00. */
    char     _unk_02[2];     /**< +0x02. */
    char    *portraitPath;   /**< +0x04. */
    uint16_t portraitWidth;  /**< +0x08. */
    uint16_t portraitHeight; /**< +0x0A. */
    int16_t  viewportX;      /**< +0x0C. */
    int16_t  viewportY;      /**< +0x0E. */
    int16_t  pageOffsetX;    /**< +0x10. */
    uint16_t bioStringId;    /**< +0x12. */
    uint16_t textXBase;      /**< +0x14. */
    uint16_t maxLineIndex;   /**< +0x16. */
    char     scriptData[12]; /**< +0x18. */
};
_Static_assert(sizeof(struct title_pilot_bio) == 36, "title_pilot_bio must be 36 bytes");

/* title_option_record -- one row of the options-page table at 0x5F2AC0
 * (7 rows). A row is shown on page `page` when `lang` matches the
 * caller's filter; `isGlobal` selects game_Options_704240 (1) or the
 * per-controller loadsave_Flags_70423C bank (0) as the home of `bit`;
 * the label is `onStr` when the bit is set, `offStr` otherwise. */
struct title_option_record {
    uint16_t offStr;    /**< +0x00 label string id, bit clear. */
    uint16_t onStr;     /**< +0x02 label string id, bit set. */
    uint8_t  isGlobal;  /**< +0x04 1 = game_Options_704240, 0 = loadsave_Flags_70423C[ctrl]. */
    uint8_t  _pad05;    /**< +0x05. */
    uint16_t bit;       /**< +0x06 bit index in the selected flag word. */
    uint16_t page;      /**< +0x08 option page id. */
    uint8_t  _pad0A;    /**< +0x0A. */
    uint8_t  lang;      /**< +0x0B filter key compared with the caller's language byte. */
};
_Static_assert(sizeof(struct title_option_record) == 12, "title_option_record must be 12 bytes");
_Static_assert(offsetof(struct title_option_record, offStr) == 0x00, "offStr");
_Static_assert(offsetof(struct title_option_record, onStr) == 0x02, "onStr");
_Static_assert(offsetof(struct title_option_record, isGlobal) == 0x04, "isGlobal");
_Static_assert(offsetof(struct title_option_record, _pad05) == 0x05, "_pad05");
_Static_assert(offsetof(struct title_option_record, bit) == 0x06, "bit");
_Static_assert(offsetof(struct title_option_record, page) == 0x08, "page");
_Static_assert(offsetof(struct title_option_record, _pad0A) == 0x0A, "_pad0A");
_Static_assert(offsetof(struct title_option_record, lang) == 0x0B, "lang");

/* title_music_track -- one concert-hall track (0x5F2F28, 62 rows). The
 * walk ends at the row whose name is an empty string (first byte 0). */
struct title_music_track {
    const char *name;    /**< +0x00 track title. */
    int         songId;  /**< +0x04 song id. */
};
_Static_assert(sizeof(struct title_music_track) == 8, "title_music_track must be 8 bytes");
_Static_assert(offsetof(struct title_music_track, name) == 0, "name");
_Static_assert(offsetof(struct title_music_track, songId) == 4, "songId");

/* ------------------------------------------------------------------ */
/*  Screen typedefs (verbatim from Rogue Squadron.EXE_types.h).         */
/*  Mission-stats + decoded medal requirement (medal helper inputs),   */
/*  the credits-scroller widget, the high-score record, and the credits */
/*  music EQ-param block.                                              */
/* ------------------------------------------------------------------ */

/* mission_run_stats (typelib 1362) -- completed-run statistics record
 * consumed by the medal-compute helpers + the tally renderer: game/level_state.h. */

/* medal_requirement_decoded (typelib 1365) -- decoded per-tier medal
 * threshold scratch record produced by medals_GetRequirement_43E124. */
struct medal_requirement_decoded {
    int      completionTimeSec;  /**< +0x00. */
    int16_t  enemiesDestroyed;   /**< +0x04. */
    uint8_t  accuracyPercent;    /**< +0x06. */
    uint8_t  friendlySaves;      /**< +0x07. */
    uint8_t  bonusesCollected;   /**< +0x08. */
    uint8_t  _pad9[3];           /**< +0x09. */
};
_Static_assert(sizeof(struct medal_requirement_decoded) == 12, "medal_requirement_decoded must be 12 bytes");

/* title_credits (typelib 901) -- the credits-scroller widget state.
 * buffers[0] / buffers[1] are the 4 KB left / right column buffers of
 * the continuous-scroll section, buffers[2..15] the 128 B centred cells. */
struct title_credits {
    const char *cursor;        /**< +0x00 script read cursor. */
    const char *baseScript;    /**< +0x04 script restart point. */
    float       holdTimer;     /**< +0x08 page hold time left (seconds). */
    float       fade;          /**< +0x0C page fade 0..1. */
    int         visibilityMask;/**< +0x10 font slot 9 layers in use. */
    uint8_t     state;         /**< +0x14 scroller state 0..4. */
    char        scrollMode;    /**< +0x15 1 = continuous-scroll section pending. */
    char        _pad16[2];     /**< +0x16. */
    char       *buffers[16];   /**< +0x18 per-layer text buffers. */
    float       scrollOffset;  /**< +0x58 continuous-scroll position (float accumulator). */
    float       scrollSpeed;   /**< +0x5C scroll speed (units per second). */
    char        endAfterHold;  /**< +0x60 1 = the roll ends after this page's hold. */
    char        _pad61[3];     /**< +0x61. */
};
_Static_assert(sizeof(struct title_credits) == 100, "title_credits must be 100 bytes");
_Static_assert(offsetof(struct title_credits, cursor) == 0x00, "cursor");
_Static_assert(offsetof(struct title_credits, baseScript) == 0x04, "baseScript");
_Static_assert(offsetof(struct title_credits, holdTimer) == 0x08, "holdTimer");
_Static_assert(offsetof(struct title_credits, fade) == 0x0C, "fade");
_Static_assert(offsetof(struct title_credits, visibilityMask) == 0x10, "visibilityMask");
_Static_assert(offsetof(struct title_credits, state) == 0x14, "state");
_Static_assert(offsetof(struct title_credits, scrollMode) == 0x15, "scrollMode");
_Static_assert(offsetof(struct title_credits, _pad16) == 0x16, "_pad16");
_Static_assert(offsetof(struct title_credits, buffers) == 0x18, "buffers");
_Static_assert(offsetof(struct title_credits, scrollOffset) == 0x58, "scrollOffset");
_Static_assert(offsetof(struct title_credits, scrollSpeed) == 0x5C, "scrollSpeed");
_Static_assert(offsetof(struct title_credits, endAfterHold) == 0x60, "endAfterHold");
_Static_assert(offsetof(struct title_credits, _pad61) == 0x61, "_pad61");

/* title_eq_params (typelib 1289) -- the credits-music DSP/EQ tuning
 * block submitted to the mixer via snd_Cleanup_593B8D. */
struct title_eq_params {
    uint16_t hardGain0;   /**< +0x00. */
    uint16_t hardGain1;   /**< +0x02. */
    char     _gap_04[14]; /**< +0x04. */
    uint8_t  freqHigh;    /**< +0x12. */
    char     _gap_13[7];  /**< +0x13. */
    uint8_t  hardEnable;  /**< +0x1A. */
    uint8_t  hardCutoff;  /**< +0x1B. */
    uint8_t  softEnable;  /**< +0x1C. */
    char     _pad_1D;     /**< +0x1D. */
    uint16_t softGain0;   /**< +0x1E. */
    uint16_t softGain1;   /**< +0x20. */
    uint16_t softGain2;   /**< +0x22. */
    uint16_t softGain3;   /**< +0x24. */
};
_Static_assert(sizeof(struct title_eq_params) == 38, "title_eq_params must be 38 bytes");

/* game_high_score (26 B): game/settings.h. */

/* ------------------------------------------------------------------ */
/*  title-owned UI palette + scratch (defined in title_globals.c)      */
/* ------------------------------------------------------------------ */

extern struct hal_color_rgba title_Color_5F29B8;       /**< Drop-shadow black. */
extern struct hal_color_rgba app_CopyrightColor_5F29BC; /**< Copyright text colour. */
extern struct hal_color_rgba ui_PromptColor_5F29C4;    /**< Prompt amber. */
extern struct hal_color_rgba title_Color_5F29C8;       /**< Entry gold. */
extern struct hal_color_rgba title_Color_5F29C0;       /**< Secondary-mesh white. */
extern struct hal_color_rgba title_FrontColor0_5F29CC; /**< Ring front-face vertex colour 0. */
extern struct hal_color_rgba title_FrontColor1_5F29D0; /**< Ring front-face vertex colour 1. */

extern struct title_pilot_bio     title_PilotBios_5F29E8[6];  /**< Pilot biographies (0x5F29E8). */
extern struct title_option_record title_OptionTable_5F2AC0[7]; /**< Options-page table (0x5F2AC0). */
extern uint16_t               title_LanguageNameIds_5F2B18[5];
extern struct title_music_track title_MusicTracks_5F2F28[62];   /**< Concert-hall track table (0x5F2F28). */
extern char title_EmptyStr_64AADC[4];                            /**< "" -- name of the terminating track row. */
extern char MAY_THE_FORCE_BE_WITH_YOU_5F4030[30];                /**< Writable concert-hall label (0x5F4030). */

extern char     title_PasscodeDigits_5F4014[9];        /**< Mutable "--------" passcode buffer. */
extern char     title_Buffer_64A9A8[32];
extern char     title_PageTitleBuffer_649280[96];
extern char     title_BackdropStayBright_6493E8;
extern uint16_t title_RebelLogoMatId_64A974;

extern char title_CurrentPilot_649804;
extern char title_MusicCursor_649854;
extern char title_BioDirection_64A470;

/* ------------------------------------------------------------------ */
/*  cross-module data the menu core reads (faithful externs)           */
/* ------------------------------------------------------------------ */

#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */

/* ------------------------------------------------------------------ */
/*  Widget globals + state (title_globals.c)                           */
/* ------------------------------------------------------------------ */

extern struct title_slider *title_Slider_649278;   /**< Active slider widget. */

/* Ring light preset (0x5F2D08) -- a single 88 B hal_light_node. Defined in
 * title_globals.c; installed into view->lightList by title_StepRing_454F92,
 * which rewrites worldPos + colourRGB + attenRange each frame. */
extern struct hal_light_node title_RingLight_5F2D08;

/* Layered-overlay model instance (0x64A96C). Nothing in the binary writes
 * it; it stays NULL (zero at load). */
extern struct object_instance_hdr *title_OverlayModel_64A96C;

/* Widget functions (title_widgets.c / title_ring.c). */
struct title_text_mesh   *title_AllocSecondaryMesh_4533A8(void);
void                      title_BuildSwapGeometry_453549(struct title_swap_state *swap);
struct title_slider      *title_AllocSlider_456C96(struct backdrop *atlas, int16_t x, int16_t y);
void                      title_RenderMedalCounts_44FE79(const uint8_t *medalCounts);
void                      title_PlaceRingGlyph_454D04(struct title_text_mesh_primary *tl,
                                                      uint8_t glyphIdx, float scale);
void                      title_SetRingAlpha_455909(struct title_text_mesh_primary *tl, float alpha);
void                      title_RenderLayeredOverlay_455693(struct hal_scene_view *view, float alpha);

/* ------------------------------------------------------------------ */
/*  Pilot-bio / save-carousel / control-preset helpers                 */
/* ------------------------------------------------------------------ */

char    title_GetPilotBioCount_43D2E0(uint8_t levelUnlocked);
char    title_RefreshSavePanelLabels_44FAAF(struct title_menu_state *menuState);
int16_t title_LineStartCallback_4548E0(int16_t lineIndex);
void    title_FormatControlPresetTitle_45D070(char *buffer);

/* Front-end text lookup (text.lib) and the rank-name helper. */
char *text_GetString_48CD2A(int stringId);
char *title_GetRankString_45B1DC(int rankIndex);

/* ------------------------------------------------------------------ */
/*  title-owned globals consumed by the orchestrator                   */
/*  (defined in title_globals.c). Initial values mirror the on-disk    */
/*  image (0xFF fill = -1 / NaN), overwritten by the orchestrator on   */
/*  the first frame before being read.                                 */
/* ------------------------------------------------------------------ */

extern struct title_text_mesh_primary *title_TL_6493E4;
extern struct hal_scene_node          *title_LogoSceneRoot_64970C;
extern struct layers_pool             *title_GlyphLayerPool_649708;
extern void                           *title_BioGlyphLayer_6493EC;  /* font_glyph_layer * */
extern struct backdrop                *title_LogoBackdrop_6497F8;
extern struct backdrop                *title_HeadBackdrop_64A87C;
extern struct layer                    title_LogoShadowLayer_649808;
extern struct backdrop                *title_HiliteBackdrop_64A958;
extern struct backdrop                *title_NextBackground_64AAC0;
extern struct backdrop                *title_BioPortrait_64A97C;
extern struct backdrop                *title_Background_64A474;
extern unsigned int                    title_MusicVoice_64A47C;
extern void                           *title_TallyScroller_64A960; /* speech_voice_queue * */
extern struct title_save_panel         title_SavePanels_64A880[3];

extern float title_FadeTimer_6497FC;
extern float title_CarouselVelocity_649800;
extern float title_CarouselPhase_64A9C8;
extern float title_HighScoreFadeTo_649C60;
extern float title_HighScoreFadeCur_64A95C;
extern float title_CarouselFadeAlpha_649C68;

extern char title_SwapTrigger_649850;
extern char title_OptionSubPageGate_649C64;
extern char title_SelectedSavePanel_64A9CC;
extern char title_CarouselPageCursor_649C6C;
extern char title_CarouselMidGate_64A968;

extern uint16_t title_MusicSampleCue_5F2B24[2];
extern int16_t  title_MusicSampleCues_5F2E10[4];
extern char    *title_RingChars_5F2D00;

extern float title_SavePageFade_64AAC4;
extern float title_ClearSlotFade_64AAC8;
extern unsigned char title_RenameMenuBuilt_64AACC;
extern unsigned char title_EraseFlowActive_64AAD0;
extern unsigned char title_EraseFadeSkip2_64AAD4;
extern unsigned char title_ClearSlotState_64AAD8;

/* Erase-confirm dialog state machine (title_HandleEraseConfirm_455A08).
 * 0x64AAD8 (title_ClearSlotState in the decomp) aliases the existing
 * title_ClearSlotState_64AAD8 storage above. */
extern char  title_EraseStage_64A964;
extern char  title_EraseState_64A970;
extern float title_EraseFade_649838;

/* Title-screen music DSP/EQ tuning blocks + medal-palette curves. */
extern struct title_eq_params title_AudioPipelineEqParams_64A808;
extern struct title_eq_params title_MenuEqParams_64A980;
/* Tally light-list presets (0x5F2D60 / 0x5F2E18, two 88 B nodes each).
 * Defined in title_globals.c; installed wholesale into view->lightList. */
extern struct hal_light_node title_NoMedalLights_5F2D60[2];
extern struct hal_light_node title_VictoryLights_5F2E18[2];

/* title_RenderRebelLogoTally_4576E9, title_RenderVictoryMedal_457CFE and
 * title_LoadMedalPalette_45807E address members of these nodes directly:
 *
 *   0x5F2DD0 = title_NoMedalLights_5F2D60[1].worldDir
 *   0x5F2D84 = title_NoMedalLights_5F2D60[0].colorR/G/B
 *   0x5F2DDC = title_NoMedalLights_5F2D60[1].colorR/G/B
 *   0x5F2E30 = title_VictoryLights_5F2E18[0].worldDir
 *   0x5F2E3C = title_VictoryLights_5F2E18[0].colorR/G/B
 *   0x5F2E88 = title_VictoryLights_5F2E18[1].worldDir
 *   0x5F2E94 = title_VictoryLights_5F2E18[1].colorR/G/B
 *
 * The storage stays one contiguous 88 B-per-node block, which is what
 * hal_BuildViewportCommands_56D110 memcpy's (0x58 bytes) per node. */

/* ------------------------------------------------------------------ */
/*  Bonus-menu globals (title_globals.c).                              */
/* ------------------------------------------------------------------ */

extern char         title_MusicSelected_649858;
extern struct layer *title_IrisLayer_6493F4;
extern struct hal_scene_node title_FlybyNode_64A830;

/* Fly-by-craft (title_CraftAnimation_45CA82) template table + per-frame
 * scratch globals (defined in title_globals.c). */
extern const struct title_flyby_craft title_FlybyCraftTable_5F3290[18];
extern int                     title_LightListScratch_649790[4];
extern struct title_scene_view title_SceneView_6497A8;
extern struct hal_cache_ref    title_SceneCacheRef_64A9D0;

/* Concert-hall song -> instrument program table (0x5F3118), 94 rows of
 * { u16 songId, u16 program } (the cutscene module's song-program row
 * layout); title_RunBonusMenu_45B880 scans it for the selected song. */
extern uint16_t title_SongPrograms_5F3118[94][2];

/* ------------------------------------------------------------------ */
/*  Front-end layer pool + resource-thread index                       */
/* ------------------------------------------------------------------ */

/* Front-end backdrop-fade layer pool (0x6493F0, title_globals.c) and the
 * resource-thread worker index (0x704FF0, game.lib). */
extern struct layers_pool *layerPool_6493F0;
extern int                 game_ThreadIndex_704FF0;

/* game_ControlPreset_704225 / game_*Volume_70425x: game/settings.h. */

/* ------------------------------------------------------------------ */
/*  Menu orchestrator callees                                          */
/* ------------------------------------------------------------------ */

/* title widgets / scene (title_widgets.c, title_ring.c, title_scene.c,
 * title_menu.c). */
void   title_StartMenuMusic_450348(void);
void   title_InitSavePanels_44F317(void);
struct title_text_mesh_primary *title_AllocPrimaryMesh_454944(void);
void   title_SetupSlider_456BF4(struct layers_pool *pool, uint8_t priority);
struct title_swap_state *title_AllocSwapState_452FA4(void);
int    title_BuildControlPresetScene_453D67(void);
void   title_SetupTitleLogo_44ED23(void);
void   title_InitSwapState_452FE3(struct title_swap_state *swap, int direction,
                                  struct backdrop *meshA, struct backdrop *meshB);
char   title_StepSwapState_453027(struct title_swap_state *swap, float deltaTime);
void   title_PopulateSavePanels_44F0C8(void);
int    title_RefreshControlPresetText_4542EA(int context, uint8_t presetIndex);
void   title_SetRingAnim_454F5B(struct title_text_mesh_primary *tl, float scale, float tz);
void   title_StepCarouselRotation_44F911(struct title_menu_state *menuState, float dt);
void   title_PlaceCarouselPanels_44FB8C(float phase);
void   title_FadeCarouselEntries_44FDA3(float alpha, char applyToPanels, char applyToMenu,
                                        char includeSelected, char excludeOthers);
void   title_LoadSavePanelInstant_44F472(uint8_t panelIndex, const char *name);
uint8_t title_StepRing_454F92(struct hal_scene_view *view, struct title_text_mesh_primary *tl,
                              char controllerIndex, float alpha, float deltaTime,
                              char inputEnabled, int16_t pageFamily, char pulseEnabled);
int16_t title_HandleEraseConfirm_455A08(char reset, int16_t currentPage, float deltaTime,
                                        struct title_menu_state *menuState, float alpha,
                                        char playerIdx);
void   title_BuildSavePanelMenu_452CFD(struct title_menu_state *menuState);
void   title_RefreshOptionEntryLabels_452DB8(struct title_menu_state *menuState, uint8_t controllerIndex);
void   title_HandleCheatEntry_455D62(const char *cheatStr);
void   title_AnimateRebelLogos_4505F2(struct hal_scene_view *unusedView, float t);
void   title_DrawNoControllerWarning_456EE0(char highlight);
void   title_SetMedalCountsAlpha_45005A(float alpha);
void   title_StepSavePanels_44F489(uint8_t panelIndex, const char *loadName, float dt);
void   title_BuildLogoSceneNodes_4503E5(struct hal_scene_node **headLink, float scale,
                                        float rotPhase, float t);
void   title_StepControlPresetScene_454746(void);
void   title_SetupBrandingHeader_44EBB1(struct title_menu_state *menuState, float alpha);
void   title_UpdateSlider_456DDE(struct layers_pool *pool, float alpha, float yPos, uint8_t value);

/* backdrop.lib. */
char backdrop_null_428A94(uint8_t *flagOut);
int  backdrop_IsActive_42895A(void);
void backdrop_CopyTilesFromSlice_427C52(struct backdrop *dst, struct backdrop *src, uint16_t srcStartIdx);
void backdrop_SetPosition_4283A9(struct backdrop *b, int16_t left, int16_t top);

/* hal.lib. */
char hal_FlushPass_56E330(void);


/* snd.lib. */
int  __fastcall snd_KeyOnPageLocked_58EE59(int16_t fxId, uint8_t volume, uint8_t pan);

/* game.lib (game_input.c) button edge state. */
int  input_GetButtonsPressed_43E4BE(uint8_t controllerIndex);
void input_ClearButtonsPressed_43E500(uint8_t controllerIndex, int clearMask);

/* text.lib / game.lib / glide / speech.lib (queue). */
void  text_Init_48CCF2(char *resourceName);
void  text_Shutdown_48CE2C(void);
void  loadsave_InitProfile_43AD75(char *playerName, uint8_t slotIndex);
char  glide_sub_573D40(void);
void *queue_Create_43E9A0(const uint16_t *lineIds, float delay, char volume);
void  queue_RequestStop_43EC20(void *queue);
char  queue_Tick_43EA9E(void *queue, float deltaTime);

/* ------------------------------------------------------------------ */
/*  Bonus-menu callees: subsystem / audio bring-up, fly-by craft,       */
/*  debug hooks (title_scene.c, title_craftfly.c).                      */
/* ------------------------------------------------------------------ */

struct title_flyby; /* fly-by-craft animation state (fully defined in title_craftfly.c). */

void  title_InitSubsystem_45C823(void);
void  title_PrimeAudioPipeline_45C786(void);
struct title_flyby *title_AllocCraft_45C9B9(void);
void  title_CraftAnimation_45CA82(struct hal_scene_node **sceneRootLink,
                                  struct title_flyby *mb, float masterAlpha, float dt);
void  title_DebugHookEnter_45D066(void);
void  title_DebugHookLeave_45D06B(void);

/* snd_StartSongPageLocked_597258 / snd_PageSetVolumeLocked_594EE1 /
 * snd_IsPageHandleValid_59471A / snd_SongPageStopLocked_594A6A:
 * <snd/snd_songpage.h>. */

/* audio lib: audio_* declarations come from <audio/audio.h> (included above). */

/* game.lib loadsave functions that have no public game header yet
 * (defined in game_loadsave.c). loadsave_GetSaveSlot_43B145 comes from
 * game/game_mission_infra.h. */
uint8_t loadsave_GetSlotUsedMask_43B131(void);
uint8_t loadsave_GetLastSlotIndex_43B13B(void);
void __cdecl loadsave_UnpackMedals_43B2F2(struct game_save_slot *slot, uint8_t *medalCounts);

/* game.lib options / save / high-score functions. */
struct game_high_score *loadsave_GetHighScoreTable_43B49D(void);
void         game_InitAudio_43BD11(void);
void         loadsave_LoadProfile_43AEB8(uint8_t slotIndex);
void         loadsave_InitHighScoreDefaults_43B403(void);
void         game_PollScreenshotKey_475037(void);
void         game_ResetOptions_43BBBE(void);
void         game_ResetAudioDefaults_43BC1F(void);
void         game_SaveSettings_43BAA8(void);

/* ================================================================== */
/*  Credits / tally / high-score screens + medal helpers.              */
/* ================================================================== */

/* Credits screen (title_credits.c). */
void                  title_RunCreditsScreen_459483(uint8_t controllerIndex);
void                  title_InitCreditsScene_4598D2(void);
void                  title_StartCreditsMusic_45998C(void);
struct title_credits *title_AllocCredits_459A29(void);
void                  title_StepCreditsScroller_459B05(struct title_credits *credits,
                                                       float masterAlpha, float deltaTime);
int                   title_ParseCreditsScript_459DA0(struct title_credits *credits);
void title_LoadCreditsBuffers_45A78F(struct title_credits *c);
char                  title_LayoutCreditsPage_45A869(struct title_credits *credits, float deltaTime);
void                  title_FreeCreditsBuffers_45AEB4(struct title_credits *credits);

/* Tally screen (title_tally.c). */
void title_RunTallyScreen_457046(uint8_t playerIdx, struct mission_run_stats *scoreCtx,
                                 uint8_t level, uint8_t mode);
char title_RenderTallyStats_4586BE(struct mission_run_stats *scoreCtx, uint8_t level, uint8_t mode);
void title_StartTallyMusic_4579A4(void);
void title_SetupMissionStatusBanner_4583E4(uint8_t mode);

/* High-score screen (title_highscore.c). */
void  title_FadeHighScoresEntries_459403(float alpha);

/* Medal-compute helpers (title_medals.c). */
char    *title_FormatUnlockMessage_43BF96(char a);
uint8_t  title_CalcStatPercent_43E1ED(struct mission_run_stats *stats);
char     title_ComputeMedalTier_43E22D(uint8_t level, struct mission_run_stats *missionStats);
char     title_CheckMedalRequirements_43E29F(struct medal_requirement_decoded *requirement,
                                             struct mission_run_stats *missionStats);
uint8_t  title_ComputeMedalProgress_43E346(uint8_t *medalCounts);
void     title_SetUnlockFlagsForLevel_43BF5A(uint8_t level);
void     title_UpdateMedalFlags_43D2F8(uint8_t *medalCounts);

/* ---- screen globals (title_globals.c) ----------------------------- */

extern struct hal_color_rgba title_Color_5F29D4;   /**< Tally medal-tier label green. */
extern struct hal_color_rgba title_Color_5F29D8;   /**< Tally medal-tier label red. */
extern struct hal_color_rgba title_Color_5F29DC;   /**< Mission-status banner gold. */
extern struct hal_color_rgba title_Color_5F29E0;   /**< High-score player-rank highlight. */

extern struct title_eq_params title_CreditsEqParams_64A480; /**< Credits-music EQ block. */

extern char title_CreditsEndFlag_64984C;     /**< 1 when the credits roll completes. */

/* title_HighScoreState_64AA18: title/title_menu.h. */

/* High-scores level / rank column text (0x649C70). */
extern char title_HighScoreText_649C70[2048];  /* 2 KB high-scores level / rank column text. */

/* Front-end status / profile globals owned by game.lib (game_state.c,
 * game_loadsave.c). */
extern int      render_FrameCounter_704FE4;            /* frame counter */
/* game_MessageBuf_647C50, game_PlayerHighScoreRank_704254,
 * title_CampaignMedalTierReached_704965: game/settings.h. */

extern int16_t  title_TallyModeTitles_5F2EC8[4];                        /* tally banner string-id table */

/* Tally-stats scratch flags (title_globals.c). */
extern float   title_TallyResetValue_6492E0;
extern int16_t title_TallyResetWord_6492E4;
extern int16_t title_TallyResetWord_64985C;

/* ---- high-score record (title_medals.c) + game.lib front-end ------ */

void title_RecordHighScore_43B55F(uint8_t level);
void game_FrontendCleanup_43B48E(void);
void game_FrontendSetup_43B482(void);
struct game_save_slot *__cdecl loadsave_SaveProfile_43B062(uint8_t slotIndex);

/* medals lib (medals.c, ported -- home: title_medals.c). */
struct medal_requirement_decoded *medals_GetRequirement_43E124(uint8_t level, uint8_t medalType);
void medals_LoadRequirements_43E0F0(void);

/* config.lib. */
const char *config_FindEntry_4C8516(const char *key);

/* backdrop.lib no-op called by the credits scene init. */
void backdrop_null_428A6D(void);

/* snd_Cleanup_593B8D / snd_LecShareTick_593BAB / snd_SendCommand_5933DA: snd/snd.h. */

/* object_LoadModel_46FA6C / object_LookupAndAllocInstance_4706D7 /
 * object_SetFlags_471D89 / object_RemapFaceMaterials_471DCC /
 * object_LookupMeshByName_471CFC / object_FindPartByName_471C50:
 * object/object.h. */

/* ---- 3D medal-display sub-parts (title_tally.c). ------------------- */
void title_SetupTallyMedalDisplay_457A21(void);
void title_LoadRebelLogos_457B6F(char multiInstance, uint8_t setupRefNode);
void title_RenderRebelLogoTally_4576E9(struct hal_scene_view *view, float alpha, float elapsed);
void title_RenderVictoryMedal_457CFE(struct hal_scene_view *view, float scale,
                                     float rotPhase, float t);
void title_LoadMedalPalette_45807E(struct object_simple_instance *unused, uint8_t medalType);
void title_SetupMedalShadowLayers_4581AE(char useRebelShadow);
void title_StepMedalShadowLayer_4582DB(float t, char highQuality);

/* Tally / credits screen 3D + layer handles (title_globals.c). Zero at
 * load; the medal / logo setup writes them before use, except
 * title_LogoModel_64A5A0 which nothing writes. */
extern struct object_simple_instance *title_Medal_649404;
extern struct object_simple_instance *title_RebelLogo_6493F8[3];
extern struct object_instance_hdr    *title_LogoModel_64A5A0;   /* never written by the binary: NULL */
extern struct hal_scene_view          title_SceneContext_64A5A8; /* title screens' scene view (0x64A5A8) */
extern struct hal_object             *title_MedalLayerObjects_649840[3];
extern struct object_mesh_dir_entry  *title_RebelRefFaceNode_64A478;
extern struct layer  *title_FadeLayer_64AA14;        /* mission-status banner layer */
extern struct layer  *title_MedalShadowLayer_6497A0;            /* medal foreground shadow layer */
extern struct backdrop *title_PopupBackdrop_6497F4;  /* medal foreground shadow backdrop */

#ifdef __cplusplus
}
#endif
