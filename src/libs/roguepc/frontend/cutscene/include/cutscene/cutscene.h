#pragma once

/**
 * @file cutscene.h
 * @brief Public API for cutscene.lib -- the frontend scripted-camera cutscene
 *        playback subsystem.
 *
 * Loads a per-mission cutscene script, drives a spline camera + per-craft object
 * transforms, dispatches a per-frame timeline (speech / song / voice / camera
 * shot / projectile / scripted FX), and manages backdrops, wing-rotators, the
 * fx-event ring, and the close-of-cutscene fade.
 *
 * Original module: cutscene.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include <stdint.h>
#include <stdbool.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct hal_scene_view;      /* hal/view.h */
struct cutscene_data;       /* cutscene_internal.h */
struct cutscene_entry;      /* cutscene_internal.h */
struct cutscene_keyframe;   /* cutscene_internal.h */
struct cutscene_fx_event;   /* cutscene_internal.h */
struct hob_meshdef0;        /* object/object_types.h */
struct hal_scene_view;         /* object/object_types.h */
struct object_part;         /* object/object_types.h */
struct object_instance_hdr; /* object/object_types.h */
struct hob_node;            /* object/object_types.h */
struct message_object;      /* message/message.h */
struct backdrop;            /* backdrop/types.h */
struct layer;               /* layers/types.h */
struct layers_pool;         /* layers/types.h */

/** @brief Cutscene script slot of a level. Original: cutscene_type. */
enum cutscene_type
{
    CUTSCENE_INTRO   = 0x0,
    CUTSCENE_EXTRP   = 0x1,
    CUTSCENE_SPECIAL = 0x2,
};

/**
 * @brief Play one cutscene script to completion (the cutscene player loop).
 * @param levelIndex Level id (game_level_id).
 * @param cutsceneTypeId Script slot (enum cutscene_type).
 * @param controllerIndex Controller polled for the skip buttons.
 * @details Returns at once when no script exists for (@p levelIndex, @p cutsceneTypeId). Otherwise
 *          forces full volumes for SPECIAL / demo playback, starts the session, then runs the per-frame
 *          loop (input poll, timeline, camera spline, objects, fx, water / texture animation,
 *          subtitles, render) until the fade-out that starts at the end of the script, on a skip button
 *          or on the auto-skip flag has finished. Tears the session down, restores the volumes and
 *          marks the cutscene seen.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_Play_429778(uint16_t levelIndex, uint8_t cutsceneTypeId, uint8_t controllerIndex);

/**
 * @brief Derive the medal tier from the per-level medal ranks and play the Corellia SPECIAL cutscene.
 * @param levelMedalRanks 16 per-level medal ranks (0 = none .. 3).
 * @param controllerIndex Forwarded to cutscene_Play_429778.
 * @details The tier is 1 when every one of the 16 levels has a medal, 2 when every one has rank 2 or
 *          better, 3 when every one has rank 3; it is published in cutscene_DifficultyTier_647620
 *          before cutscene_Play_429778(3, SPECIAL).
 */
void __cdecl cutscene_PlaySpecial_4296A0(uint8_t *levelMedalRanks, uint8_t controllerIndex);

/**
 * @brief Returns the cutscene camera's current world-space position.
 */
math_vec3 *cutscene_GetActiveViewPos_42A0A8(void);

/**
 * @brief Tell whether a cutscene script exists for (level, type).
 * @param levelIndex Level id.
 * @param cutsceneTypeId Script slot (enum cutscene_type).
 * @return 1 when the script exists, else 0.
 * @details Intro and extro scripts exist for the levels below Beggar's Canyon (16); SPECIAL scripts
 *          exist for Corellia (3, the medal ceremony) and the LEC logo level (19).
 */
char __cdecl cutscene_HasScript_42A0B2(uint8_t levelIndex, uint8_t cutsceneTypeId);

/**
 * @brief Load "cuts/id<level>_<type>" and prepare its objects.
 * @param levelIndex Level id.
 * @param cutsceneTypeId Script slot (enum cutscene_type).
 * @return The loaded script.
 *
 * Quirk: the binary pushes a stray 0x5DC0 before tileCache_OnLevelReady, which takes no argument
 *        (0x42A40A).
 * Original: cutscene.c
 */
