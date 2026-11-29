#pragma once

/**
 * @file camera.h
 * @brief Public API of the camera module (in-game view / camera system).
 *
 * The 3D sound listener publication that sits next to camera.c in the
 * binary belongs to audio.c (audio/audio.h); the ray tests that follow it
 * belong to raytest (raytest/raytest.h).
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

#include <stdint.h>

#include "math/types.h"
#include "camera/camera_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declarations for pointer parameters owned by other modules. */
struct viewport_state;
struct craft_state;

/* --- Transition / matrix publication ------------------------------- */
/**
 * @brief Begin a CAM_HAND_OFF blend from src to dst through the viewport's transition scratch camera.
 * @param v Viewport index (0 only).
 * @param src Camera the blend starts from.
 * @param dst Camera the blend ends on (its pose is set to src's).
 * @param targetMatrix Anchor frame stored in scratch->targetMatrix.
 * @param duration Blend duration in seconds.
 * @param postTimer Value stored in scratch->postTransTimer.
 * @details No-op when src == dst. Asserts (continue on failure): "(0 <= v) && (v < MAX_VIEWPORTS) &&
 *          src != NULL && dst != NULL" camera.c line 1094 (MAX_VIEWPORTS is 1: the check is v >= 0 && v
 *          < 1) "(src->type != CAM_HAND_OFF) && (dst->type != CAM_HAND_OFF)" line 1098
 *
 * Original: camera.c
 */
void __cdecl camera_BeginTransition_45D8F0(int v, camera_state *src, camera_state *dst,
                                           math_matrix4x3 *targetMatrix, float duration, float postTimer);
/**
 * @brief Make cam the active camera and write the inverse of its matrix into vc->viewMatrix.
 * @param vc View descriptor whose viewMatrix is written.
 * @param cam Camera whose matrix is inverted.
 * @details Assert "cam != NULL" camera.c line 1177 (continues on failure). If
 *          camera_SecondaryViewActive_7051F8 == 1: camera_AltViewportPtr_7064A8->activeCamera = cam;
 *          else viewport_States_705000[cam->viewport].activeCamera = cam. Then
 *          math_InvertMatrix4x3_568400(&vc->viewMatrix, &cam->matrix).
 *
 * Original: camera.c
 */
void __cdecl camera_PublishViewMatrix_45DAF0(hal_scene_view *vc, camera_state *cam);
/**
 * @brief Build cam->matrix from a position and heading/pitch/roll and store both inputs in cam->pos /
 *        cam->hpr.
 * @param cam Camera to update.
 * @param pos World position.
 * @param hpr Heading, pitch, roll in degrees.
 * @details Assert "cam != NULL && pos != NULL && hpr != NULL" camera.c line 1197 (continues on
 *          failure). Calls math_BuildTransform_477ED2(&cam->matrix, pos, hpr), then copies *pos and
 *          *hpr (after the build, so pos/hpr may alias cam->pos/cam->hpr).
 *
 * Original: camera.c
 */
void __cdecl camera_BuildTransformFromPosHpr_45DB4F(camera_state *cam, math_vec3 *pos, math_vec3 *hpr);
/**
 * @brief Heading and pitch (degrees) that look from eye's translation row to target's translation row;
 *        roll is passed through.
 * @param eye Matrix whose translation row is the eye position.
 * @param target Matrix whose translation row is the look-at point.
 * @param hpr Output heading (x), pitch (y), roll (z) in degrees.
 * @param roll Roll in degrees, expected |roll| <= 180.
 *
 * Original: camera.c
 */
void __cdecl camera_LookAtToHpr_45DBC6(math_matrix4x3 *eye, math_matrix4x3 *target, math_vec3 *hpr, float roll);
/**
 * @brief Switch viewport's active camera to camera_Ring_705520[viewport][camIdx] immediately,
 *        optionally inheriting the outgoing camera's pose.
 * @param viewport Viewport index.
 * @param camIdx Ring slot index (0..15).
 * @param inheritPose Non-zero (low byte) copies the outgoing pose.
 */
void __cdecl camera_SetActiveByIndex_45DE4D(int viewport, int camIdx, char inheritPose);

