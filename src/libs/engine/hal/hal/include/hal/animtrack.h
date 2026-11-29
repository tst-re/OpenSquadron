#pragma once

/**
 * @file animtrack.h
 * @brief HAL animation tracks: a 32-slot pool. Each track plays animation data
 *        on a scene-node hierarchy; every channel caches, per node, a key and a
 *        weight found by binary search over 4.12 key times, and the evaluator
 *        decodes them into 4x3 transforms (pivot / scale / rotation / translation).
 *
 * Slot ids are 1-based: slot s is hal_AnimTrackPool_6DE2E8[s - 1], 0 means none.
 *
 * Original: hal.c (Star Wars: Rogue Squadron 3D, engine "Scoundrel").
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct hal_scene_node;
struct math_matrix4x3;

/** @brief Cached key index and interpolation weight of one node -- 8 bytes. */
struct hal_anim_key_state {
    int   key;
    float weight;
};
_Static_assert(sizeof(struct hal_anim_key_state) == 8, "hal_anim_key_state must be 8 bytes");

/** @brief Playback state of one channel -- 16 bytes. */
struct hal_anim_channel {
    float                      time;      /**< +0x00 last normalised time; no reader. */
    float                      duration;  /**< +0x04 time that maps to normalised 1.0. */
    uint8_t                    enabled;   /**< +0x08 byte accesses only. */
    char                       pad_09[3]; /**< +0x09. */
    struct hal_anim_key_state *keyState;  /**< +0x0C nodeCount entries; only [0] is initialised. */
};
_Static_assert(sizeof(struct hal_anim_channel) == 16, "hal_anim_channel must be 16 bytes");
_Static_assert(offsetof(struct hal_anim_channel, enabled) == 0x08, "hal_anim_channel.enabled must be at +0x08");
_Static_assert(offsetof(struct hal_anim_channel, keyState) == 0x0C, "hal_anim_channel.keyState must be at +0x0C");

/** @brief Keyframe streams of one node in the animation file -- 28 bytes. */
struct hal_anim_data_node {
    int      keyCount;     /**< +0x00. */
    uint8_t  flags;        /**< +0x04 interpolate: 1 pivot, 2 scale, 4 rotation, 8 translation. */
    char     pad_05[3];    /**< +0x05. */
    int16_t *keyTimes;     /**< +0x08 4.12. */
    int16_t *pivot;        /**< +0x0C [3], 8.8. */
    int16_t *scale;        /**< +0x10 [3], 4.12. */
    int16_t *rotation;     /**< +0x14 [4] x,y,z,w, 4.12. */
    int16_t *translation;  /**< +0x18 [3], 8.8. */
};
_Static_assert(sizeof(struct hal_anim_data_node) == 28, "hal_anim_data_node must be 28 bytes");
_Static_assert(offsetof(struct hal_anim_data_node, translation) == 0x18, "hal_anim_data_node.translation must be at +0x18");

/** @brief One channel of the animation file -- 16 bytes. */
struct hal_anim_data_channel {
    struct hal_anim_data_node *nodes;     /**< +0x00. */
    char                       unk_04[10];/**< +0x04 never accessed. */
    uint16_t                   nodeCount; /**< +0x0E. */
};
_Static_assert(sizeof(struct hal_anim_data_channel) == 16, "hal_anim_data_channel must be 16 bytes");
_Static_assert(offsetof(struct hal_anim_data_channel, nodeCount) == 0x0E, "hal_anim_data_channel.nodeCount must be at +0x0E");

/** @brief Animation file header -- 8 bytes. */
struct hal_anim_data {
    unsigned int                  channelCount; /**< +0x00. */
    struct hal_anim_data_channel *channels;     /**< +0x04. */
};
_Static_assert(sizeof(struct hal_anim_data) == 8, "hal_anim_data must be 8 bytes");

/** @brief One animation-track pool slot -- 20 bytes. */
struct hal_anim_track {
    struct math_matrix4x3  **nodeTransforms; /**< +0x00 output matrix per node. */
    int                      nodeCount;      /**< +0x04 entries in nodeTransforms and keyState. */
    struct hal_anim_data    *animData;       /**< +0x08 relocated animation data. */
    struct hal_anim_channel *channels;       /**< +0x0C. */
    uint8_t                  active;         /**< +0x10. */
    uint8_t                  ownsTransforms; /**< +0x11 free nodeTransforms with the track. */
    char                     pad_12[2];      /**< +0x12. */
};
_Static_assert(sizeof(struct hal_anim_track) == 20, "hal_anim_track must be 20 bytes");
_Static_assert(offsetof(struct hal_anim_track, active) == 0x10, "hal_anim_track.active must be at +0x10");
_Static_assert(offsetof(struct hal_anim_track, ownsTransforms) == 0x11, "hal_anim_track.ownsTransforms must be at +0x11");