struct cutscene_data *__cdecl cutscene_LoadData_42A133(uint8_t levelIndex, uint8_t cutsceneTypeId);

/**
 * @brief Per-session teardown placeholder (no-op).
 */
void cutscene_TeardownExtras_42A460(void);

/**
 * @brief Load the level world and the level-specific cutscene extras.
 * @param levelIndex Level id.
 * @details Sets the fog, loads the world (tile budget per level), the LOD distances and the world
 *          message node, then per level: Nonnah fog, Corellia medal ceremony backdrop and fire
 *          palettes, Construction Yards walker models, Calamari devastator fx, LEC logo backdrops and
 *          fog. Finally weapons, texture animation, shadows, particles and speech are initialised.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_InitLevel_42A465(uint8_t levelIndex);

/**
 * @brief Per-level teardown (speech + world unload).
 */
void cutscene_ShutdownLevel_42A719(void);

/**
 * @brief Reset the per-frame scene lists and the RENDER payload.
 * @param sceneView Cutscene scene view.
 * @param cameraMatrix Camera matrix resolved for this frame.
 * @details Clears the scene view's root and the four scene-list heads, points the render cache (the
 *          MSG_EVENT_RENDER payload) at them, at the clip list and at the scene object, stores the
 *          compact camera pose, resets the scene-root sentinel block (local transform = identity at the
 *          camera position) and the scene object (flags 0x49000000), then clears the object's HAL
 *          cache.
 */
void __cdecl cutscene_BeginSceneFrame_42A728(struct hal_scene_view *sceneView, math_matrix4x3 *cameraMatrix);

/**
 * @brief Ping the render groups and the world node with MSG_EVENT_RENDER and hang the collected object
 *        list under the scene-root sentinel.
 * @param sceneView Cutscene scene view (its root becomes the sentinel block).
 */
void __cdecl cutscene_TickSceneNodes_42A891(struct hal_scene_view *sceneView);

/**
 * @brief Build the frame's draw commands.
 * @param view Cutscene scene view.
 * @param levelIndex Level id (selects the clear mode).
 * @details During the shot-switch freeze frames: a black clear with subtitles only. Otherwise: the main
 *          scene with the backdrop layers, the aux list (one node further when
 *          cutscene_DoubleSceneRoot_646820 is set), the top layers with the subtitles, then the Y-Wing
 *          HUD overlay with its own near/far clip.
 */
void __cdecl cutscene_RenderFrame_42A96D(struct hal_scene_view *view, uint8_t levelIndex);

/**
 * @brief Evaluate one camera shot at progress @p t.
 * @param sceneView Cutscene scene view (fov and view matrix written).
 * @param data Loaded cutscene script.
 * @param shotIndex Camera shot (0..5).
 * @param outMatrix Camera matrix out; the player passes &cutscene_CameraState_647658.matrix.
 * @param t Normalised progress.
 * @return &cutscene_out_647638, the camera position.
 * @details Interpolates the shot's fov (8 fps rate, endpoint allowed), position (8 fps) and axis /
 *          angle (2.5 fps, endpoint allowed) channels, scales the position by 0.25, builds the camera
 *          matrix (letterbox Y scale, axis-angle rotation, translation) into @p outMatrix, makes
 *          cutscene_CameraState_647658 the active camera of viewport 0, stores the position in its pos,
 *          inverts the matrix into the scene view and places the Y-Wing HUD overlay.
 */
math_vec3 *__cdecl cutscene_ResolveCameraSpline_42ABE1(struct hal_scene_view *sceneView, struct cutscene_data *data, uint8_t shotIndex, math_matrix4x3 *outMatrix, float t);

