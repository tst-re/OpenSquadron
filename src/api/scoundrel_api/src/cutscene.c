/**
 * @file cutscene.c
 * @brief scoundrel_api cutscene group: read-only "lite" load of a cutscene script (cuts/idN.<type>) and flat accessors for its
 *        header, entries, camera shots, craft slots and keyframes.
 *
 * The on-disk file IS the struct cutscene_data blob; the group reads the file, validates the F5KK marker and the fixed-region
 * size and casts the buffer to the real struct (from internal/cutscene_internal.h) WITHOUT starting the engine. Ported from the
 * obsolete cutscene_bridge.c (entry points renamed csb_* -> scoundrel_cutscene_*; the flat Csb* structs moved to the public header).
 * One open file at a time, not thread-safe. Declarations: scoundrel_api_cutscene.h.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "scoundrel_api.h"
#include "internal/cutscene_internal.h"   /* struct cutscene_data + sub-structs */

#define CSB_API SCOUNDREL_API_EXPORT

/* Fixed portion of cutscene_data, up to and including keyframeCount. The flex
 * keyframePool[] follows at this offset. */
#define CSB_FIXED_SIZE   ((int)offsetof(struct cutscene_data, keyframePool))
#define CSB_KEYFRAME_SZ  ((int)sizeof(struct cutscene_keyframe))

/* craft-slot flag bits (from cutscene_objects.c accessors). */
#define CSB_SLOT_VALID     0x80
#define CSB_SLOT_ANIMATED  0x40
#define CSB_SLOT_PARENTIDX 0x3F

/* ================================================================== */
/*  Flat ABI structs (P/Invoke boundary). Packed to match C# layout.  */
/* ================================================================== */
/* Flat ABI structs (Csb*): see scoundrel_api_cutscene.h. */

/* ================================================================== */
/*  Module state (single open file at a time).                        */
/* ================================================================== */

static uint8_t *g_buf = NULL;
static int      g_size = 0;
static struct cutscene_data *g_data = NULL;

/** @brief float bit-reinterpretation of a raw uint32 channel value. */
static float csb_as_float(uint32_t raw)
{
    float f;
    memcpy(&f, &raw, sizeof f);
    return f;
}

/** @brief Human-readable name for a cutscene_entry_type value. */
static const char *csb_entry_type_name(uint32_t t)
{
    switch (t)
    {
    case CUTSCENE_ENTRY_PLAY_SPEECH:     return "PLAY_SPEECH";
    case CUTSCENE_ENTRY_PLAY_SONG:       return "PLAY_SONG";
    case CUTSCENE_ENTRY_STOP_SONG:       return "STOP_SONG";
    case CUTSCENE_ENTRY_PLAY_VOICE:      return "PLAY_VOICE";
    case CUTSCENE_ENTRY_SWITCH_SHOT:     return "SWITCH_SHOT";
    case CUTSCENE_ENTRY_SPAWN_FX_AT_OBJ: return "SPAWN_FX_AT_OBJ";
    case CUTSCENE_ENTRY_OBJECT_SHOW:     return "OBJECT_SHOW";
    case CUTSCENE_ENTRY_OBJECT_HIDE:     return "OBJECT_HIDE";
    case CUTSCENE_ENTRY_SPAWN_PROJECTILE:return "SPAWN_PROJECTILE";
    case CUTSCENE_ENTRY_SET_CC_VALUE:    return "SET_CC_VALUE";
    case CUTSCENE_ENTRY_FORCE_AUTOSKIP:  return "FORCE_AUTOSKIP";
    case CUTSCENE_ENTRY_SCHEDULE_TRIGGER:return "SCHEDULE_TRIGGER";
    case CUTSCENE_ENTRY_STOP_VOICE:      return "STOP_VOICE";
    case CUTSCENE_ENTRY_SET_ANIM_RATE:   return "SET_ANIM_RATE";
    case CUTSCENE_ENTRY_SND_BROADCAST:   return "SND_BROADCAST";
    case CUTSCENE_ENTRY_SCRIPT_FX:       return "SCRIPT_FX";
    case CUTSCENE_ENTRY_SPAWN_CRAFT_FX:  return "SPAWN_CRAFT_FX";
    case CUTSCENE_ENTRY_SET_LOD_DIST:    return "SET_LOD_DIST";
    case CUTSCENE_ENTRY_SET_TIME_LOCK:   return "SET_TIME_LOCK";
    case CUTSCENE_ENTRY_FLUSH_BUTTON:    return "FLUSH_BUTTON";
    case CUTSCENE_ENTRY_SET_REMAP_FLAG:  return "SET_REMAP_FLAG";
    case CUTSCENE_ENTRY_SET_YWING_HUD:   return "SET_YWING_HUD";
    default:                             return "UNKNOWN";
    }
}

