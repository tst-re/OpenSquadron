#pragma once

/**
 * @file cutscene_internal.h
 * @brief Module-private declarations for cutscene.lib: decompiler / CRT
 *        compatibility shims, layout-faithful cross-module struct mirrors,
 *        cutscene-owned struct + enum definitions, cross-module data-global
 *        externs, and external-callee prototypes.
 *
 * cutscene.lib is the frontend scripted-camera playback subsystem: it loads a
 * per-mission cutscene script (cuts/idN_<type>), drives the spline camera and
 * per-craft object transforms, runs the timeline dispatcher (speech / song /
 * voice / shot-switch / projectile / scripted FX), manages the fx-event ring,
 * wing-rotators, backdrops, and the close-of-cutscene fade.
 *
 * math.lib is the only ProjectReference (identity / translate / scale / rotate,
 * build-from-compact, quat build + rotate, vec3 length / normalize, transform,
 * smoothstep). Every other callee -- object, message, world, worldDevastator,
 * hal, gsys, snd, audio, speech, subtitles, text, controller, layers, particle,
 * craftFx, shadows, sfx*, explosions, weapons, texAnim, tileCache, viewport,
 * view, app -- resolves at the final EXE link. Their declarations come from
 * the owners' public headers; only the world.lib and viewport symbols, whose
 * owners have no includable public declaration yet, are declared here.
 *
 * None of this is part of the public API; keep it out of include/cutscene/.
 *
 * Original source file: cutscene.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/misc.h"
#include "view/view.h"

/* Shared engine types (owner headers). snd/snd_3d.h carries a guarded
 * copy of the math types and must follow math/types.h. */
#include "hal/types.h"
#include "hal/frame.h"
#include "hal/view.h"
#include "layers/types.h"
#include "backdrop/types.h"
#include "object/object_types.h"
#include "object/hob.h"
#include "camera/camera_types.h"
#include "shadows/shadows_types.h"
#include "particle/particle.h"
#include "message/message.h"
#include "message/message_events.h"  /* damage_event (built by cutscene_RunSpecialFx_42F171; must stay one contiguous struct) */
#include "snd/snd_3d.h"
#include "sfxHolger/sfxHolger_types.h"
#include "sfxHolger/sfxHolger.h"
#include "subtitles/subtitles.h"
#include "hal/command.h"
#include "hal/surface.h"
#include "hal/scene.h"
#include "input/device.h"
#include "speech/speech.h"
#include "audio/audio.h"
#include "worldWater/worldWater.h"
#include "texAnim/texAnim.h"
#include "l3d/l3d.h"
#include "game/game.h"
#include "game/settings.h"
#include "game/level_state.h"
#include "game/game_mission_infra.h"
#include "game/state.h"
#include "game/frontend.h"
#include "data/data.h"
#include "gsys/memory.h"
#include "gsys/resource.h"
#include "object/object.h"
#include "worldDevastator/worldDevastator.h"
#include "hal/state.h"
#include "hal/animtrack.h"
#include "snd/snd.h"
#include "snd/snd_songpage.h"
#include "speech/speech_cues.h"
#include "text/resource.h"
#include "app/app.h"
#include "weapons/weapons.h"
#include "shadows/shadows.h"
#include "soundBoxes/soundBoxes.h"
#include "tileCache/tileCache.h"
#include "layers/layers.h"
#include "craftFx/craftFx.h"
#include "sfxImpact/sfxImpact.h"
#include "sfxJens/sfxJens.h"
#include "explosions/explosions.h"
#include "world/world.h"

#include "cutscene/cutscene.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

#define qmemcpy                 memcpy


/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* decompiler word-extraction helpers (lvalue reinterpretation). Override the
 * Win32 SDK rvalue masks with the lvalue form the ports need. */
#ifdef LOWORD
#undef LOWORD
#endif
#define LOWORD(x)   (*((uint16_t *)&(x)))
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#ifdef LODWORD
#undef LODWORD
#endif
#define LODWORD(x)  (*((uint32_t *)&(x)))
#ifndef NAN
#define NAN (0.0f / 0.0f)
#endif

/* ================================================================== */
/*  Engine flag constants (only the ones referenced)                  */
/* ================================================================== */

/* message_event_type / message_omem_flag: message/message.h (via
 * particle/particle.h). */

/* SPEECH_FLAG_*: speech/speech_cues.h. SHOCK_RING_*: sfxImpact/sfxImpact.h.
 * CHEATF_*: game/cheats.h (via game/state.h). */

/* game_player_craft_kind */
#define CRAFT_XWING        0
#define CRAFT_YWING        1
#define CRAFT_AWING        2
#define CRAFT_VWING        3
#define CRAFT_SNOWSPEEDER  4
#define CRAFT_FALCON       5
#define CRAFT_TIE          6
#define CRAFT_T16          7
#define CRAFT_KOELSCH      8

/* ================================================================== */
/*  cutscene enums                                                     */
/* ================================================================== */

enum cutscene_entry_type
{
  CUTSCENE_ENTRY_PLAY_SPEECH = 0x0,
  CUTSCENE_ENTRY_PLAY_SONG = 0x1,
  CUTSCENE_ENTRY_STOP_SONG = 0x2,
  CUTSCENE_ENTRY_PLAY_VOICE = 0x3,
  CUTSCENE_ENTRY_SWITCH_SHOT = 0x4,
  CUTSCENE_ENTRY_SPAWN_FX_AT_OBJ = 0x5,
  CUTSCENE_ENTRY_OBJECT_SHOW = 0x6,
  CUTSCENE_ENTRY_OBJECT_HIDE = 0x7,
  CUTSCENE_ENTRY_SPAWN_PROJECTILE = 0x8,
  CUTSCENE_ENTRY_SET_CC_VALUE = 0x9,
  CUTSCENE_ENTRY_FORCE_AUTOSKIP = 0xA,
  CUTSCENE_ENTRY_SCHEDULE_TRIGGER = 0xB,
  CUTSCENE_ENTRY_STOP_VOICE = 0xC,
  CUTSCENE_ENTRY_SET_ANIM_RATE = 0xD,
  CUTSCENE_ENTRY_SND_BROADCAST = 0xE,
  CUTSCENE_ENTRY_SCRIPT_FX = 0xF,
  CUTSCENE_ENTRY_SPAWN_CRAFT_FX = 0x10,
  CUTSCENE_ENTRY_SET_LOD_DIST = 0x11,
  CUTSCENE_ENTRY_SET_PLAYER_CRAFT = 0x12,
  CUTSCENE_ENTRY_SET_TIME_LOCK = 0x13,
  CUTSCENE_ENTRY_FLUSH_BUTTON = 0x14,
  CUTSCENE_ENTRY_SET_REMAP_FLAG = 0x15,
  CUTSCENE_ENTRY_SET_YWING_HUD = 0x16,
};