/**
 * @brief Sample one keyframe channel at progress @p t with a Catmull-Rom spline through four frame-rate
 *        samples.
 * @param keyframeBase First keyframe of the channel.
 * @param out Sampled value.
 * @param t Normalised progress.
 * @param maxFps Sampling rate divisor of the frame grid.
 * @param allowEndpoint Non-zero keeps the spline while the time lock is set.
 * @details The channel is sampled (cutscene_FindKeyframe_42B12F) at the four frame times around t on a
 *          grid of totalFrames / maxFps steps; the spline weights of u = (t - s1) / max(s2 - s1, 5e-05)
 *          combine the samples. Near the ends (s0 < 0, s2 > 1 or s3 > 1) or with the time lock set and
 *          @p allowEndpoint clear, the plain keyframe value at t is used instead.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_InterpolateChannel_42AED3(struct cutscene_keyframe *keyframeBase, float *out, float t, float maxFps, char allowEndpoint);

/**
 * @brief Evaluate a keyframe channel linearly at @p t.
 * @param keyframeBase First keyframe of the channel.
 * @param out Evaluated value.
 * @param t Time to evaluate.
 * @return Index of the keyframe used.
 * @details Finds the first keyframe whose time is > t, steps back one (not below 0) and evaluates value
 *          + slope * (t - time) (in double, rounded to float). The channel has no length: the walk
 *          relies on a keyframe with a time past every t that is asked for.
 *
 * Original: cutscene.c
 */
uint16_t __cdecl cutscene_FindKeyframe_42B12F(struct cutscene_keyframe *keyframeBase, float *out, float t);

/**
 * @brief Load (pass 0) or instantiate (pass 1) the craft models of every craft slot (flag 0x80).
 * @param data Loaded cutscene script.
 * @param levelIndex Level id.
 * @param allocPass 0 = load the models, non-zero = create the instances.
 * @details The slot path is trimmed, its file name (past "l_") matched against the craft type table
 *          ("***" ends it). Pass 0 loads each distinct model once ("l_" paths load nothing). Pass 1
 *          stores the craft type, allocates a deep copy (flag 0x10) or an instance, its craft fx,
 *          shadow, animation track, hides cinematic-only craft when option bit 0 is clear and spawns
 *          the devastator vortexes.
 *
 * Quirk: the lower-casing loop steps by two, so only every other character of the name is lowered
 *        (0x42B39C, 0x42B408).
 * Original: cutscene.c
 */
void __cdecl cutscene_LoadCraftModels_42B1C2(struct cutscene_data *data, uint8_t levelIndex, char allocPass);

/**
 * @brief Compare the first @p n characters of two strings.
 * @param s1 First string.
 * @param s2 Second string.
 * @param n Number of characters (a NUL does not stop the compare).
 * @return 1 when they differ, 0 when equal.
 *
 * Original: cutscene.c
 */
char __cdecl cutscene_StrnDiffer_42BC9E(const char *s1, const char *s2, unsigned int n);

/**
 * @brief Per-frame object pass: transforms, scene linkage, shadows, visibility, animation and glows.
 * @param camera Cutscene camera (the scene view seen as a hal_scene_view).
 * @param dataPtr Loaded cutscene script.
 * @param t Normalised progress.
 * @param dt Frame time in seconds.
 * @details Resolves every slot's transform (into the instance's part matrix for craft slots, flag 0x80,
 *          else into the slot's scratch part), composes the parent chains, clears the links, then hangs
 *          root slots (parent 0x3F) on the camera's visibility list and child slots under their
 *          parent's scratch part, projecting the shadow of visible shadow-casting craft. Craft outside
 *          the frustum or hidden are removed from the scene again; visible ones get their animation
 *          track time, craft fx and glow anchors updated.
 */
void __cdecl cutscene_TickObjectsAndShadows_42BCF4(struct hal_scene_view *camera, struct cutscene_data *dataPtr, float t, float dt);

/**
 * @brief Build one slot's local transform at progress @p t.
 * @param data Loaded cutscene script.
 * @param objectIndex Slot index.
 * @param outMatrix Local transform out.
 * @param t Normalised progress.
 * @return &cutscene_PositionScratch_646240, the slot's scaled position.
 * @details Animated slots (flag 0x40) interpolate position / scale (6 fps grid) and pivot / axis /
 *          angle (3.5 fps grid) channels; static slots read the values stored in the slot. Position and
 *          pivot are scaled by 0.25. Craft slots (flag 0x80) scale by 2/9 times the craft type's scale
 *          (or use the type's scale alone for "l_" paths), other slots by 1. The matrix is
 *          translate(-pivot), [Y 180 for types 26/27], axis-angle rotation, uniform scale, [end-medal
 *          scale for type 27], translate(pivot + position).
 *
 * Original: cutscene.c
 */