/* --- Per-frame transform pipeline ---------------------------------- */
/**
 * @brief Per-frame translation / matrix update of one camera_state.
 * @param cam Camera to update (asserted non-NULL).
 * @param dt Frame time step in seconds; local copy is rewritten by the catch-up path and forwarded to
 *       TickOrbitFollow.
 * @details Runs unless camera_FreezeAll_7051F5 is set; while camera_PausedExceptBlend_704FED is set
 *          only CAM_HANDOFF cameras run. Asserts cam != NULL (camera.c line 777) after cam->type has
 *          already been read on the paused path; execution continues after the report.
 *
 * Original: camera.c
 */
void __cdecl camera_StepTransform_45E03B(camera_state *cam, float dt);
/**
 * @brief Keeps a camera out of the terrain: near-plane corner raycasts for the active camera, then the
 *        altitude floor.
 * @param cam Camera to constrain (not checked for NULL).
 * @details Returns at once when game_levelId_704264 (read as a dword) is 10 or when the viewport's
 *          ACTIVE camera has subtype 3. With flag 0x20 or 0x800 only
 *          camera_ClampToTerrainAltitude_45EDF0 runs.
 */
void __cdecl camera_ConstrainToTerrain_45EB30(camera_state *cam);
/**
 * @brief Altitude floor: keeps the camera at least minTerrainClearance above the terrain directly below
 *        it.
 * @param cam Camera to clamp (not checked for NULL).
 * @details Skipped when game_levelId_704264 (read as a dword) is 10 or when cam->subtype is 3 (the
 *          camera's own subtype, unlike camera_ConstrainToTerrain_45EB30 which tests the active
 *          camera).
 *
 * Original: camera.c
 */
void __cdecl camera_ClampToTerrainAltitude_45EDF0(camera_state *cam);
/**
 * @brief Subtype-4 orbit camera: places the camera on a sphere around the target, driven by the yaw /
 *        pitch inputs and the orbit rates.
 * @param cam Orbit camera; targetMatrix must be valid (not checked).
 * @param dt Frame time step in seconds.
 * @details Copies *targetMatrix into frame and computes the targetOffset anchor, but QuatToMatrix then
 *          overwrites frame (rotation and a zero translation) and the anchor is never read, so
 *          targetOffset has no effect.
 *
 * Original: camera.c
 */
void __cdecl camera_TickOrbitFollow_45EEA3(camera_state *cam, float dt);
/**
 * @brief Releases the message subscription held in cam->targetId.
 * @param cam Camera (not checked for NULL).
 * @details When targetId (zero-extended) is not 0xFFFF it calls
 *          message_ReleaseSubscription_46E945(targetId) and sets targetId to 0xFFFF. Only targetId is
 *          modified. Safe to call repeatedly.
 */
void __cdecl camera_ReleaseTargetMessage_45F0D1(camera_state *cam);
/**
 * @brief Per-frame rotation update of one camera_state (look-at, roll alignment, orbit input, hand-off
 *        rotation blend) plus the cycle timer and the free-look path.
 * @param viewport Viewport owning cam (asserted non-NULL).
 * @param cam Camera to update (asserted non-NULL).
 * @param dt Frame time step in seconds.
 * @details Skipped only by camera_FreezeAll_7051F5. Asserts viewport ("mv") and cam non-NULL (camera.c
 *          line 1541) and continues. blendT = min(transProgress / transDuration, 1) is computed for
 *          every type. Flag 0x20: cycleTimer -= dt; at <= 0 (or NaN) it fires
 *          camera_HandleScriptEvent_4642DB(viewport index, scriptedActionName), or with NULL and clears
 *          camera_SpectacleCamPending_64AEA8 when that flag is set and mode == 3, then re-arms
 *          cycleTimer = 1000.
 *
 * Original: camera.c
 */
void __cdecl camera_StepWithInput_45F109(struct viewport_state *viewport, camera_state *cam, float dt);
/**
 * @brief Free-look camera: input-driven rotation about the camera's own position plus optional movement
 *        along its forward axis.
 * @param cam Camera (not checked for NULL).
 * @param dt Frame time step in seconds.
 *
 * Original: camera.c
 */
void __cdecl camera_TickFreeLook_45FD56(camera_state *cam, float dt);
/**
 * @brief Per-frame step of every live camera of each viewport.
 * @param dt Frame delta in seconds.
 */