/** @brief Particle preset selected by cutscene_SpawnCraftFx_430956. */
enum cutscene_craftfx_kind
{
  CUTSCENE_CRAFTFX_SMOKE_TRAIL = 0x0,
  CUTSCENE_CRAFTFX_SMOKE_TRAIL_FAST = 0x1,
  CUTSCENE_CRAFTFX_EXPLO_TRAIL = 0x2,
  CUTSCENE_CRAFTFX_EXPLO_TRAIL_PLAIN = 0x3,
  CUTSCENE_CRAFTFX_EXPLO_TRAIL_HUGE = 0x4,
  CUTSCENE_CRAFTFX_EXPLO_TRAIL_LARGE = 0x5,
  CUTSCENE_CRAFTFX_FIRE_SPARKS = 0x6,
};

enum cutscene_fx_event_type
{
  CUTSCENE_FXEVT_EMPTY = 0x0,
  CUTSCENE_FXEVT_FIRE_BURST = 0x1,
  CUTSCENE_FXEVT_SMOKE_RING = 0x2,
  CUTSCENE_FXEVT_SHOCK_RING = 0x3,
  CUTSCENE_FXEVT_MISSILE = 0x4,
  CUTSCENE_FXEVT_PERIODIC_EMIT = 0x5,
};

/* cutscene_craft_flag bits (cutscene_craft_type.craftFlags / object.craftFlags) */
#define CUTSCENE_CRAFTFLAG_HAS_CRAFTFX     0x1
#define CUTSCENE_CRAFTFLAG_HAS_ENGINE_SND  0x2
#define CUTSCENE_CRAFTFLAG_HAS_SHADOW      0x4
#define CUTSCENE_CRAFTFLAG_HIDE_CINEMATIC  0x8
#define CUTSCENE_CRAFTFLAG_SIMPLE_INSTANCE 0x10
#define CUTSCENE_CRAFTFLAG_UNCACHE_HINT    0x20
#define CUTSCENE_CRAFTFLAG_KEEP_CACHED     0x40

/* game_level_id: enum game_level_id in game/level_state.h. */

/* cutscene_type: enum cutscene_type in cutscene/cutscene.h. */

/* ================================================================== */
/*  Shared engine types                                                */
/*                                                                     */
/*  hal_color_rgba / hal_clip_rect / hal_clip_region_list /            */
/*  hal_texture_format / hal_material / hal_tex_info / hal_cache_ref:  */
/*  hal/types.h. hal_frame_timing: hal/frame.h. hal_scene_view:        */
/*  hal/view.h. layer / layers_pool: layers/types.h. backdrop:         */
/*  backdrop/types.h. hob_object / hob_node / hob_meshdef0 /           */
/*  object_part / object_instance_hdr / object_simple_instance /       */
/*  hal_object / hal_scene_view: object/object_types.h. hob_vertex:       */
/*  object/hob.h. hal_scene_node / shadows_state:                      */
/*  shadows/shadows_types.h. particle_action_block /                   */
/*  particle_emitter_init: particle/particle.h. message_object:        */
/*  message/message.h. snd_3dSource / snd_Listener: snd/snd_3d.h.      */
/*  sfxHolger_glow_anim: sfxHolger/sfxHolger_types.h.                  */
/* ================================================================== */