math_vec3 *__cdecl cutscene_ResolveObjectTransform_42C402(struct cutscene_data *data, uint8_t objectIndex, math_matrix4x3 *outMatrix, float t);

/**
 * @brief Append a part to the end of its parent's child list.
 * @param instLinks links[] of the part to append (the part itself).
 * @param parentPart Parent part.
 * @details links[0] is the next sibling, links[1] the previous one, links[2] the parent and links[3]
 *          the first child.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_AppendInstanceToParent_42C8B3(struct object_part **instLinks, struct object_part *parentPart);

/**
 * @brief Unlink a part from the camera's visibility list or from its parent's child list.
 * @param camera Cutscene camera.
 * @param inst Part to unlink.
 * @details The camera list is searched first (head: the head moves on; inside: the part is unlinked
 *          from its neighbours). Otherwise the part must have a parent (asserted: "parent") whose child
 *          list contains it (asserted: "FALSE", then the function returns).
 *
 * Quirk: when the parent assert fails the binary goes on and reads through the NULL parent.
 * Original: cutscene.c
 */
void __cdecl cutscene_RemoveInstanceFromScene_42C917(struct hal_scene_view *camera, struct object_part *inst);

/**
 * @brief Dispatch every timeline entry that is due at @p frame.
 * @param data Loaded cutscene script.
 * @param frame Current frame index.
 * @param activeShot Camera shot in use before this frame.
 * @param startProgressT Current normalised progress (start of a wing-rotator animation scheduled on
 *       this frame).
 * @param silentPass Non-zero suppresses speech and voice entries.
 * @return The camera shot to use (changed by SWITCH_SHOT entries).
 *
 * Quirk: the do/while compares the cursor with the entry count only after the first dispatch, and an
 *        unknown SPAWN_FX_AT_OBJ sub-type jumps straight to the cursor increment.
 */
char __cdecl cutscene_TickTimeline_42CA35(struct cutscene_data *data, unsigned int frame, char activeShot, float startProgressT, char silentPass);

/**
 * @brief Look up the synth program (song group) of a song id.
 * @param songId Song id.
 * @return The program, or 0xFFFF when the song is not in the table.
 * @details Linear search of the 94-entry cutscene_SongPrograms_5ECE10 table; asserts ("group !=
 *          0xffff") when the song is not listed.
 *
 * Original: cutscene.c
 */
int __cdecl cutscene_LookupSongProgram_42D55F(int songId);

/**
 * @brief Preload the instrument banks and songs of every PLAY_SONG entry.
 * @param data Loaded cutscene script (entries are rewritten in place).
 */
void __cdecl cutscene_PreloadSongs_42D5F0(struct cutscene_data *data);

/**
 * @brief Compose every craft slot's world transform from its parent chain.
 * @param dataPtr Loaded cutscene script.
 * @details Collects the part matrices up the parent links (at most 8, asserted "i < 8"), multiplies
 *          them root first into the slot's transform and takes the translation as the slot's position;
 *          non-craft slots get identity and the origin.
 *
 * Quirk: the assert fires after i has reached 8, and the loop then stores b[8], one past the array,
 *        before it can stop (as in the binary).
 * Original: cutscene.c
 */
void __cdecl cutscene_ComposeObjectTransforms_42D8D6(struct cutscene_data *dataPtr);

/**
 * @brief Sort the timeline entries by order (frame), ascending.
 * @param data Loaded cutscene script.
 * @details Exchange sort: every pair (i, j > i) is swapped when entries[i].order > entries[j].order, so
 *          equal orders keep no guaranteed relative order.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_SortEntriesByOrder_42DB0A(struct cutscene_data *data);

/**
 * @brief Start a cutscene session.
 * @param sceneView Cutscene scene view.
 * @param levelIndex Level id.
 * @details Saves the launch settings, letterboxes the display (margin = yRes * 70 / 480, none for the
 *          LEC logo), switches the mixer to 18 channels / 16 melodic / 6 streaming voices, registers
 *          the "data" / "data2" resources, resets the message pools and groups, starts audio, loads
 *          "game_TXT", starts the subtitles at (0, -4), sets up the scene view (fov 65, near 0.1171875,
 *          far 93.75) and creates the two layer pools.
 */