void __cdecl camera_StepAllForViewport_4601D3(float dt);
/**
 * @brief Keep the line of sight from the camera anchor to the camera free of terrain and objects.
 * @param cam Camera to correct (the viewport's active camera).
 * @param dt Frame delta in seconds.
 * @details Skipped when game_levelId_704264 == 10 (Taloraan; 32-bit read), mission_PauseFlag_704D28 ==
 *          5, or cam->targetMatrix == NULL.
 */
void __cdecl camera_AdjustForLineOfSight_4604C6(camera_state *cam, float dt);
/**
 * @brief Find the first object of a message category whose bounding sphere intersects a ray, excluding
 *        the viewport's player craft.
 * @param sourcePos Ray origin.
 * @param rayDir Ray vector (origin to camera, not normalised).
 * @param viewport Viewport / craft slot index.
 * @param categoryFilter Message category to scan.
 * @param outResult Hit data from the sphere test.
 * @return Message id of the first hit, or 0xFFFF.
 * @details Returns 0xFFFF immediately when mission_PauseFlag_704D28 == 5. Walks
 *          message_FirstByCategory_46E464 / message_NextByCategory_46E537; an id is skipped when
 *          message->target == NULL or id equals world_CraftSlots_704D40[viewport].playerCraftMsgId. The
 *          first id for which raytest_TestSphereVsRay_464840 returns non-zero is returned (outResult
 *          filled by the test).
 *
 * Original: camera.c
 */
uint16_t __cdecl camera_FindNextTargetInRange_4606CB(math_vec3 *sourcePos, math_vec3 *rayDir, int viewport,
                                                     uint16_t categoryFilter, world_query_result *outResult);
/**
 * @brief Integrate look-around input into yawAxisInput / pitchAxisInput, clamp, recenter, and rotate
 *        the camera matrix by them.
 * @param cam Camera to update (the viewport's active camera).
 * @param dt Frame delta in seconds.
 * @details Nothing happens when flagWord has CAM_FLAG_BANKED_ORBIT (0x800). Limits are reloaded each
 *          call: subtype 3 from camera_InputLimitsByType_5E8D98[cv.craftType] (yaw, pitchMin,
 *          pitchMax), otherwise 80 / -45 / 45. The rest needs flagWord without 0x10,
 *          !camera_PausedExceptBlend_704FED and cv.stateFlags bit 1.
 */
void __cdecl camera_StepPitchYawInput_46078C(camera_state *cam, float dt);
/**
 * @brief Drop a camera's tracked target once its message object is gone.
 * @param cam Camera to check.
 * @details When cam->targetId != 0xFFFF and message_GetSubscriptionTarget_46EACF returns 0xFFFF: type =
 *          CAM_LOOK_AT, subtype = 0, camera_ReleaseTargetMessage_45F0D1(cam).
 *
 * Original: camera.c
 */
void __cdecl camera_DropDeadTarget_461223(camera_state *cam);
/**
 * @brief Per-frame follow parameters for every FOLLOW_INTERP ring camera bound to a given anchor
 *        matrix.
 * @param viewport Viewport / craft slot index.
 * @param defaultDist Follow distance for the default subtypes (float).
 * @param targetDist Follow distance for subtypes 2/3 and craft type 8.
 * @param anchor Anchor matrix the cameras must be bound to.
 * @param accelScale Scale applied to defaultDamping.
 * @param dt Frame delta in seconds.
 */
void __cdecl camera_TickFollowInterpForAnchor_46127B(int viewport, float defaultDist, float targetDist,
                                                     math_matrix4x3 *anchor, float accelScale, float dt);
/**
 * @brief out = base + t * (target - base).
 * @param out Result.
 * @param target Value at t = 1.
 * @param base Value at t = 0.
 * @param t Blend factor.
 * @details The difference is rounded to float per component, then math_Vec3ScaledAdd_477A9B(out, base,
 *          t, &delta). t is not clamped.
 *
 * Original: camera.c
 */
void __cdecl camera_LerpVec3_4615D7(math_vec3 *out, math_vec3 *target, math_vec3 *base, float t);