/** @brief Viewport render state (head fields). Original: viewport_state. */
struct viewport_state
{
    uint8_t activeFlag;
    uint8_t pad01[3];
    void   *activeCamera;
    struct hal_scene_view viewCamera;
    void   *renderListBackground;
    void   *renderListSecondary;
    void   *renderListCockpit;
    void   *renderListHud;
    struct hal_clip_region_list clipRegionList;
    uint8_t field_tail_rest[176];
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");


/* game_level_state: game/level_state.h. */

/* app_display_settings / app_sound_settings / app_graphics_settings /
 * app_launch_config: app/app.h. */

/* ================================================================== */
/*  cutscene-owned structs                                             */
/* ================================================================== */

/*
 * Timeline entry payloads, one per cutscene_entry_type. Entries are read
 * raw from the cutscene script, so every variant is exactly four full
 * dwords at entry offsets +0x08 .. +0x14; fields stay uint32_t even where
 * only the low bits are meaningful (the code masks and compares whole
 * dwords). Fields named reservedXX are not read by the playback code.
 */

/** @brief CUTSCENE_ENTRY_PLAY_SPEECH: queue a subtitled speech cue. */
struct cutscene_entry_play_speech
{
    uint32_t speechId;          /* +0x08 cue for speech_PlayConditional_48B44B */
    uint32_t volume;            /* +0x0C 0 = default 127 */
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_PLAY_SONG: start a song on a stream slot. */
struct cutscene_entry_play_song
{
    uint32_t songIndex;         /* +0x08 index into cutscene_SongPrograms_5ECE10; bits 0x10000 /
                                 *       0x20000 are transient preload marks (cutscene_PreloadSongs_42D5F0) */
    uint32_t volume;            /* +0x0C 0 = default 127 */
    uint32_t streamSlot;        /* +0x10 masked to 0..3 in place */
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_STOP_SONG: fade out and release a stream slot. */
struct cutscene_entry_stop_song
{
    uint32_t streamSlot;        /* +0x08 masked to 0..3 in place */
    uint32_t reserved0C;
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_PLAY_VOICE: key on a sound page into a voice slot. */
struct cutscene_entry_play_voice
{
    uint32_t pageIndex;         /* +0x08 index into cutscene_PageIdTable_5ECD40 */
    uint32_t volume;            /* +0x0C 0 = default 127 */
    uint32_t velocity;          /* +0x10 key-on third argument; 0 = default 64 */
    uint32_t voiceSlot;         /* +0x14 masked to 0..3 in place */
};

/** @brief CUTSCENE_ENTRY_SWITCH_SHOT: cut to another camera shot. */
struct cutscene_entry_switch_shot
{
    uint32_t shotIndex;         /* +0x08 */
    uint32_t reserved0C;
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_SPAWN_FX_AT_OBJ: one-shot effect at an object's position. */
struct cutscene_entry_spawn_fx_at_obj
{
    uint32_t objectIndex;       /* +0x08 */
    uint32_t lifetimeX500;      /* +0x0C lifetime * 500; 0 = default 1.0 */
    uint32_t fxKind;            /* +0x10 0 fire burst, 1 ion impact, 2 shock rings,
                                 *       3 debris, 4 water impact; other values skip */
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_OBJECT_SHOW / CUTSCENE_ENTRY_OBJECT_HIDE. */
struct cutscene_entry_object_visibility
{
    uint32_t objectIndex;       /* +0x08 */
    uint32_t reserved0C;
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_SPAWN_PROJECTILE: fire from an object's weapon anchors. */
struct cutscene_entry_spawn_projectile
{
    uint32_t objectIndex;       /* +0x08 */
    uint32_t weaponType;        /* +0x0C weapons_ProjectileType; >= 0xF skips, 13 fires
                                 *       from the object's own transform */
    uint32_t speedX10;          /* +0x10 velocity scalar * 10; 0 = default 2.5 */
    uint32_t soundPage;         /* +0x14 page id keyed on after firing; 0 = none */
};

/** @brief CUTSCENE_ENTRY_SET_CC_VALUE: set the controller value used by song volume calls. */
struct cutscene_entry_set_cc_value
{
    uint32_t value;             /* +0x08 */
    uint32_t reserved0C;
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief Entries without a payload (CUTSCENE_ENTRY_FORCE_AUTOSKIP, CUTSCENE_ENTRY_FLUSH_BUTTON). */
struct cutscene_entry_no_args
{
    uint32_t reserved08;
    uint32_t reserved0C;
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_SCHEDULE_TRIGGER: rotate an object's wing parts. */
struct cutscene_entry_schedule_trigger
{
    uint32_t objectIndex;       /* +0x08 object with "wngrot_a" / "wngrot_b" parts */
    uint32_t endAngleDegrees;   /* +0x0C */
    uint32_t durationFrames;    /* +0x10 0 = applied at load (order 0 only), never at runtime */
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_STOP_VOICE: key off a voice slot. */
struct cutscene_entry_stop_voice
{
    uint32_t voiceSlot;         /* +0x08 */
    uint32_t reserved0C;
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_SET_ANIM_RATE: set an object's animation rate. */
struct cutscene_entry_set_anim_rate
{
    uint32_t objectIndex;       /* +0x08 */
    uint32_t rateX10;           /* +0x0C rate * 10 */
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_SND_BROADCAST: ramp the sound controller (snd_SendCommand_5933DA, slot 0xFD). */
struct cutscene_entry_snd_broadcast
{
    uint32_t targetValue;       /* +0x08 */
    uint32_t duration;          /* +0x0C ramp time */
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_SCRIPT_FX: scripted set-piece (cutscene_RunSpecialFx_42F171). */
struct cutscene_entry_script_fx
{
    uint32_t effectId;          /* +0x08 */
    uint32_t reserved0C;
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_SPAWN_CRAFT_FX: attach a particle preset to an object. */
struct cutscene_entry_spawn_craft_fx
{
    uint32_t objectIndex;       /* +0x08 */
    uint32_t kind;              /* +0x0C cutscene_craftfx_kind */
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_SET_LOD_DIST: world_SetLODDistancePair_4D8A8C(dist0, dist1). */
struct cutscene_entry_set_lod_dist
{
    uint32_t dist0;             /* +0x08 */
    uint32_t dist1;             /* +0x0C */
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief CUTSCENE_ENTRY_SET_PLAYER_CRAFT: patched at load by cutscene_PatchPlayerCraftPaths_4312AE. */
struct cutscene_entry_set_player_craft
{
    uint32_t craftSlotIndex;    /* +0x08 craft slot that receives the player craft's model path */
    uint32_t falconSlotIndex;   /* +0x0C slot used instead for the Falcon; 0 = none, 99 = stop patching */
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief Single-flag entries (CUTSCENE_ENTRY_SET_TIME_LOCK, CUTSCENE_ENTRY_SET_REMAP_FLAG, CUTSCENE_ENTRY_SET_YWING_HUD). */
struct cutscene_entry_set_flag
{
    uint32_t value;             /* +0x08 */
    uint32_t reserved0C;
    uint32_t reserved10;
    uint32_t reserved14;
};

/** @brief Timeline entry (tagged union on type). Original: cutscene_entry. */
struct cutscene_entry
{
    uint32_t type;              /* cutscene_entry_type */
    uint32_t order;             /* frame at which the entry fires */
    union
    {
        uint32_t args[4];       /* generic view of +0x08 .. +0x14 */
        struct cutscene_entry_play_speech       playSpeech;      /* 0x00 */
        struct cutscene_entry_play_song         playSong;        /* 0x01 */
        struct cutscene_entry_stop_song         stopSong;        /* 0x02 */
        struct cutscene_entry_play_voice        playVoice;       /* 0x03 */
        struct cutscene_entry_switch_shot       switchShot;      /* 0x04 */
        struct cutscene_entry_spawn_fx_at_obj   spawnFxAtObj;    /* 0x05 */
        struct cutscene_entry_object_visibility objectShow;      /* 0x06 */
        struct cutscene_entry_object_visibility objectHide;      /* 0x07 */
        struct cutscene_entry_spawn_projectile  spawnProjectile; /* 0x08 */
        struct cutscene_entry_set_cc_value      setCcValue;      /* 0x09 */
        struct cutscene_entry_no_args           forceAutoskip;   /* 0x0A */
        struct cutscene_entry_schedule_trigger  scheduleTrigger; /* 0x0B */
        struct cutscene_entry_stop_voice        stopVoice;       /* 0x0C */
        struct cutscene_entry_set_anim_rate     setAnimRate;     /* 0x0D */
        struct cutscene_entry_snd_broadcast     sndBroadcast;    /* 0x0E */
        struct cutscene_entry_script_fx         scriptFx;        /* 0x0F */
        struct cutscene_entry_spawn_craft_fx    spawnCraftFx;    /* 0x10 */
        struct cutscene_entry_set_lod_dist      setLodDist;      /* 0x11 */
        struct cutscene_entry_set_player_craft  setPlayerCraft;  /* 0x12 */
        struct cutscene_entry_set_flag          setTimeLock;     /* 0x13 */
        struct cutscene_entry_no_args           flushButton;     /* 0x14 */
        struct cutscene_entry_set_flag          setRemapFlag;    /* 0x15 */
        struct cutscene_entry_set_flag          setYwingHud;     /* 0x16 */
    };
};
_Static_assert(sizeof(struct cutscene_entry) == 24, "cutscene_entry must be 24 bytes");
_Static_assert(offsetof(struct cutscene_entry, args) == 0x08, "cutscene_entry payload must start at +0x08");

#define CUTSCENE_ENTRY_ASSERT_VARIANT(member, first, second, third, fourth)                              \
    _Static_assert(offsetof(struct cutscene_entry, member) == 0x08                                      \
                && sizeof(((struct cutscene_entry *)0)->member) == 16                                   \
                && offsetof(struct cutscene_entry, member.first) == 0x08                                \
                && offsetof(struct cutscene_entry, member.second) == 0x0C                               \
                && offsetof(struct cutscene_entry, member.third) == 0x10                                \
                && offsetof(struct cutscene_entry, member.fourth) == 0x14,                              \
                   "cutscene_entry." #member " must be four dwords at +0x08")
CUTSCENE_ENTRY_ASSERT_VARIANT(playSpeech, speechId, volume, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(playSong, songIndex, volume, streamSlot, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(stopSong, streamSlot, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(playVoice, pageIndex, volume, velocity, voiceSlot);
CUTSCENE_ENTRY_ASSERT_VARIANT(switchShot, shotIndex, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(spawnFxAtObj, objectIndex, lifetimeX500, fxKind, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(objectShow, objectIndex, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(objectHide, objectIndex, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(spawnProjectile, objectIndex, weaponType, speedX10, soundPage);
CUTSCENE_ENTRY_ASSERT_VARIANT(setCcValue, value, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(forceAutoskip, reserved08, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(scheduleTrigger, objectIndex, endAngleDegrees, durationFrames, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(stopVoice, voiceSlot, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(setAnimRate, objectIndex, rateX10, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(sndBroadcast, targetValue, duration, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(scriptFx, effectId, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(spawnCraftFx, objectIndex, kind, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(setLodDist, dist0, dist1, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(setPlayerCraft, craftSlotIndex, falconSlotIndex, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(setTimeLock, value, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(flushButton, reserved08, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(setRemapFlag, value, reserved0C, reserved10, reserved14);
CUTSCENE_ENTRY_ASSERT_VARIANT(setYwingHud, value, reserved0C, reserved10, reserved14);
#undef CUTSCENE_ENTRY_ASSERT_VARIANT

/** @brief Per-object script slot. Original: cutscene_craft_slot. */
struct cutscene_craft_slot
{
    char     path[31];
    uint8_t  flags;             /* cutscene_craft_slot_flag */
    uint32_t pos_x;
    uint32_t pos_y;
    uint32_t pos_z;
    uint32_t scale;
    uint32_t axis_x;
    uint32_t axis_y;
    uint32_t axis_z;
    uint32_t angleDeg;
    uint32_t pivot_x;
    uint32_t pivot_y;
    uint32_t pivot_z;
};
_Static_assert(sizeof(struct cutscene_craft_slot) == 76, "cutscene_craft_slot must be 76 bytes");

/** @brief Camera-shot channel tuple. Original: cutscene_camera_shot. */
struct cutscene_camera_shot
{
    uint32_t chPosX;
    uint32_t chPosY;
    uint32_t chPosZ;
    uint32_t chAxisX;
    uint32_t chAxisY;
    uint32_t chAxisZ;
    uint32_t chAngle;
    uint32_t chFov;
};

/** @brief Spline keyframe (value, slope, time). Original: cutscene_keyframe. */
struct cutscene_keyframe
{
    float value;
    float slope;
    float time;
};
_Static_assert(sizeof(struct cutscene_keyframe) == 12, "cutscene_keyframe must be 12 bytes");

/** @brief Loaded cutscene script. Original: cutscene_data. */
struct cutscene_data
{
    uint8_t  unk0000[68];
    uint32_t totalFrames;
    uint8_t  unk0048[2];
    uint16_t objectCount;
    uint16_t field_4C;
    uint16_t entryCount;
    float    tempoScale;
    float    durationFraction;
    struct cutscene_entry entries[200];
    struct cutscene_camera_shot cameraShots[6];
    struct cutscene_craft_slot craftSlots[60];
    uint32_t keyframeCount;
    struct cutscene_keyframe keyframePool[1];
};
/* No sizeof guard: keyframePool is a trailing array modelled as [1], so sizeof
 * exceeds the decompiler's 9644 by one keyframe. The decompiler declares it a true flexible array at
 * +0x25AC and its 9644 IS that offset, so guard the offset instead. */
_Static_assert(offsetof(struct cutscene_data, unk0000) == 0x0000, "cutscene_data.unk0000 @ +0x0000");
_Static_assert(offsetof(struct cutscene_data, totalFrames) == 0x0044, "cutscene_data.totalFrames @ +0x0044");
_Static_assert(offsetof(struct cutscene_data, unk0048) == 0x0048, "cutscene_data.unk0048 @ +0x0048");
_Static_assert(offsetof(struct cutscene_data, objectCount) == 0x004A, "cutscene_data.objectCount @ +0x004A");
_Static_assert(offsetof(struct cutscene_data, field_4C) == 0x004C, "cutscene_data.field_4C @ +0x004C");
_Static_assert(offsetof(struct cutscene_data, entryCount) == 0x004E, "cutscene_data.entryCount @ +0x004E");
_Static_assert(offsetof(struct cutscene_data, tempoScale) == 0x0050, "cutscene_data.tempoScale @ +0x0050");
_Static_assert(offsetof(struct cutscene_data, durationFraction) == 0x0054, "cutscene_data.durationFraction @ +0x0054");
_Static_assert(offsetof(struct cutscene_data, entries) == 0x0058, "cutscene_data.entries @ +0x0058");
_Static_assert(offsetof(struct cutscene_data, cameraShots) == 0x1318, "cutscene_data.cameraShots @ +0x1318");
_Static_assert(offsetof(struct cutscene_data, craftSlots) == 0x13D8, "cutscene_data.craftSlots @ +0x13D8");
_Static_assert(offsetof(struct cutscene_data, keyframeCount) == 0x25A8, "cutscene_data.keyframeCount @ +0x25A8");
_Static_assert(offsetof(struct cutscene_data, keyframePool) == 0x25AC, "cutscene_data.keyframePool @ +0x25AC");
_Static_assert(sizeof(struct cutscene_camera_shot) == 32, "cutscene_camera_shot must be 32 bytes");
_Static_assert(offsetof(struct cutscene_camera_shot, chPosX) == 0, "cutscene_camera_shot.chPosX @ +0x00");

/**
 * @brief Per-cutscene render-context region based at 0x6467B0.
 *        Original: cutscene_render_cache (+ the two globals that follow it).
 *
 * In the EXE this is ONE contiguous region: the 6-pointer render cache
 * (+0x00..+0x17), the per-frame compact camera transform cutscene_CameraPose_6467C8
 * (+0x18..+0x47), and the render-bucket pointer cutscene_dword_6467F8
 * (+0x48). Every MSG_EVENT_RENDER handler is pinged with &this and reads
 * across all three via `data + N` -- e.g. sfxJens_HandleImpactStreakMsg_48505F
 * @0x4854CB reads `*(data + 0x48)` (the render bucket) then inserts itself at
 * the bucket's +0x20 list head. The decompiler split the region into three separate C
 * globals; if the linker does not place them adjacently, `data + 0x48` misses
 * the bucket -> NULL -> AV. Folded here into one struct so the offsets are
 * guaranteed. The old global names alias the folded fields (see below).
 */
struct cutscene_render_cache
{
    struct hal_scene_view *sceneView;       /* +0x00 */
    struct hal_scene_node **sceneListHead;  /* +0x04 */
    struct hal_scene_node **auxListHead;    /* +0x08 */
    void **unkPtr2;                         /* +0x0C */
    void **unkPtr3;                         /* +0x10 */
    void  *clipList;                        /* +0x14 */
    math_matrix4x3 cameraXform;             /* +0x18  (was cutscene_CameraPose_6467C8) */
    struct hal_cache_ref *renderBucket;     /* +0x48  (was cutscene_dword_6467F8) */
    uint8_t _pad4C[4];                      /* +0x4C  (cutscene_Reserved_6467FC; keeps FireColors @ +0x50) */
};

_Static_assert(offsetof(struct cutscene_render_cache, cameraXform) == 0x18,
               "cutscene_render_cache.cameraXform @ +0x18 (cutscene_CameraPose_6467C8)");
_Static_assert(offsetof(struct cutscene_render_cache, renderBucket) == 0x48,
               "cutscene_render_cache.renderBucket @ +0x48 (cutscene_dword_6467F8)");
_Static_assert(sizeof(struct cutscene_render_cache) == 0x50,
               "cutscene_render_cache 0x6467B0 region must be 0x50 bytes");

struct world_query_result;

/**
 * @brief Scene-root sentinel block based at 0x6475D0.
 *
 * hal_TraverseSceneGraph_56D020 is entered (via cutscene_RenderFrame's pass-3
 * submit) with node = &cutscene_CurrentSceneRoot_6475D0 and walks it as a
 * hal_scene_node whose nextSibling (+0x00) is the real object-list head. Its
 * firstChild (+0x0C), renderList (+0x10) and localTransform (+0x1C) MUST alias
 * the globals that follow CurrentSceneRoot contiguously in the EXE
 * (0x6475D0..0x64761C). The decompiler split the region into separate globals; the reimpl
 * linker scattered them (cutscene_OriginMatrix_6475EC landed ~1.8 MB away), so the sentinel's
 * localTransform read garbage -> hal_BuildObjectCommands_56C280 returned 0 ->
 * the whole scene-graph traversal short-circuited after the sentinel (its
 * renderList aliases HalCacheRefAlias, which is non-NULL) and NO 3D objects
 * (ships / terrain / FX) emitted. Folded here into one contiguous,
 * hal_scene_node-compatible block. The old global names alias its fields. */
struct cutscene_scene_root_block
{
    struct hal_scene_node *head;        /* +0x00 nextSibling (CurrentSceneRoot) */
    int   state1;                       /* +0x04 prev_scene_node slot */
    int   state2;                       /* +0x08 field_08 slot */
    int   state3;                       /* +0x0C firstChild */
    struct hal_cache_ref *halCacheRef;  /* +0x10 renderList (HalCacheRefAlias) */
    int   state4;                       /* +0x14 field_14 slot */
    int   pad18;                        /* +0x18 field_18 (0x6475E8 gap) */
    math_matrix4x3 localTransform;      /* +0x1C localTransform (cutscene_OriginMatrix_6475EC) */
};

_Static_assert(offsetof(struct cutscene_scene_root_block, state3) == 0x0C,
               "scene_root_block.state3 (firstChild) @ +0x0C");
_Static_assert(offsetof(struct cutscene_scene_root_block, halCacheRef) == 0x10,
               "scene_root_block.halCacheRef (renderList) @ +0x10");
_Static_assert(offsetof(struct cutscene_scene_root_block, localTransform) == 0x1C,
               "scene_root_block.localTransform @ +0x1C (cutscene_OriginMatrix_6475EC)");
_Static_assert(sizeof(struct cutscene_scene_root_block) == 0x4C,
               "scene_root_block 0x6475D0 region must be 0x4C bytes");

/** @brief Wing-rotator animation slot (20 B). Original: cutscene_wing_rotator. */
struct cutscene_wing_rotator
{
    float startAngleDegrees;
    float endAngleDegrees;
    /* Normalised cutscene-progress window [startFrame, endFrame] (0..1, same
     * space as the `t` passed to cutscene_TickWingRotators). The binary stores
     * floats here; the decompiler mistyped them as int (accessed via `*&`). Declaring
     * them int truncates the normalised values to 0 -> (t-0)/(0-0) = NaN ->
     * the wing snaps fully open in one frame instead of interpolating. */
    float startFrame;
    float endFrame;
    uint16_t objectIndex;
    uint8_t  active;
    uint8_t  pad19;
};
_Static_assert(sizeof(struct cutscene_wing_rotator) == 20, "cutscene_wing_rotator must be 20 bytes");

/** @brief FX-event ring record (48 B). Original: cutscene_fx_event. */
struct cutscene_fx_event
{
    uint16_t type;              /* cutscene_fx_event_type */
    uint16_t param1;
    math_vec3 origin;
    math_vec3 scale;
    float burstSize;            /* +0x1C */
    float burstSizeJitter;      /* +0x20 */
    float lifetime;             /* +0x24 */
    float stateTimer;           /* +0x28 */
    struct object_simple_instance *missileInst;
};
_Static_assert(sizeof(struct cutscene_fx_event) == 48, "cutscene_fx_event must be 48 bytes");
_Static_assert(offsetof(struct cutscene_fx_event, origin) == 0x04, "cutscene_fx_event.origin @ +0x04");
_Static_assert(offsetof(struct cutscene_fx_event, scale) == 0x10, "cutscene_fx_event.scale @ +0x10");
_Static_assert(offsetof(struct cutscene_fx_event, burstSize) == 0x1C, "cutscene_fx_event.burstSize @ +0x1C");
_Static_assert(offsetof(struct cutscene_fx_event, burstSizeJitter) == 0x20, "cutscene_fx_event.burstSizeJitter @ +0x20");
_Static_assert(offsetof(struct cutscene_fx_event, lifetime) == 0x24, "cutscene_fx_event.lifetime @ +0x24");
_Static_assert(offsetof(struct cutscene_fx_event, stateTimer) == 0x28, "cutscene_fx_event.stateTimer @ +0x28");
_Static_assert(offsetof(struct cutscene_fx_event, missileInst) == 0x2C, "cutscene_fx_event.missileInst @ +0x2C");

/** @brief Per-craft per-object playback state (316 B). Original: cutscene_object. */
struct cutscene_object
{
    uint8_t  state;
    uint8_t  pathTrimIndex;
    uint8_t  craftTypeIndex;
    uint8_t  craftFlags;        /* cutscene_craft_flag */
    struct object_part scratch;
    struct object_simple_instance *instance;
    struct object_simple_instance *simpleInstance;
    uint32_t animLodIndex;
    uint32_t animTrack;
    struct craftFx_state *craftFx;
    float    currentScale;
    float    animRate;
    struct shadows_state *extraFx;
    math_vec3 position;
    math_vec3 lastPos;
    math_matrix4x3 transform;
    uint16_t fxEmitterMsgId;
    uint16_t _pad186;
    struct snd_3dSource sndSource;
    uint8_t  sndMasterVolume;
    uint8_t  _pad257[3];
    struct sfxHolger_glow_anim glowAnim;
};
_Static_assert(sizeof(struct cutscene_object) == 316, "cutscene_object must be 316 bytes");
_Static_assert(offsetof(struct cutscene_object, scratch) == 0x004, "cutscene_object.scratch @ +0x004");
_Static_assert(offsetof(struct cutscene_object, instance) == 0x050, "cutscene_object.instance @ +0x050");
_Static_assert(offsetof(struct cutscene_object, extraFx) == 0x06C, "cutscene_object.extraFx @ +0x06C");
_Static_assert(offsetof(struct cutscene_object, transform) == 0x088, "cutscene_object.transform @ +0x088");
_Static_assert(offsetof(struct cutscene_object, sndSource) == 0x0BC, "cutscene_object.sndSource @ +0x0BC");
_Static_assert(offsetof(struct cutscene_object, glowAnim) == 0x104, "cutscene_object.glowAnim @ +0x104");

/** @brief Per-difficulty medal tint (rgb). Original: cutscene_tint_rgb. */
struct cutscene_tint_rgb
{
    float r;
    float g;
    float b;
};
_Static_assert(sizeof(struct cutscene_tint_rgb) == 12, "cutscene_tint_rgb must be 12 bytes");

/** @brief Cutscene craft-type table entry (92 B). Original: cutscene_craft_type. */
struct cutscene_craft_type
{
    char  pathLong[32];
    char  shortName[16];
    float distances[3];
    char  animDataPath[24];
    float scale;
    uint8_t craftFlags;         /* cutscene_craft_flag */
    uint8_t _pad89[3];
};
_Static_assert(sizeof(struct cutscene_craft_type) == 92, "cutscene_craft_type must be 92 bytes");

/** @brief Per-craft shadow params. Original: cutscene_shadow_params. */
struct cutscene_shadow_params
{
    uint16_t shapeId;
    uint16_t _pad02;
    float xRadius;
    float zRadius;
    float xOffset;
    float zOffset;
};
_Static_assert(sizeof(struct cutscene_shadow_params) == 20, "cutscene_shadow_params must be 20 bytes");

/** @brief Song-id -> synth-program pair. Original: cutscene_song_program. */
struct cutscene_song_program
{
    uint16_t songId;
    uint16_t program;
};
_Static_assert(sizeof(struct cutscene_song_program) == 4, "cutscene_song_program must be 4 bytes");

/* ================================================================== */
/*  cutscene-owned data globals (cutscene_globals.c)                   */
/* ================================================================== */

/* .rdata tables */
extern char *cutscene_CutseneTypeName_5ECD08[3];
extern unsigned int cutscene_ccValue_5ECD14;
extern struct cutscene_tint_rgb cutscene_DifficultyTints_5ECD18[3];
extern float cutscene_DifficultyTintsPad_5ECD3C;
extern struct cutscene_song_program cutscene_SongPrograms_5ECE10[94];
extern struct cutscene_craft_type cutscene_CraftTypes_5ECF88[32];
extern struct cutscene_shadow_params cutscene_ShadowParams_5EDB08[32];
extern const char A_5EE2A8[];
extern const char B_5EE2B0[];
extern const char A_B_5EE2B4[];
extern const char A_B_5EE2B8[];
extern const char C_D_5EE2BC[];
extern const char C_D_5EE2C0[];

/* .data state */
extern math_vec3 cutscene_ListenerPosScratch_646230;
extern struct layers_pool *cutscene_TopLayerPool_64623C;
extern math_vec3 cutscene_PositionScratch_646240;
extern uint32_t cutscene_FrameIndex_64624C;
extern uint16_t cutscene_LetterboxHeight_646250;
extern int cutscene_PreloadedSongIds_646258[16];
extern uint16_t cutscene_LetterboxMargin_646298;
extern math_vec3 cutscene_ReflectionNormalCache_6462A0[64];
extern int cutscene_SongPreloadCount_6465A0;
extern struct hal_clip_region_list cutscene_clipList_6465A8;
extern struct cutscene_wing_rotator cutscene_WingRotators_6465B0[16];
/* 4 records: the binary reserves 32 bytes at 0x6466F0 (see cutscene_globals.c). */
extern struct hal_clip_rect cutscene_ClipRegions_6466F0[4];
extern struct backdrop *cutscene_Factor5Backdrop_646710;
extern struct backdrop *cutscene_NinPcBackdrop_646714;
extern uint16_t cutscene_ReflectionNormalIndexCache_646718[64];
/* One contiguous 4-slot cluster in the EXE (0x646798..0x6467A4); the
 * Aux* names below are neighbour aliases of slots [1]..[3] -- see the
 * definition comment in cutscene_globals.c. */
extern struct hal_scene_node *cutscene_SceneListHeads_646798[4];
#define cutscene_AuxSceneRoot_64679C (cutscene_SceneListHeads_646798[1])
#define cutscene_AuxScratchA_6467A0 (*(void **)&cutscene_SceneListHeads_646798[2])
#define cutscene_AuxScratchB_6467A4 (*(void **)&cutscene_SceneListHeads_646798[3])
extern float cutscene_FadeOutRate_6467A8;
extern struct cutscene_render_cache cutscene_RenderCache_6467B0;
/* cutscene_CameraPose_6467C8 and cutscene_dword_6467F8 were separate C globals in earlier ports,
 * but in the EXE they are the +0x18 and +0x48 sub-fields of the 0x6467B0
 * render-context region (see struct cutscene_render_cache). Alias the old names
 * to the folded fields so existing call sites compile unchanged while the
 * addresses the RENDER handlers read via `data + N` are guaranteed contiguous. */
#define cutscene_CameraPose_6467C8              (cutscene_RenderCache_6467B0.cameraXform)
#define cutscene_dword_6467F8 (cutscene_RenderCache_6467B0.renderBucket)
extern particle_color *cutscene_FireColors_646800[3];
extern unsigned int cutscene_SongStreamHandles_646810[4];
extern uint8_t cutscene_DoubleSceneRoot_646820;
extern struct object_simple_instance *cutscene_CutYWng_646824;
extern uint8_t cutscene_RemapAltCounter_646828;
extern struct backdrop *cutscene_F5Backdrop_64682C;
extern uint8_t cutscene_LastSongVolume_646830;
extern void *cutscene_AnimDataLod_646838[32];
extern struct cutscene_fx_event cutscene_FxEventRing_6468B8[64];
extern uint8_t cutscene_RenderFreezeFrames_6474B8;
extern struct particle_action_block cutscene_FireParticleAction_6474C0;
extern struct app_launch_config cutscene_AppSettingsBackup_6474E8;
extern struct cutscene_data *cutscene_Data_6475C0;
extern uint16_t cutscene_BaseYResolution_6475C4;
extern uint16_t cutscene_RemapHiToDstFlag_6475C8;
extern struct backdrop *cutscene_Backdrop_6475CC;
/* The scene-root sentinel globals (0x6475D0..0x64761C) are folded into one
 * contiguous block so &CurrentSceneRoot works as the hal_scene_node passed to
 * hal_TraverseSceneGraph (see struct cutscene_scene_root_block). The old names
 * alias the block fields so existing call sites compile unchanged. */
extern struct cutscene_scene_root_block cutscene_SceneRootBlock_6475D0;
#define cutscene_CurrentSceneRoot_6475D0     (cutscene_SceneRootBlock_6475D0.head)
#define cutscene_TransientFrameState1_6475D4 (cutscene_SceneRootBlock_6475D0.state1)
#define cutscene_TransientFrameState2_6475D8 (cutscene_SceneRootBlock_6475D0.state2)
#define cutscene_TransientFrameState3_6475DC (cutscene_SceneRootBlock_6475D0.state3)
#define cutscene_HalCacheRefAlias_6475E0     (cutscene_SceneRootBlock_6475D0.halCacheRef)
#define cutscene_TransientFrameState4_6475E4 (cutscene_SceneRootBlock_6475D0.state4)
#define cutscene_OriginMatrix_6475EC                             (cutscene_SceneRootBlock_6475D0.localTransform)
extern float cutscene_EndMedalScale_64761C;
extern uint8_t cutscene_DifficultyTier_647620;
extern math_vec3 *cutscene_viewPos_647624;
extern uint16_t cutscene_TimeLockFlag_647628;
extern uint8_t cutscene_AutoSkipFlag_64762C;
extern struct cutscene_object *cutscene_Objects_647630;
extern float cutscene_PlaybackTime_647634;
extern math_vec3 cutscene_out_647638;
extern struct layers_pool *cutscene_pool_647644;
extern int cutscene_VoiceHandles_647648[4];
/* The cutscene camera (0x647658). Its .pos (0x647668) and .matrix (0x647680)
 * are the camera position and the camera matrix the player loop resolves every
 * frame; viewport_States_705000[0].activeCamera points at it. */
extern camera_state cutscene_CameraState_647658;
extern uint16_t cutscene_BaseXResolution_647750;
extern uint8_t cutscene_YWingOverlayEnabled_647754;
extern struct hal_color_rgba cutscene_tintColor_647758;
extern uint16_t cutscene_EntryCursor_64775C;
/**
 * @brief The scene object at 0x647760 -- a full 68-byte hal_object.
 *
 * The decompiler types this address as a 48-byte @c hal_cache_ref and leaves the
 * following 20 bytes (0x647790..0x6477A4) as an unnamed gap, but the gap is
 * part of the same object: 0x6477A4 - 0x647760 = 0x44 = sizeof(hal_object).
 * HAL walks it as a hal_object and writes @c solidCmdList / @c transCmdList
 * at +0x34 / +0x38, i.e. inside that gap. Declared as 48 bytes, those two
 * writes land on whatever the linker placed next -- which was
 * cutscene_Backdrop_6477AC, silently zeroed once per frame.
 *
 * The first eleven words keep the @c consumerState naming the cutscene code
 * already writes through, so the initialisation stays byte-for-byte; in
 * hal_object terms word 3 is @c flags (set to 0x49000000, whose 0x40000000
 * bit selects HAL's "special" build path).
 */
struct cutscene_scene_object
{
    int   consumerState[11];  /* +0x00 -- hal_object next/flags/... */
    int   clearFlag;          /* +0x2C */
    int   frameId;            /* +0x30 */
    void *solidCmdList;       /* +0x34 */
    void *transCmdList;       /* +0x38 */
    void *cachedBlocks;       /* +0x3C */
    void *cachedDrawList;     /* +0x40 */
};

extern struct cutscene_scene_object cutscene_HalObject_647760;
extern int cutscene_InstrPreloadCount_6477A4;
extern uint8_t cutscene_BackdropIdCounter_6477A8;
extern struct backdrop *cutscene_Backdrop_6477AC;
extern uint8_t cutscene_FadeOutHoldCounter_6477B0;

/* cutscene-owned string / rodata constants (cutscene_globals.c) */
extern char CUTSCENE_C_5EDFD8[];
extern char PL_CRAFTS_VWING_PATH_5EDFB8[];
extern char PL_CRAFTS_VWING_PATH_5EDFC8[];
extern char CUT_OBJS_5EE00C[];
extern char PL_CRAFTS_T16_PATH_5EE018[];
extern char CUTSCENE_C_5EE028[];
extern char WORLD_NODE_ID_NEQ_NODEL_NIL_5EE05C[];
extern char BIG_COR_5EE078[];
extern char IMP_STUFF_ATST_PATH_5EE080[];
extern char IMP_STUFF_ATAT_PATH_5EE090[];
extern char IMP_STUFF_WRLD_DVFX_PATH_5EE0A0[];
extern char NIN_PC_5EE0B4[];
extern char F5_5EE0BC[];
extern char FACTOR_5EE0C0[];
extern char L_5EE0C8[];
extern char ASTERIX_5EE0CC[];
extern char L_5EE0D0[];
extern char PL_CRAFTS_VWING_PATH_5EE0D4[];
extern char PL_CRAFTS_RMOBIL_PATH_5EE0E4[];
extern char CUTSCENE_C_5EE0F8[];
extern char CUT_OBJS_I_SIMPLEINSTANCE_5EE12C[];
extern char CUTSCENE_C_5EE148[];
extern char CUT_OBJS_I_INSTANCE_5EE17C[];
extern char CUTSCENE_C_5EE194[];
extern char CUT_OBJS_I_CRAFTFX_5EE1C8[];
extern char CUTSCENE_C_5EE1DC[];
extern char CUT_ANIMDATA_LOD_INDEX_5EE210[];
extern char L_5EE228[];
extern char CUTSCENE_C_5EE22C[];
extern char PARENT_5EE260[];
extern char CUTSCENE_C_5EE268[];
extern char FALSE_5EE29C[];
extern char CUTSCENE_C_5EE2C4[];
extern char GROUP_NEQ_0XFFFF_5EE2F8[];
extern char CUTSCENE_C_5EE308[];
extern char I_LT_8_5EE33C[];
extern char DATA_5EE344[];
extern char DATA2_5EE34C[];
extern char GAME_TXT_5EE354[];
extern char WNGROT_A_5EE360[];
extern char WNGROT_B_5EE36C[];
extern char WNGROT_A_5EE378[];
extern char WNGROT_B_5EE384[];
extern char I_GTU_HI_5EE390[];
extern char I_GTU_HI_DST_5EE39C[];
extern char I_MTU_HI_5EE3AC[];
extern char I_GTU_HI_DST_5EE3B8[];
extern char MEGATURRET_5EE3C8[];
extern char MEGATURDST_5EE3D4[];
extern char R_TUR_HI_5EE3E0[];
extern char R_TUR_DST_5EE3EC[];
extern char B_TTU_HI_5EE3F8[];
extern char B_TTU_DST_5EE404[];
extern char BLD_A_DST_5EE410[];
extern char BLD_B_DST_5EE41C[];
extern char BLD_C_DST_5EE428[];
extern char FUELTNK_DST_5EE434[];
extern char FRONTEND_CUT_YWNG_CUT_YWNG_PATH_5EE440[];
extern char CUT_YWNG_5EE45C[];
extern char B_FAC_HI_5EE468[];
extern char B_FAC_HI_5EE474[];
extern char B_PWRTRAN_HI_5EE480[];
extern const char CB_TRNS8_5EE490[];
extern char B_20SB_HI_5EE49C[];
extern char I_MISSILE_5EE4A8[];
extern char CUTSCENE_C_5EE4B4[];
extern char FIRE_COLORS_I_5EE4E8[];
extern char CUTSCENE_C_5EE4F8[];
extern char CUT_OBJS_ID_INSTANCE_NEQ_NULL_5EE52C[];
extern char PL_CRAFTS_XWING_PATH_5EE54C[];
extern char PL_CRAFTS_YWING_PATH_5EE55C[];
extern char PL_CRAFTS_AWING_PATH_5EE56C[];
extern char PL_CRAFTS_VWING_PATH_5EE57C[];
extern char PL_CRAFTS_SNOWSPEEDER_PATH_5EE58C[];
extern char PL_CRAFTS_FALCON_PATH_5EE5A4[];
extern char TIE_INTER_5EE5B8[];
extern char PL_CRAFTS_T16_PATH_5EE5C4[];
extern char KOELSCH_5EE5D4[];
extern char B_5EE610[];
extern char CUTSCENE_C_5EE5DC[];
extern char B_IMAGE_5EE654[];
extern char CUTSCENE_C_5EE620[];
extern char B_MATERIALIDS_5EE694[];
extern char CUTSCENE_C_5EE660[];
extern char B_LAYER_5EE6D8[];
extern char CUTSCENE_C_5EE6A4[];
extern char B_LAYER_MAP_5EE718[];
extern char CUTSCENE_C_5EE6E4[];
extern char P____PATTERN_5EE728[];
extern char P____PATTERN_5EE7EC[6];
extern char P____PATTERN_5EE7FC[6];
extern char Q_FORMAT_5EE730[];
extern char TEX_INFO_DATA_0_5EE76C[];
extern char CUTSCENE_C_5EE738[];
extern char B_MATERIALIDS_I_NEQ_HAL_MATERR_5EE7C4[];
extern char CUTSCENE_C_5EE790[];
extern char XSIZE_AND_63_EQ_ZERO_AND_YSIZE_AND_15_EQ_ZERO_5EE838[];
extern char CUTSCENE_C_5EE804[];
extern char B_5EE894[];
extern char CUTSCENE_C_5EE860[];
extern char B_MATERIALIDS_5EE8CC[];
extern char CUTSCENE_C_5EE898[];
extern char L_5EE910[];
extern char CUTSCENE_C_5EE8DC[];
extern char L_MAP_5EE948[];
extern char CUTSCENE_C_5EE914[];
extern char TEX_INFO_DATA_0_5EE984[];
extern char CUTSCENE_C_5EE950[];
extern char B_MATERIALIDS_0_NEQ_HAL_MATERR_5EE9CC[];
extern char CUTSCENE_C_5EE998[];

/* ================================================================== */
/*  cutscene-owned tables defined outside the main globals block       */
/* ================================================================== */

extern int16_t  cutscene_PageIdTable_5ECD40[104];
/** @brief 3D audio listener published at the cutscene camera (cutscene_globals.c). */
extern snd_Listener listener;

/* ================================================================== */
/*  Cross-module data globals                                          */
/*                                                                     */
/*  message_GroupIds_7071A0: message/message.h. game_CheatFlags_704248: */
/*  game/state.h. app_settings_5F8898: app/app.h.                      */
/*  explosions_Explo2Mats_704120: explosions/explosions.h.             */
/*  game_Options_704240, game_Volumes_704250: game/settings.h.         */
/*  game_levelId_704264, game_CorelliaMedalCutscene_70426C:            */
/*  game/game_mission_infra.h. game_ThreadIndex_704FF0,                */
/*  game_DataResourceId_7051F0, render_FrameCounter_704FE4:            */
/*  game/game.h. game_LevelState_704220: game/level_state.h.           */
/*  particle_MaterialList_704CC4 / particle_ColorPalette_704CC8:       */
/*  particle/particle.h.                                               */
/* ================================================================== */

/* game_PlayerCraftKind_704221 (game_LevelState_704220 + 1): game/level_state.h. */

/* world.lib globals and callees (world_NodeId_704260, the fog and clear
 * colour globals, world_LevelMaxTiles_5EDF68, render_StateFlags_704FE8,
 * world_LoadLevel_4D7BE6 ...): world/world.h. */

/* Viewport state table and flags: no public owner header declares them yet
 * (struct viewport_state is mirrored above). */
extern struct viewport_state viewport_States_705000[8];
extern uint32_t viewport_StateFlags_70512C;

/* Every other callee is declared by its owner's public header (see the
 * include block at the top of this file). */

#ifdef __cplusplus
}
#endif