/* ================================================================== */
/*  Public API.                                                       */
/* ================================================================== */

CSB_API void scoundrel_cutscene_Close(void);   /* forward decl: scoundrel_cutscene_Open() closes any prior file */

/**
 * @brief Load a cutscene script file and validate its layout.
 * @param path NUL-terminated path to a cuts/idN.<type> file.
 * @return CSB_OK on success, or a negative CSB_ERR_* code.
 *
 * Reads the whole file into an owned buffer, checks the "F5KK" marker and the
 * fixed-region size, then casts to `struct cutscene_data`. Any previously open
 * file is closed first.
 */
CSB_API int scoundrel_cutscene_Open(const char *path)
{
    FILE   *fp;
    long    len;
    size_t  got;
    uint8_t *buf;

    if (path == NULL)
        return CSB_ERR_ARG;

    scoundrel_cutscene_Close();

    fp = fopen(path, "rb");
    if (fp == NULL)
        return CSB_ERR_OPEN;

    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return CSB_ERR_READ; }
    len = ftell(fp);
    if (len < 0) { fclose(fp); return CSB_ERR_READ; }
    if (fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return CSB_ERR_READ; }

    if (len < CSB_FIXED_SIZE) { fclose(fp); return CSB_ERR_SIZE; }

    buf = (uint8_t *)malloc((size_t)len);
    if (buf == NULL) { fclose(fp); return CSB_ERR_READ; }

    got = fread(buf, 1, (size_t)len, fp);
    fclose(fp);
    if (got != (size_t)len) { free(buf); return CSB_ERR_READ; }

    /* F5KK Factor 5 marker. */
    if (memcmp(buf, "F5KK", 4) != 0) { free(buf); return CSB_ERR_MAGIC; }

    g_buf  = buf;
    g_size = (int)len;
    g_data = (struct cutscene_data *)buf;
    return CSB_OK;
}

/** @brief Release the currently open file (safe to call when none open). */
CSB_API void scoundrel_cutscene_Close(void)
{
    if (g_buf != NULL)
        free(g_buf);
    g_buf  = NULL;
    g_size = 0;
    g_data = NULL;
}

/**
 * @brief Fill @p out with the decoded header + array counts.
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG.
 */
CSB_API int scoundrel_cutscene_GetHeader(struct CsbHeader *out)
{
    if (out == NULL) return CSB_ERR_ARG;
    if (g_data == NULL) return CSB_ERR_STATE;

    out->totalFrames      = g_data->totalFrames;
    out->objectCount      = g_data->objectCount;
    out->entryCount       = g_data->entryCount;
    out->tempoScale       = g_data->tempoScale;
    out->durationFraction = g_data->durationFraction;
    out->keyframeCount    = g_data->keyframeCount;
    out->fileSize         = g_size;
    out->entrySlotCount   = (int)(sizeof(g_data->entries) / sizeof(g_data->entries[0]));
    out->cameraShotCount  = (int)(sizeof(g_data->cameraShots) / sizeof(g_data->cameraShots[0]));
    out->craftSlotCount   = (int)(sizeof(g_data->craftSlots) / sizeof(g_data->craftSlots[0]));

    /* The F5KK header's authoring .wrl path starts at +4 and is NUL-terminated
     * inside the 68-byte prologue. Copy it out defensively bounded. */
    memset(out->authorPath, 0, sizeof(out->authorPath));
    {
        const char *src = (const char *)(g_data->unk0000 + 4);
        int max = (int)sizeof(g_data->unk0000) - 4;      /* 64 */
        int cap = (int)sizeof(out->authorPath) - 1;      /* 63 */
        int n = max < cap ? max : cap;
        int i;
        for (i = 0; i < n && src[i] != '\0'; ++i)
            out->authorPath[i] = src[i];
    }
    return CSB_OK;
}

/**
 * @brief Fill @p out with entries[@p index].
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG/CSB_ERR_RANGE.
 */
CSB_API int scoundrel_cutscene_GetEntry(int index, struct CsbEntry *out)
{
    const struct cutscene_entry *e;
    if (out == NULL) return CSB_ERR_ARG;
    if (g_data == NULL) return CSB_ERR_STATE;
    if (index < 0 || (size_t)index >= sizeof(g_data->entries) / sizeof(g_data->entries[0]))
        return CSB_ERR_RANGE;

    e = &g_data->entries[index];
    out->type  = e->type;
    out->order = e->order;
    out->arg0  = e->args[0];
    out->rotZ  = e->args[1];
    out->unk10 = e->args[2];
    out->unk14 = e->args[3];
    memset(out->typeName, 0, sizeof(out->typeName));
    strncpy(out->typeName, csb_entry_type_name(e->type), sizeof(out->typeName) - 1);
    return CSB_OK;
}