void __cdecl cutscene_StartupSession_42DBF1(struct hal_scene_view *sceneView, uint8_t levelIndex);

/**
 * @brief Per-session teardown -- restores pre-cutscene app state.
 *
 * Quirk: the "data2" handle was never stored, so the second unregister passes 0xFFFFFFFF.
 */
void cutscene_ShutdownSession_42DDF2(void);

/**
 * @brief Start the engine sound of every craft slot that has one and add the 3D listener at the camera.
 * @param data Loaded cutscene script.
 * @param cameraMatrix Initial camera matrix.
 *
 * Quirk: the listener gets the camera's forward axis as its velocity as well as its heading (the same
 *        pointer is pushed twice, 0x42E2EA / 0x42E2EE).
 */
void __cdecl cutscene_StartCraftAmbientSounds_42DE1F(struct cutscene_data *data, math_matrix4x3 *cameraMatrix);

/**
 * @brief Move the 3D listener with the camera and update the craft sounds.
 * @param data Loaded cutscene script.
 * @param cameraMatrixCols Camera matrix as four vec3 rows (row 3 = position).
 * @param dt Frame time in seconds.
 * @details The listener velocity is the camera displacement over @p dt (zero for dt <= 0), scaled down
 *          to 50 / 1.5 when its length exceeds 50. Each sounding craft source gets its displacement
 *          over dt as velocity and its master volume (0 while hidden).
 */
void __cdecl cutscene_TickAudioListener_42E358(struct cutscene_data *data, math_vec3 *cameraMatrixCols, float dt);

/**
 * @brief Clears the wing-rotator pool then seeds initial state.
 */
void cutscene_InitWingRotators_42E6A9(void);

/**
 * @brief Start a wing-rotator animation in the first free slot.
 * @param objectIndex Cutscene object whose wings rotate.
 * @param endAngleDegrees Target angle; stored minus 180.
 * @param startFrame Normalised progress at which the animation starts.
 * @param endFrame Normalised progress at which it ends.
 *
 * Quirk: startAngleDegrees is not written; the slot keeps the angle its previous animation ended on (0
 *        after cutscene_InitWingRotators_42E6A9). A full pool drops the request.
 * Original: cutscene.c
 */
void __cdecl cutscene_AllocWingRotator_42E702(int16_t objectIndex, float endAngleDegrees, float startFrame, float endFrame);

/**
 * @brief Applies all order-0 SCHEDULE_TRIGGER entries as immediate rotations.
 *
 * Original: cutscene.c
 */
void cutscene_BuildInitialWingRotators_42E792(void);

/**
 * @brief Advance every active wing-rotator animation to progress @p t.
 * @param t Normalised cutscene progress.
 * @details The slot's local time (t - start) / (end - start) is clamped below at 0 and smoothstepped;
 *          past 1 the slot finishes (startAngle = endAngle, inactive). Craft types other than 2 and
 *          15..16 only deactivate the slot.
 */
void __cdecl cutscene_TickWingRotators_42E915(float t);

/**
 * @brief Rebuild the two wing parts' matrices with a mirrored Z rotation.
 * @param wingPartA First wing part.
 * @param wingPartB Second wing part.
 * @param wingMeshA Scene node of the first part (pivot data).
 * @param wingMeshB Scene node of the second part.
 * @param rotZdegrees Rotation angle in degrees.
 * @details Per part: identity, -translate (flag 1), scale (flag 2), quaternion (flag 4), Z rotation
 *          (+angle for A, -angle for B), then the alternate plus normal translation (flags 8 and 1),
 *          the alternate translation alone (flag 8 only) or the normal translation (flag 1 only).
 *          Nothing happens unless both parts exist.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_ApplyWingRotation_42EABF(struct object_part *wingPartA, struct object_part *wingPartB, struct hob_node *wingMeshA, struct hob_node *wingMeshB, float rotZdegrees);

/**
 * @brief Check whether a model has a named anchor with at least @p subIndex + 1 frames.
 * @param instance Model instance.
 * @param name Anchor name ("a", "b", "a_b", "c_d").
 * @param subIndex Frame index asked for.
 * @return true when the anchor exists and subIndex < its frame count.
 */
