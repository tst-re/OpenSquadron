#pragma once

/**
 * @file audio.h
 * @brief AUDIO module -- AudioGroup bring-up + song-table management.
 *
 * Brings up the MusyX AudioGroup (loads proj/pool/sdir/samp.SND, registers the
 * boot instrument program, applies user volumes) and manages a 16-slot song
 * cache loaded on demand from the DATA archive.
 *
 * Original source file: audio.c (frontend audio).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/** @brief Song-id -> resource-name mapping row. Original: audio_theme (8 B). */
struct audio_theme {
    int   id;       /**< +0x00 song id (-1 terminates the table). */
    char *name;     /**< +0x04 resource basename (-> "sound/<name>_SNG"). */
};
_Static_assert(sizeof(struct audio_theme) == 8, "audio_theme must be 8 bytes");

/** @brief Loaded-song cache slot. Original: audio_song_entry (8 B). */
struct audio_song_entry {
    int   id;        /**< +0x00 song id, or -1 when the slot is free. */
    void *song_data; /**< +0x04 cached resource buffer. */
};
_Static_assert(sizeof(struct audio_song_entry) == 8, "audio_song_entry must be 8 bytes");

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

/** @brief Song-id -> name table (terminated by id == -1). Original: 0x5F4E50. */
extern struct audio_theme audio_Themes_5F4E50[97];

/** @brief 16-slot loaded-song cache. Original: 0x64ADF0. */
extern struct audio_song_entry audio_SongTab_64ADF0[16];

/* 3D sound listener state (audio_listener.c). The element types are only
 * forward-declared here: include math/types.h (math_vec3) to use them. */
struct snd_Listener;
struct math_vec3;

/** @brief Camera-driven snd_ listener slot. Original: 0x64AD58. */
extern struct snd_Listener audio_SndListenerSlot_64AD58;
/** @brief Listener position of the previous frame (velocity base). Original: 0x64ADE0. */
extern struct math_vec3 audio_ListenerPrevPos_64ADE0;
/** @brief Current listener / eye position (matrix.m[9..11]). Original: 0x707A80. */
extern struct math_vec3 audio_ListenerPos_707A80;
/** @brief Listener forward vector (camera local Z column). Original: 0x707AA0. */
extern struct math_vec3 audio_ListenerForward_707AA0;
/** @brief Listener up vector (negated camera local Y column). Original: 0x707AB0. */
extern struct math_vec3 audio_ListenerUp_707AB0;
/** @brief Listener velocity (clamped to 37.5). Original: 0x707AC0. */
extern struct math_vec3 audio_ListenerVelocity_707AC0;

/* ------------------------------------------------------------------ */
/*  Functions                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Bring up the audio subsystem + apply user volumes.
 *
 * Original: audio.c
 */
void __cdecl audio_Init_45D2B0(void);

/**
 * @brief Stop voices + release bank resources.
 *
 * Original: audio.c
 */
void __cdecl audio_WaitAndFree_45D440(void);

/**
 * @brief Switch the active AudioGroup instrument program.
 * @param program AudioGroup program id to activate.
 * @return Always 1.
 *
 * Original: audio.c
 */
int __cdecl audio_SetInstrument_45D488(uint16_t program);

/**
 * @brief Load a song's resource data into the 16-slot song table.
 * @param threadId Resource-loader thread id.
 * @param songId Song id to load.
 * @return 1 if loaded (or already cached), 0 if the id is unknown, no slot is free, or the file is missing or cannot be
 *         read (logged). A song that was not loaded takes no slot.
 * @details No-op if the song is already cached. Otherwise finds a free slot, resolves the song id to
 *          its theme name, builds "sound/<name>_SNG", and loads it from the DATA archive into a freshly
 *          allocated buffer.
 *
 * Original: audio.c
 */
int __cdecl audio_LoadSong_45D4B4(int threadId, int songId);

/**
 * @brief Free song-data slot(s) in the song table.
 * @param songId Song id, or -1 to free every loaded slot.
 *
 * Original: audio.c
 */
void __cdecl audio_FreeSongs_45D624(int songId);

/**
 * @brief Look up a loaded song's data pointer by id.
 * @param songId Song id to look up.
 * @return Cached song-data buffer, or NULL if not loaded. @c snd_StartSongPageLocked_597258 starts no song for NULL.
 *
 * Original: audio.c
 */
void *__cdecl audio_GetSongData_45D6C0(int songId);

/**
 * @brief Register the 3D sound listener at viewport 0's active camera.
 */
void __cdecl audio_AddSndListener_45D380(void);

/**
 * @brief Unregister the 3D sound listener.
 */
void __cdecl audio_RemoveSndListener_45D431(void);

/**
 * @brief Per-frame update of the 3D sound listener from viewport 0's active camera (position, velocity,
 *        forward, up).
 * @param dt Frame time step in seconds.
 */
void __cdecl audio_PublishListener_45D6FF(float dt);

/**
 * @brief Snapshot the active camera's eye position (zero next velocity).
 */
void __cdecl audio_PublishEyePosition_45D89B(void);

#ifdef __cplusplus
}
#endif