extern const unsigned int      hal_AnimTrackPoolSize_5E2EE8;
extern struct hal_anim_track   hal_AnimTrackPool_6DE2E8[32];
extern struct math_matrix4x3 **hal_AnimTransformCursor_6DE568;

/**
 * @brief Mark all 32 track slots free.
 * @return Always 1.
 * @details Frees nothing.
 */
char hal_ResetAnimTrackPool_583920(void);

/**
 * @brief Claim the first free track slot and allocate its channels.
 * @param nodeTransforms Output table, one matrix pointer per animated node.
 * @param animData Relocated animation data.
 * @param nodeCount Entries in nodeTransforms and in each keyState.
 * @return Slot id 1..32, or 0 if the pool is full.
 */
int __fastcall hal_AllocAnimationTrack_583960(struct math_matrix4x3 **nodeTransforms,
                                              struct hal_anim_data *animData,
                                              int nodeCount);

/**
 * @brief Create a track that animates a scene-node hierarchy.
 * @param rootNode First node of the hierarchy.
 * @param animData Relocated animation data.
 * @return Slot id, or 0 (the transform table then leaks).
 */
int __fastcall hal_CreateSceneAnimTrack_583A70(struct hal_scene_node *rootNode,
                                               struct hal_anim_data *animData);

/**
 * @brief Store &node->localTransform of a node, its children, then its siblings.
 * @param node First sibling.
 *
 * Original: hal.c
 */
void hal_CollectNodeTransforms_583AC0(struct hal_scene_node *node);

/**
 * @brief Convert the offsets of a loaded animation file into pointers, in place.
 * @param animData File image; offsets are relative to its start.
 * @details Runs once per load: nothing guards a second call.
 */
void hal_RelocateAnimData_583B00(struct hal_anim_data *animData);

/**
 * @brief Free a track: each keyState, the channel array, and the transform table if owned.
 * @param slot Slot id 1..32.
 * @details The slot is not validated.
 */
void __fastcall hal_FreeAnimationTrack_583C00(unsigned int slot);

/**
 * @brief Enable one channel of a track.
 * @param slot Slot id.
 * @param channelIdx Channel index, unchecked.
 * @return Packed handle (slot << 16) + channelIdx, or 0 for an inactive slot.
 */
int __fastcall hal_EnableTrackChannel_583C80(unsigned int slot, int channelIdx);

/**
 * @brief Test that a slot id is in 1..32 and active.
 * @param slot Slot id.
 * @return True if the slot is in use.
 */
bool __fastcall hal_IsTrackSlotActive_583CC0(unsigned int slot);

/**
 * @brief Disable a channel from its packed handle.
 * @param packedHandle Handle from hal_EnableTrackChannel_583C80. Inactive slot: no-op.
 */
void __fastcall hal_DisableTrackChannel_583CE0(unsigned int packedHandle);

/**
 * @brief Seek one channel to a normalised time and cache key and weight per node.
 * @param slot Slot id, validated by the caller.
 * @param channelIdx Channel index.
 * @param time Normalised time, 1.0 = 4096 ticks.
 */
void __fastcall hal_SetTrackChannelTime_583D10(unsigned int slot, unsigned int channelIdx, float time);

/**
 * @brief Seek every channel, enabled or not, to a time in duration units.
 * @param slot Slot id; inactive: no-op.
 * @param time Time in the units of hal_SetTrackDuration_583F20.
 */
void __fastcall hal_SetTrackTime_583E90(unsigned int slot, float time);

/**
 * @brief Set the duration of every channel of a track.
 * @param slot Slot id; inactive: no-op.
 * @param duration Time that maps to normalised 1.0.
 */
void __fastcall hal_SetTrackDuration_583F20(unsigned int slot, float duration);

/**
 * @brief Write the node matrices of every enabled channel from the cached keys.
 * @param slot Slot id; inactive: no-op.
 */
void __fastcall hal_EvaluateTrackMatrices_583F70(unsigned int slot);

#ifdef __cplusplus
}
#endif