/* --- Subsystem lifecycle / ring setup ------------------------------ */
/**
 * @brief Clear the camera deep-copy instance slots (camera_DeepCopyInstances_705140[1][2]).
 * @details Per entry: header.modelData = NULL, header.lodDepths = 0, low byte of header.flagWord = 0
 *          (byte store; high byte kept), part0.links[0..3] = NULL, part0.extras = NULL, part0.unused14
 *          = 0, part0.unused18 = 1.0, part0.matrix.m[0..3] = {1.0, 1.0, 0.0, 1.0}; matrix.m[4..11] and
 *          the rest of the header are not written.
 */
void __cdecl camera_ResetDeepCopyInstances_461624(void);
/**
 * @brief One-time camera subsystem init for a level.
 * @details camera_SecondaryViewActive_7051F8 = 1 (32-bit). Per viewport: camera_ResetViewport_46253D,
 *          activeFlag = 0, activeCamera = ring slot 0, hal_scene_view list heads NULL, size/half-size
 *          from camera_DefaultViewportRects_5F5640[v], fov 65.0, nearClip 0.1171875, farClip 93.75,
 *          viewMatrix identity. camera_AltViewportPtr_7064A8 = &viewport_States_705000[0]. When
 *          SecondaryViewActive == 1 (always here) that viewport is activated and its width/height come
 *          from app_GetXResolution_46CA7A / app_GetYResolution_46CA85 (16-bit unsigned), halves = int /
 *          2; else every viewport is just activated.
 *
 * Original: camera.c
 */
void __cdecl camera_InitSubsystem_461711(void);
/**
 * @brief Player camera selection from controller events.
 *
 * Original: camera.c
 */
void __cdecl camera_HandleCycleInput_4618B5(void);
/**
 * @brief Make a transition-scratch slot the viewport's active camera.
 * @param viewport Viewport index.
 * @param scratchIdx Scratch slot 0..3.
 * @param inheritPose Non-zero: take the outgoing pose (8-bit test).
 * @details No-op when the slot is already active. Outgoing camera: bit 0 cleared; if CAM_HANDOFF,
 *          transSrc and transDst get camera_ReleaseTargetMessage_45F0D1 and bit 0 cleared; then the
 *          outgoing camera itself is released. Incoming: activeCamera = slot, bit 0 set; when the slot
 *          lacks 0x20 and inheritPose != 0, it copies the outgoing matrix, pos = translation,
 *          dampingFactor = maxAccelFactor = defaultDamping. Then camera_StepTransform_45E03B and
 *          camera_StepWithInput_45F109 with dt = 1/30 and audio_PublishEyePosition_45D89B.
 */
void __cdecl camera_ActivateScratchSlot_46227F(int viewport, int scratchIdx, char inheritPose);
/**
 * @brief Spawn the AT-ST cheat player craft; tells the caller whether the normal craft spawn must be
 *        skipped.
 * @param viewport Viewport / craft slot index.
 * @return Non-zero when the AT-ST replaced the normal craft.
 */
int __cdecl camera_SpawnAtstCheatCraft_462421(int viewport);
/**
 * @brief Reset all cameras of a viewport.
 * @param viewport Viewport index.
 * @details activeCamera = ring slot 2. Ring slots 0..15: mode = index, viewport = v,
 *          camera_ResetState_462633. Scratch slots 0..3: mode = index, viewport = v, ResetState,
 *          flagWord = 0x10. Then audio_PublishEyePosition_45D89B, camera_SpectacleCamPending_64AEA8 =
 *          0, camera_LastTargetMessageId_5F7838 = 0xFFFF, camera_ScratchMatrix_64AE78 = identity.
 *
 * Original: camera.c
 */
void __cdecl camera_ResetViewport_46253D(int viewport);
/**
 * @brief Reset a camera slot to defaults; mode, viewport and both pad words are left untouched.
 * @param cam Camera slot.
 * @details type CAM_LOOK_AT, subtype 0, flagWord 0, matrix identity; pos, hpr, targetOffset(+Default),
 *          targetVec(+Default) zero; matrixSrc and targetMatrix = &math_IdentityMatrix_5F8468; altPos
 *          NULL; prevTargetDist, damping fields, transProgress, postTransTimer, axis inputs, orbit
 *          rates, rollOverride, cycleTimer, losDebounceTimer 0; transSrc = transDst = ring slot [0][0];
 *          transDuration 1.0; yawAxisInputLimit 80.0, pitch limits -45.0 / 45.0; catchUpTimer 1/30;
 *          rollMultiplier 0.075; unknown_B0 10.0; targetId 0xFFFF; scriptedActionName NULL;
 *          minTerrainClearance 0.3515625.
 *
 * Original: camera.c
 */