/**
 * @brief Fill @p out with cameraShots[@p index].
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG/CSB_ERR_RANGE.
 */
CSB_API int scoundrel_cutscene_GetCameraShot(int index, struct CsbCameraShot *out)
{
    const struct cutscene_camera_shot *s;
    if (out == NULL) return CSB_ERR_ARG;
    if (g_data == NULL) return CSB_ERR_STATE;
    if (index < 0 || (size_t)index >= sizeof(g_data->cameraShots) / sizeof(g_data->cameraShots[0]))
        return CSB_ERR_RANGE;

    s = &g_data->cameraShots[index];
    out->chPosX  = s->chPosX;  out->chPosY  = s->chPosY;  out->chPosZ  = s->chPosZ;
    out->chAxisX = s->chAxisX; out->chAxisY = s->chAxisY; out->chAxisZ = s->chAxisZ;
    out->chAngle = s->chAngle; out->chFov   = s->chFov;
    return CSB_OK;
}

/**
 * @brief Fill @p out with craftSlots[@p index].
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG/CSB_ERR_RANGE.
 */
CSB_API int scoundrel_cutscene_GetCraftSlot(int index, struct CsbCraftSlot *out)
{
    const struct cutscene_craft_slot *c;
    if (out == NULL) return CSB_ERR_ARG;
    if (g_data == NULL) return CSB_ERR_STATE;
    if (index < 0 || (size_t)index >= sizeof(g_data->craftSlots) / sizeof(g_data->craftSlots[0]))
        return CSB_ERR_RANGE;

    c = &g_data->craftSlots[index];

    memset(out->path, 0, sizeof(out->path));
    memcpy(out->path, c->path, sizeof(c->path));   /* 31 bytes; out->path[31] stays NUL */

    out->flags       = c->flags;
    out->valid       = (uint8_t)((c->flags & CSB_SLOT_VALID) ? 1 : 0);
    out->animated    = (uint8_t)((c->flags & CSB_SLOT_ANIMATED) ? 1 : 0);
    out->parentIndex = (uint8_t)(c->flags & CSB_SLOT_PARENTIDX);

    out->rawPosX = c->pos_x; out->rawPosY = c->pos_y; out->rawPosZ = c->pos_z; out->rawScale = c->scale;
    out->rawAxisX = c->axis_x; out->rawAxisY = c->axis_y; out->rawAxisZ = c->axis_z; out->rawAngleDeg = c->angleDeg;
    out->rawPivotX = c->pivot_x; out->rawPivotY = c->pivot_y; out->rawPivotZ = c->pivot_z;

    out->posX = csb_as_float(c->pos_x); out->posY = csb_as_float(c->pos_y); out->posZ = csb_as_float(c->pos_z);
    out->scale = csb_as_float(c->scale);
    out->axisX = csb_as_float(c->axis_x); out->axisY = csb_as_float(c->axis_y); out->axisZ = csb_as_float(c->axis_z);
    out->angleDeg = csb_as_float(c->angleDeg);
    out->pivotX = csb_as_float(c->pivot_x); out->pivotY = csb_as_float(c->pivot_y); out->pivotZ = csb_as_float(c->pivot_z);
    return CSB_OK;
}

/**
 * @brief Fill @p out with keyframePool[@p index].
 * @return CSB_OK, or CSB_ERR_STATE/CSB_ERR_ARG/CSB_ERR_RANGE.
 *
 * The pool is a flexible array; bounds come from keyframeCount but are also
 * clamped to what the file actually holds.
 */
CSB_API int scoundrel_cutscene_GetKeyframe(int index, struct CsbKeyframe *out)
{
    const struct cutscene_keyframe *k;
    int available;
    if (out == NULL) return CSB_ERR_ARG;
    if (g_data == NULL) return CSB_ERR_STATE;

    available = (g_size - CSB_FIXED_SIZE) / CSB_KEYFRAME_SZ;
    if (index < 0 || index >= available || (uint32_t)index >= g_data->keyframeCount)
        return CSB_ERR_RANGE;

    k = &g_data->keyframePool[index];
    out->value = k->value;
    out->slope = k->slope;
    out->time  = k->time;
    return CSB_OK;
}
