/**
 * @file scoundrel_api_cutscene.h
 * @brief scoundrel_api cutscene group (cutscene script metadata). Included by scoundrel_api.h.
 *
 * Open one script with scoundrel_cutscene_Open, read it through the accessors, then Close. The flat Csb* structs below are packed
 * (1-byte alignment) plain data that the managed side mirrors. One open file at a time, not thread-safe.
 */
#ifndef SCOUNDREL_API_CUTSCENE_H
#define SCOUNDREL_API_CUTSCENE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Result codes (also surfaced to C#). */
#define CSB_OK          0
#define CSB_ERR_ARG   (-1)
#define CSB_ERR_OPEN  (-2)
#define CSB_ERR_READ  (-3)
#define CSB_ERR_MAGIC (-4)
#define CSB_ERR_SIZE  (-5)
#define CSB_ERR_STATE (-6)   /* no file currently open */
#define CSB_ERR_RANGE (-7)   /* index out of bounds */

#pragma pack(push, 1)

/** @brief Decoded header + array counts. */
struct CsbHeader
{
    uint32_t totalFrames;
    uint16_t objectCount;
    uint16_t entryCount;
    float    tempoScale;
    float    durationFraction;
    uint32_t keyframeCount;
    int32_t  fileSize;
    int32_t  entrySlotCount;   /* 200 -- fixed capacity */
    int32_t  cameraShotCount;  /* 6   -- fixed capacity */
    int32_t  craftSlotCount;   /* 60  -- fixed capacity */
    char     authorPath[64];   /* NUL-terminated .wrl path from the F5KK header */
};

/** @brief One timeline entry. */
struct CsbEntry
{
    uint32_t type;
    uint32_t order;
    uint32_t arg0;
    uint32_t rotZ;
    uint32_t unk10;
    uint32_t unk14;
    char     typeName[32];
};

/** @brief One camera shot (8 keyframe-channel indices). */
struct CsbCameraShot
{
    uint32_t chPosX, chPosY, chPosZ;
    uint32_t chAxisX, chAxisY, chAxisZ;
    uint32_t chAngle, chFov;
};

/** @brief One craft/object slot. Transform fields are surfaced both raw and as
 *  a float bit-reinterpretation; when animated they are keyframe indices. */
struct CsbCraftSlot
{
    char     path[32];         /* 31-byte path + NUL */
    uint8_t  flags;
    uint8_t  valid;            /* flags & 0x80 */
    uint8_t  animated;         /* flags & 0x40 */
    uint8_t  parentIndex;      /* flags & 0x3F (0x3F == none) */
    uint32_t rawPosX, rawPosY, rawPosZ, rawScale;
    uint32_t rawAxisX, rawAxisY, rawAxisZ, rawAngleDeg;
    uint32_t rawPivotX, rawPivotY, rawPivotZ;
    float    posX, posY, posZ, scale;
    float    axisX, axisY, axisZ, angleDeg;
    float    pivotX, pivotY, pivotZ;
};

/** @brief One spline keyframe. */
struct CsbKeyframe
{
    float value;
    float slope;
    float time;
};

#pragma pack(pop)

/**
 * @brief Load a cutscene script file and validate its layout.
 * @param path NUL-terminated path to a cuts/idN.<type> file.
 * @return CSB_OK on success, or a negative CSB_ERR_* code.
 *
 * Reads the whole file into an owned buffer, checks the "F5KK" marker and the
 * fixed-region size, then casts to `struct cutscene_data`. Any previously open
 * file is closed first.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_cutscene_Open(const char *path);

/** @brief Release the currently open file (safe to call when none open). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_cutscene_Close(void);

/**
 * @brief Fill @p out with the decoded header + array counts.
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_cutscene_GetHeader(struct CsbHeader *out);

/**
 * @brief Fill @p out with entries[@p index].
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG/CSB_ERR_RANGE.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_cutscene_GetEntry(int index, struct CsbEntry *out);

/**
 * @brief Fill @p out with cameraShots[@p index].
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG/CSB_ERR_RANGE.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_cutscene_GetCameraShot(int index, struct CsbCameraShot *out);

/**
 * @brief Fill @p out with craftSlots[@p index].
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG/CSB_ERR_RANGE.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_cutscene_GetCraftSlot(int index, struct CsbCraftSlot *out);

/**
 * @brief Fill @p out with keyframePool[@p index].
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG/CSB_ERR_RANGE.
 *
 * The pool is a flexible array; bounds come from keyframeCount but are also
 * clamped to what the file actually holds.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_cutscene_GetKeyframe(int index, struct CsbKeyframe *out);

#ifdef __cplusplus
}
#endif

#endif /* SCOUNDREL_API_CUTSCENE_H */