bool __cdecl cutscene_HasNamedAnchor_42ECBB(struct object_instance_hdr *instance, const char *name, int subIndex);

/**
 * @brief Destroy every message object of one group.
 * @param controllerCategory Index into message_GroupIds_7071A0.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_DestroyGroupObjects_42ED6E(int controllerCategory);

/**
 * @brief Map a destructible model to its destroyed model while the remap flag is set, and blow it up.
 * @param srcPath Model name.
 * @param outDestPath Destroyed model name out (may be NULL).
 * @param spawnPos Explosion position (may be NULL).
 * @param buildingId Building kind for the Kile II mapping.
 * @return 1 when the model was mapped, else 0.
 * @details With cutscene_RemapHiToDstFlag_6475C8 set, five turret models map to their "_dst" models; on
 *          Kile II other buildings map by @p buildingId (1..4) to the building / fuel-tank wrecks, of
 *          which only every other one (by cutscene_RemapAltCounter_646828) gets an explosion. A mapped
 *          model with a spawn position spawns a large explosion trail there.
 */
char __cdecl cutscene_RemapHiTextureToDst_42EDB4(const char *srcPath, char *outDestPath, math_vec3 *spawnPos, char buildingId);

/**
 * @brief Load the Y-Wing HUD overlay model for the two cutscenes that use it (Gerrard V extro, Kile II
 *        intro); clear it otherwise.
 * @param levelIndex Level id.
 * @param cutsceneTypeId Script slot (enum cutscene_type).
 */
void __cdecl cutscene_LoadYWingOverlay_42F033(uint8_t levelIndex, uint8_t cutsceneTypeId);

/**
 * @brief Place the Y-Wing HUD overlay in front of the camera with a slow sway.
 * @param cameraPos Camera position (3 floats).
 * @param cameraOrientation Camera orientation.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_UpdateCutYWngTransform_42F09F(float *cameraPos, math_quat *cameraOrientation);

/**
 * @brief Run one scripted set-piece effect (SCRIPT_FX entry, scriptFx.effectId = effect).
 * @param entry Timeline entry (scriptFx.effectId selects the effect).
 * @details 0: fire burst on the factory "b_fac_hi"; 1: shock rings and a hit on the second factory; 3:
 *          shock rings, debris and a hit on the power transformer "b_pwrtran_hi" (aimed at its
 *          "cb_trns8" part); 4: shock rings, a hit and four huge explosion trails on "b_20sb_hi"; 5:
 *          debris, fire spheres, a smoke ring and a fire burst at a fixed point; 6 / 7: blasts at
 *          object 36; 8 / 9: periodic missile emitters at fixed points.
 */
void __cdecl cutscene_RunSpecialFx_42F171(struct cutscene_entry *entry);

/**
 * @brief Find the first object of a message group whose target name matches.
 * @param targetName Name to match (first string of the object's target).
 * @param category Index into message_GroupIds_7071A0.
 * @param outMsgId Matching message id out (may be NULL).
 * @return The matching object, or NULL.
 *
 * Original: cutscene.c
 */
struct message_object *__cdecl cutscene_FindMessageByName_42FE81(char *targetName, int category, uint16_t *outMsgId);

/**
 * @brief Clears the 64-slot fx-event ring buffer.
 */
void cutscene_ClearFxEvents_42FF1A(void);

/**
 * @brief Copy a 48-byte fx event into the first empty slot (dropped when all 64 are busy).
 * @param src Event to queue.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_QueueFxEvent_42FF4B(struct cutscene_fx_event *src);

/**
 * @brief Age and run the 64 fx-event slots.
 * @param sceneView Cutscene scene view (missiles are linked into its root).
 * @param dt Frame time in seconds.
 * @details Each live event loses @p dt of lifetime (and ends below 0), then by type: FIRE_BURST spawns
 *          a sized fire burst around the origin with a 1/param1 chance; SMOKE_RING throws debris
 *          (scaled by the remaining lifetime, at most 1); SHOCK_RING emits a fire sphere and eight fire
 *          bursts every 0.075 s; MISSILE spawns, flies and explodes a missile model; PERIODIC_EMIT
 *          queues a MISSILE event at a random point every 0.3 s.
 *
 * Quirk: FIRE_BURST divides by param1 (rand() % param1), a zero param1 divides by zero.
 */