void __cdecl camera_ResetState_462633(camera_state *cam);
/**
 * @brief Finish ring init: start on ring slot 13 and blend to the remembered camera.
 * @param viewport Viewport index.
 * @details Slot 13 gets flag 0x400 (CAM_FLAG_NO_VELOCITY), becomes active and is stepped once with
 *          camera_StepWithInput_45F109(dt 0). The target is ring slot cv.defaultCamRingIdx: craft type
 *          8 -> camera_SetActiveByIndex_45DE4D (inheritPose 0); otherwise camera_BeginTransition_45D8F0
 *          from slot 13 with duration 1.0 and postTimer 1.0 on cv.matrixSlot.
 */
void __cdecl camera_FinalizeRingInit_462882(int viewport);
/**
 * @brief Build a viewport's 16 ring cameras from a camera_template[16].
 * @param table Template array (16 entries, stride 60).
 * @param viewport Viewport index (must be 0).
 * @param craftPose Craft pose from camera_InitForCraftType_462E52; unused.
 * @param scale Scale for template vectors (0.046875 from the caller).
 * @param defaultCamRingIdx Only range-asserted here; FinalizeRingInit reads cv.defaultCamRingIdx
 *       itself.
 *
 * Original: camera.c
 */
void __cdecl camera_InitRing_46296C(camera_template *table, int viewport, math_pose *craftPose,
                                    float scale, int defaultCamRingIdx);
/**
 * @brief Initialise the viewport's camera ring from the craft type's camera template table.
 * @param viewport Viewport index (0 only).
 * @param craftType Player craft type 0..8.
 * @param craftPose &craft_state.pose of the craft (both callers); forwarded.
 * @details Forwards to camera_InitRing_46296C(camera_TablesByCraftType_5F7810[craftType], viewport,
 *          craftPose, 0.046875f, world_CraftSlots_704D40[viewport].cv.defaultCamRingIdx).
 *          Asserts (continue on failure): "(0 <= v) && (v < MAX_VIEWPORTS)" camera.c line 3464
 *          (MAX_VIEWPORTS = 1) "type < MAX_PLAYER_CRAFTS" camera.c line 3465 (signed compare with 9; no
 *          lower bound check)
 *
 * Original: camera.c
 */
void __cdecl camera_InitForCraftType_462E52(int viewport, int craftType, math_pose *craftPose);

/* --- Scripted / cinematic camera setup ----------------------------- */
/**
 * @brief Set up a random orbit camera around the craft in transition scratch slot 1 and activate it
 *        (death sequence camera).
 * @param cv Craft whose worldSlot selects the viewport and craft slot.
 */
void __cdecl camera_SetupRandomOrbitCam_462EC7(struct craft_state *cv);
/**
 * @brief Set up one of four random scenic camera shots of the craft in transition scratch slot 1 and
 *        activate it (stuck-craft camera).
 * @param cv Craft whose worldSlot selects the viewport and craft slot and whose velMag scales the case
 *       0 offset.
 */
void __cdecl camera_SetupRandomScenicCam_46314F(struct craft_state *cv);
/**
 * @brief Update the lead point that the message-target camera (transition scratch slot 3) uses as its
 *        pose source.
 * @param viewport Viewport / craft slot index.
 * @param dt Pushed by both callers (frame dt from speeder_TickSecondary_41BA07, 0 from
 *       camera_SetupForMessageTarget_463AA8); never read.
 * @details Skipped while camera_SpectacleCamPending_64AEA8 (byte) is set, or when slot 3's flagWord
 *          lacks bit 0x1 (CAM_FLAG_ACTIVE). *slot3->matrixSrc (camera_ScratchMatrix_64AE78) = craft
 *          matrixSlot; p = transform((0, -1.0f, 0.75f)) by that matrix; d = p - target position
 *          (targetMatrix->m[9..11]); h = 2.0f * normalise(d.x, 0, d.z); lead = target + (d + h); lead.y
 *          -= 0.25f (world is Y-down: moves the point up); camera_ScratchMatrix_64AE78.m[9..11] = lead.
 */