void __cdecl cutscene_TickFxEvents_42FF98(struct hal_scene_view *sceneView, float dt);

/**
 * @brief Builds 3 procedural RGBA fire palettes for Y-Wing-tint particles.
 *
 * Original: cutscene.c
 */
void cutscene_BuildFireColorPalettes_430780(void);

/**
 * @brief Spawn a particle emitter of one preset at a position or on a craft slot.
 * @param craftSlot Slot the emitter belongs to (when no position is given).
 * @param fxType Preset (enum cutscene_craftfx_kind).
 * @param worldPos Position, or NULL for the slot's transform.
 * @param worldDir Direction, or NULL.
 * @details With @p worldPos and @p worldDir the emitter is free-standing; otherwise it takes the slot's
 *          transform, replaces the slot's previous emitter and is bound to the slot through a message
 *          subscription (moved every frame by cutscene_TickEmitterPositions_43110F). FIRE_SPARKS uses a
 *          random fire palette and its own upward particle action.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_SpawnCraftFx_430956(uint8_t craftSlot, uint8_t fxType, math_vec3 *worldPos, math_vec3 *worldDir);

/**
 * @brief Move every slot-bound emitter to its slot (offset (0, -0.1, -0.4) in slot space); release
 *        subscriptions whose emitter has died.
 * @param data Loaded cutscene script.
 */
void __cdecl cutscene_TickEmitterPositions_43110F(struct cutscene_data *data);

/**
 * @brief Kill the emitter bound to a slot and release its subscription.
 * @param craftSlot Slot index.
 *
 * Original: cutscene.c
 */
void __cdecl cutscene_KillCraftFxEmitter_431201(uint8_t craftSlot);

/**
 * @brief Prepare the entries for the player's craft and the medal ceremony.
 * @param data Loaded cutscene script.
 * @param playerCraftSelection Player craft kind.
 * @details Takes the remap flag from SET_REMAP_FLAG entries; in the medal ceremony without a medal
 *          tier, object 27 is hidden instead of shown and speech entries become "hide object 27";
 *          SET_PLAYER_CRAFT entries copy the craft's model path into their slot
 *          (setPlayerCraft.falconSlotIndex names the Falcon's slot when non-zero).
 *
 * Quirk: a Falcon SET_PLAYER_CRAFT entry with falconSlotIndex == 99 returns from the whole
 *        function, so later entries are not patched (0x4313CF).
 * Original: cutscene.c
 */
void __cdecl cutscene_PatchPlayerCraftPaths_4312AE(struct cutscene_data *data, uint8_t playerCraftSelection);

/**
 * @brief Drive the LEC logo cutscene's three logo backdrops, clear colour, LOD distances and render
 *        flags for one frame.
 * @param frame Current frame index.
 * @return Playback speed factor: 2 before frame 80, 1 -> 2 over frames 110..120, 2 for frames 121..769,
 *         else 1.
 * @details The Factor 5 logos show after frame 995, the Nintendo/PC logo before frame 95; frames
 *          745..775 fade the clear colour to black; frames 301..319 set the LOD distances to 19.75.
 *          With option bit 0 clear, frames 780..995 switch the viewport flags on and the render flags
 *          off.
 */
float __cdecl cutscene_TickLecLogoBackdrops_43154A(unsigned int frame);

/**
 * @brief Drive the Corellia medal ceremony for one frame.
 * @param frame Current frame index.
 * @details Places the Corellia backdrop (shown before frame 420, or before frame 200 with a medal
 *          tier), fades the medal tint over frames 170..200 and 390..420 and, with a medal tier,
 *          retints the medal (object 27) with the tier colour during those windows and rebuilds its
 *          reflection UVs from a moving reference point for frames 171..419. The aux scene list is
 *          drawn one node further before frame 420.
 */
void __cdecl cutscene_TickCorelliaMedalCutscene_4318A5(unsigned int frame);

/**
 * @brief Computes the per-frame delta time, snapped to vsync.
 */
float cutscene_GetFrameDt_431C20(void);

/**
 * @brief Write environment-mapped reflection UVs into a mesh's face commands.
 * @param meshNode Mesh whose face commands are rewritten.
 * @param worldXform Mesh world transform.
 * @param referencePos Point the reflection is seen from.
 * @param intensity UV scale.
 */
void __cdecl cutscene_BuildReflectionUVs_431CBB(struct hob_meshdef0 *meshNode, math_matrix4x3 *worldXform, math_vec3 *referencePos, float intensity);

/**
 * @brief Load "backdrop/<name>" and cut it into tile materials.
 * @param name Backdrop name under "backdrop/".
 * @param tileWidth Tile width in pixels.
 * @param tileHeight Tile height in pixels.
 * @param useAlpha Non-zero adds the 0x2000 alpha bit to the texture format.
 * @return The new backdrop.
 * @details Allocates the 0x38-byte backdrop and its 0x30-byte layer, derives the pixel size from the
 *          image format (4/8/16/32 bpp), creates one HAL material per tileWidth x tileHeight tile
 *          (material "P<id>NNN", texture "Q<id>NNN") from the image payload (after the palette for
 *          paletted formats) and fills the layer map; the image is freed again.
 *
 * Original: cutscene.c
 */
struct backdrop *__cdecl cutscene_LoadBackdrop_431F8F(const char *name, int16_t tileWidth, int16_t tileHeight, char useAlpha);

/**
 * @brief Return the layer of a backdrop.
 * @param backdrop Backdrop.
 * @return backdrop->layer.
 */
struct layer *__cdecl cutscene_GetBackdropLayer_43266F(struct backdrop *backdrop);

/**
 * @brief Start the closing fade (no-op while one is running).
 * @param pool Layer pool the fade layer goes into.
 * @param sceneView Cutscene scene view (size).
 * @param fadeRatePerSec Fade speed.
 * @details Creates a 64x16 white fade backdrop stretched over the view, at depth -100, inserted visible
 *          into @p pool; its alpha rises by 30 * @p fadeRatePerSec per second
 *          (cutscene_TickFadeOut_432B57).
 */
void __cdecl cutscene_BeginFadeOut_43267A(struct layers_pool *pool, struct hal_scene_view *sceneView, float fadeRatePerSec);

/**
 * @brief Create a white single-material backdrop of @p width x @p height (multiples of 64 x 16,
 *        asserted).
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @return The new backdrop.
 * @details One 64x16 32-bpp material ("P<id>__", texture name from P____PATTERN_5EE7FC) is created and
 *          repeated over the whole layer map.
 *
 * Quirk: the texture name is written through its pointer, so the id letter lands in the global
 *        P____PATTERN_5EE7FC itself (writable data in the binary).
 * Original: cutscene.c
 */
struct backdrop *__cdecl cutscene_CreateFadeBackdrop_432753(int16_t width, int16_t height);

/**
 * @brief Query whether a close-of-cutscene fade-out is in progress.
 */
int __cdecl cutscene_IsFadingOut_432B46(void);

/**
 * @brief Raise the fade layer's alpha by rate * dt.
 * @param pool Unused.
 * @param sceneView Unused.
 * @param dtSeconds Frame time in seconds.
 * @return 1 when the fade has finished, else 0.
 * @details Once the alpha would pass 255 it stays at 255 and a hold counter runs; the fade is done on
 *          the 7th such frame.
 */
char __cdecl cutscene_TickFadeOut_432B57(struct layers_pool *pool, struct hal_scene_view *sceneView, float dtSeconds);

/**
 * @brief Remove the fade layer from @p pool and forget the fade backdrop.
 * @param pool Layer pool holding the fade layer.
 *
 * Quirk: the backdrop, its layer, map and material ids are never freed (0x38 + 0x30 + 2 * 2 * tiles
 *        bytes leak per cutscene).
 */
void __cdecl cutscene_EndFadeOut_432BDD(struct layers_pool *pool);

/**
 * @brief Maps the current fade-out progress to an audio volume scale [0,1].
 */
float __cdecl cutscene_GetFadeVolumeFactor_432C0A(void);

#ifdef __cplusplus
}
#endif