void __cdecl camera_UpdateTargetCamLead_4638EB(int viewport, float dt);
/**
 * @brief Request the cable-cam shot.
 * @param viewport Viewport index.
 * @details When mission_PauseFlag_704D28 == 0 and the active camera either lacks flagWord bit 0x10
 *          (CAM_FLAG_CINEMATIC) or has mode == 3: camera_SpectacleCamPending_64AEA8 = 1,
 *          camera_CutsceneCameraName_64AF08 = camera_CableCamName_5F7834 ("__cable_cam"),
 *          mission_ModeFlags_704D38 |= 0x40 (byte OR on the low byte).
 */
void __cdecl camera_TriggerCableCam_463A47(int viewport);
/**
 * @brief Set up the message-target camera (transition scratch slot 3) on the object of message id
 *        targetId and switch to it.
 * @param viewport Viewport index.
 * @param targetId Message object id of the tracked object.
 *
 * Original: camera.c
 */
void __cdecl camera_SetupForMessageTarget_463AA8(int viewport, uint16_t targetId);
/**
 * @brief Set up the scripted camera (transition scratch slot 2) from a level camera-point record
 *        (OBJTYPE_CAMERA_POINT) and switch to it.
 * @param viewport Viewport index.
 * @param cpName Name of the camera-point record.
 *
 * Original: camera.c
 */
void __cdecl camera_SetupFromControlPoint_463D33(int viewport, char *cpName);
/**
 * @brief Fill a camera with a random view anchored on the last tracked message target (cable-cam /
 *        spectacle path).
 * @param viewport Viewport index (0 only).
 * @param cam Camera to fill (transition scratch slot 2).
 * @details Does not activate it.
 *
 * Original: camera.c
 */
void __cdecl camera_SetupRandomDeathView_463FE8(int viewport, camera_state *cam);
/**
 * @brief Run the follow-up action of an expired scripted camera.
 * @param viewport Viewport / craft slot index (camera_state.viewport).
 * @param actionName Camera-point name (camera_state.scriptedActionName), or NULL.
 *
 * Original: camera.c
 */
void __cdecl camera_HandleScriptEvent_4642DB(int viewport, char *actionName);

/* --- Frame driver / render command build --------------------------- */
/**
 * @brief Re-initialise the viewport's camera ring for the current craft.
 * @param viewport Viewport / craft slot index.
 * @details Clears flagWord bit 0x1 (CAM_FLAG_ACTIVE) of the active camera (16-bit AND 0xFFFE),
 *          camera_ReleaseTargetMessage_45F0D1(active), then camera_InitForCraftType_462E52(viewport,
 *          cv.craftType (zero-extended), &cv.pose) with cv = world_CraftSlots_704D40[viewport].cv.
 */
void __cdecl camera_RestartCameras_46444D(int viewport);
/**
 * @brief Clear the per-frame render lists of the viewport(s).
 * @details When camera_SecondaryViewActive_7051F8 == 1 (32-bit compare) only
 *          camera_AltViewportPtr_7064A8 is cleared; otherwise every entry of viewport_States_705000
 *          (1). Cleared: viewCamera.sceneRoot, viewCamera.overlayPass0, viewCamera.overlayPass1,
 *          renderListHud, renderListCockpit, renderListSecondary, renderListBackground.
 *          viewCamera.lightList is not touched.
 */
void __cdecl camera_ClearRenderQueues_4644C2(void);
/**
 * @brief Per-frame camera tick: step all cameras, then publish the view matrix of every active
 *        viewport.
 * @param dt Frame time in seconds.
 * @details camera_StepAllForViewport_4601D3(dt); for each viewport (1) with activeFlag != 0:
 *          camera_PublishViewMatrix_45DAF0(&vp->viewCamera, vp->activeCamera).
 */
void __cdecl camera_TickFrame_4645A1(float dt);
/**
 * @brief Emit the HAL render passes of every active viewport.
 */
void __cdecl camera_BuildRenderCommands_464604(void);

#ifdef __cplusplus
}
#endif
