/**
 * @file script_tick.c
 * @brief Per-tick scheduler + lifecycle + the FreeEntry chain that
 *        gates Cleanup / Reset / Load and the symtable's deferred slots.
 *
 * Functions in this TU:
 *   - script_ClearCodeBlock     (clear stringId, unlink, FreeEntry runtime scope)
 *   - script_CleanupStringRefs  (walk pool + clear all blocks for a string id)
 *   - script_FreeString         (the depth-3 chain root; releases when refcount drops)
 *   - script_ReleaseString      (CleanupStringRefs + FreeEntry + Free entry)
 *   - script_Reset              (free all code entries + cleanup string refs)
 *   - script_FreeState          (Reset + free pools + ClearGlobals)
 *   - script_Cleanup            (release services + FreeState)
 *   - script_Execute            (auto-compile + CreateThread root)
 *   - script_StopThread         (param-matched cleanup chain walker)
 *   - script_Tick               (per-tick scheduler -- runs ExecuteStep on roots)
 *   - script_Load               (CODExxxxCHDR container loader + thread relocator)
 *   - script_ReportError        (PosToLineCol + 3-line context dump)
 *
 * Original source file: CODE.C
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lecshare/types.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "script/types.h"
#include "script/service.h"
#include "symtable/service.h"

#include "internal/script_internal.h"

/* String literals. */
static char CODE_C_632F24[]            = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_632F48[]            = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_632F6C[]            = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_633160[]            = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_633370[]            = "F:\\btm\\insane\\source\\clami\\Code.c";
static char RB_633184[]                = "rb";
static char CAN_T_LOAD_CODE_MODULE_S_633188[] = "Can't load code module %s";
static char THREAD_STUCK_IN_LOOP_6334C4[]      = "Thread stuck in loop";
static char THREAD_S_STOPPED_ON_LINE_HD_COL_HD_6334DC[] =
    "Thread '%s' stopped on line %hd, col %hd";
static char FMT_3HS_S_633508[]          = "%03hd   %s";
static char FMT_3HS_S_633514[]          = "%03hd   %s";
static char FMT_S_633520[]              = "      %s";
static char FMT_3HS_S_63352C[]          = "%03hd   %s";

/* ------------------------------------------------------------------ */
/*  ClearCodeBlock -- mark inactive + unlink + free runtime scope.     */
/* ------------------------------------------------------------------ */

/** @brief Marks a code block inactive and frees its runtime scope. */
void __cdecl script_ClearCodeBlock_510C44(struct script_code_block *block)
{
    block->stringId = 0;
    if (block->parentThread) {
        script_CodeBlocks_6B4920[block->parentThread - 1].prevBlock = 0;
    }
    script_SymtableService_6B4918->FreeEntry_51253F(block->thread.runtimeScope);
}

/* ------------------------------------------------------------------ */
/*  CleanupStringRefs -- clear every block referencing a string id.    */
/* ------------------------------------------------------------------ */

/** @brief Clears all threads referencing a given code entry. */
void __cdecl script_CleanupStringRefs_50FF08(int stringId)
{
    int i;
    int j;
    int k;

    if (stringId) {
        if (script_CodeEntries_6B491C[stringId - 1]) {
            for (i = 0; i < script_CodeBlockCount_632D48; ++i) {
                if (script_CodeBlocks_6B4920[i].stringId == stringId) {
                    script_ClearCodeBlock_510C44(&script_CodeBlocks_6B4920[i]);
                    for (j = i;
                         script_CodeBlocks_6B4920[j].parentThread;
                         script_ClearCodeBlock_510C44(&script_CodeBlocks_6B4920[j]))
                    {
                        j = script_CodeBlocks_6B4920[j].parentThread - 1;
                    }
                    for (k = i;
                         script_CodeBlocks_6B4920[k].prevBlock;
                         script_ClearCodeBlock_510C44(&script_CodeBlocks_6B4920[k]))
                    {
                        k = script_CodeBlocks_6B4920[k].prevBlock - 1;
                    }
                }
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/*  FreeString -- the depth-3 chain root.                              */
/* ------------------------------------------------------------------ */

void __cdecl script_FreeString_510839(int *stringIdPtr)
{
    if (script_CodeEntries_6B491C && *stringIdPtr) {
        if (script_CodeEntries_6B491C[*stringIdPtr - 1]) {
            script_ReleaseString_50FE7E(*stringIdPtr);
            *stringIdPtr = 0;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  ReleaseString -- drop a code-entry slot.                            */
/* ------------------------------------------------------------------ */

int __cdecl script_ReleaseString_50FE7E(int stringId)
{
    int result;
    struct script_code_entry *entry;

    if (stringId) {
        result = stringId;
        if (script_CodeEntries_6B491C[stringId - 1]) {
            script_CleanupStringRefs_50FF08(stringId);
            entry = script_CodeEntries_6B491C[stringId - 1];
            script_SymtableService_6B4918->FreeEntry_51253F(entry->scopeIndex);
            if (script_CodeEntries_6B491C[stringId - 1]) {
                script_MemoryService_6B4820->Free_550477(
                    script_CodeEntries_6B491C[stringId - 1],
                    CODE_C_633370,
                    1164);
            }
            result = (int)(intptr_t)script_CodeEntries_6B491C;
            script_CodeEntries_6B491C[stringId - 1] = 0;
        }
    } else {
        result = 0;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Reset -- frees all code entries + cleans up string refs.            */
/* ------------------------------------------------------------------ */

int __cdecl script_Reset_50DFEF(void)
{
    int result = 0;
    int i;
    int j;

    for (i = 0; i < script_StringCapacity_632D44; ++i) {
        if (script_CodeEntries_6B491C[i]) {
            script_MemoryService_6B4820->Free_550477(
                script_CodeEntries_6B491C[i], CODE_C_632F6C, 414);
            script_CodeEntries_6B491C[i] = 0;
        }
        result = i + 1;
    }
    for (j = 0; j < script_CodeBlockCount_632D48; ++j) {
        if (script_CodeBlocks_6B4920[j].stringId) {
            script_CleanupStringRefs_50FF08(script_CodeBlocks_6B4920[j].stringId);
        }
        result = j + 1;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  FreeState -- Reset + free pools + ClearGlobals.                     */
/* ------------------------------------------------------------------ */

/** @brief Frees the per-startup state pools.
 *  Original: CODE.C */
void __cdecl script_FreeState_50DF82(void)
{
    script_Reset_50DFEF();
    if (script_CodeEntries_6B491C) {
        script_MemoryService_6B4820->Free_550477(
            script_CodeEntries_6B491C, CODE_C_632F24, 397);
    }
    script_CodeEntries_6B491C = 0;
    if (script_CodeBlocks_6B4920) {
        script_MemoryService_6B4820->Free_550477(
            script_CodeBlocks_6B4920, CODE_C_632F48, 398);
    }
    script_CodeBlocks_6B4920 = 0;
    script_ClearGlobals_512F52();
}

/* ------------------------------------------------------------------ */
/*  Cleanup -- module shutdown: release services + FreeState.          */
/* ------------------------------------------------------------------ */

void __cdecl script_Cleanup_50DDC0(void)
{
    script_Share_6B4830->ReleaseService_50BDBD(script_MemoryService_6B4820);
    script_Share_6B4830->ReleaseService_50BDBD(script_FileService_6B4828);
    script_Share_6B4830->ReleaseService_50BDBD(script_SymtableService_6B4918);
    if (script_VirthercService_6B4908) {
        script_Share_6B4830->ReleaseService_50BDBD(script_VirthercService_6B4908);
    }
    script_FreeState_50DF82();
}

/* ------------------------------------------------------------------ */
/*  Execute -- auto-compile + CreateThread root.                        */
/* ------------------------------------------------------------------ */

int __cdecl script_Execute_510881(int stringId, int param)
{
    int codeEndOffset;
    struct script_code_entry *entry;

    entry = script_CodeEntries_6B491C[stringId - 1];
    if (script_AutoCompile_632D4C && !entry->compiledStart) {
        script_Compile_510534(stringId, 0);
        entry = script_CodeEntries_6B491C[stringId - 1];
    }
    if (entry->compiledStart) {
        codeEndOffset = entry->compiledEnd;
    } else {
        codeEndOffset = entry->codeCapacity;
    }
    return script_CreateThread_510A49(
        stringId, 0, entry->compiledStart, codeEndOffset, param);
}

/* ------------------------------------------------------------------ */
/*  StopThread -- param-matched cleanup chain walker.                  */
/* ------------------------------------------------------------------ */

int __cdecl script_StopThread_510913(int param)
{
    int result = 0;
    int i;
    int j;
    int k;

    for (i = 0; i < script_CodeBlockCount_632D48; ++i) {
        if (script_CodeBlocks_6B4920[i].stringId
            && (param == script_CodeBlocks_6B4920[i].thread.param || param == -1))
        {
            script_CleanupStringRefs_50FF08(script_CodeBlocks_6B4920[i].stringId);
            if (param != -1) {
                for (j = i;
                     script_CodeBlocks_6B4920[j].parentThread;
                     script_CleanupStringRefs_50FF08(script_CodeBlocks_6B4920[j].stringId))
                {
                    j = script_CodeBlocks_6B4920[j].parentThread - 1;
                }
                for (k = i;
                     script_CodeBlocks_6B4920[k].prevBlock;
                     script_CleanupStringRefs_50FF08(script_CodeBlocks_6B4920[k].stringId))
                {
                    k = script_CodeBlocks_6B4920[k].prevBlock - 1;
                }
            }
        }
        result = i + 1;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Tick -- per-tick scheduler.                                         */
/* ------------------------------------------------------------------ */

void __cdecl script_Tick_510C8E(struct swe_tick_context *tickContext, int tickId)
{
    int result;
    int v3;
    int i;
    int j;
    int k;
    struct script_code_block *block;
    int v8;

    for (i = 0; i < script_StringCapacity_632D44; ++i) {
        if (script_CodeEntries_6B491C[i]) {
            script_CodeEntries_6B491C[i]->refCount = 0;
        }
    }
    for (j = 0; j < script_CodeBlockCount_632D48; ++j) {
        block = &script_CodeBlocks_6B4920[j];
        if (block->stringId) {
            ++script_CodeEntries_6B491C[block->stringId - 1]->refCount;
        }
        if (!block->stringId
            || block->parentThread
            || block->thread.tickGroupId != tickId)
        {
            continue;
        }
        v8 = 50000;
        while (1) {
            while (block->prevBlock
                   && script_CodeBlocks_6B4920[block->prevBlock - 1].stringId)
            {
                block = &script_CodeBlocks_6B4920[block->prevBlock - 1];
            }
            block->thread.yieldFlag   = 0;
            block->thread.tickContext = tickContext;
            v3 = script_ExecuteStep_512FD0(&block->thread, script_CompilerState_6B4928);
            if (!v3) {
                goto LABEL_26;
            }
            if (v3 != -1) {
                break;
            }
            if (!block->parentThread) {
                goto LABEL_22;
            }
            result = block->thread.frames[0].result;
            block = &script_CodeBlocks_6B4920[block->parentThread - 1];
            script_ClearCodeBlock_510C44(
                &script_CodeBlocks_6B4920[block->prevBlock - 1]);
            block->thread.frames[0].result = result;
        LABEL_26:
            if (!block->thread.yieldFlag && !script_CompilerState_6B4928) {
                if (--v8) {
                    continue;
                }
            }
            goto LABEL_29;
        }
        script_ReportError_511079(block, block->thread.ip);
        while (block->parentThread) {
            block = &script_CodeBlocks_6B4920[block->parentThread - 1];
            script_ClearCodeBlock_510C44(
                &script_CodeBlocks_6B4920[block->prevBlock - 1]);
        }
    LABEL_22:
        script_ClearCodeBlock_510C44(block);
    LABEL_29:
        if (!v8) {
            script_Share_6B4830->Printf_50C66C(THREAD_STUCK_IN_LOOP_6334C4);
            script_ClearCodeBlock_510C44(block);
        }
    }
    for (k = 0; k < script_StringCapacity_632D44; ++k) {
        if (script_CodeEntries_6B491C[k]
            && (script_CodeEntries_6B491C[k]->flags & 1) != 0
            && !script_CodeEntries_6B491C[k]->refCount)
        {
            script_ReleaseString_50FE7E(k + 1);
        }
    }
    script_DebugDisplay_511486();
}

/* ------------------------------------------------------------------ */
/*  Load -- CODExxxxCHDR container loader + thread relocator.           */
/* ------------------------------------------------------------------ */

int __cdecl script_Load_50EED9(void *file)
{
    int v2, v3, v4, v5, v6, v7, v8, v9, v10;
    int v11, v12, v13;
    struct script_code_entry *v14;
    int v15, v16, v17, v18, v19, v20;
    void *v21;
    struct script_code_entry v22;
    unsigned int v23[4];
    int v24;
    int v25;
    int i;
    int v27;
    int v28;
    int v29;
    struct script_code_entry *entry;

    script_Reset_50DFEF();
    if (!script_FileService_6B4828->Read_51D38D(file, v23, 16)) {
        return -107;
    }
    v2 = script_FileService_6B4828->GetChar_51D56D(file) << 24;
    v3 = (script_FileService_6B4828->GetChar_51D56D(file) << 16) | v2;
    v4 = (script_FileService_6B4828->GetChar_51D56D(file) << 8) | v3;
    v27 = script_FileService_6B4828->GetChar_51D56D(file) | v4;
    v5 = script_FileService_6B4828->GetChar_51D56D(file) << 24;
    v6 = (script_FileService_6B4828->GetChar_51D56D(file) << 16) | v5;
    v7 = (script_FileService_6B4828->GetChar_51D56D(file) << 8) | v6;
    v28 = script_FileService_6B4828->GetChar_51D56D(file) | v7;
    v8 = script_FileService_6B4828->GetChar_51D56D(file) << 24;
    v9 = (script_FileService_6B4828->GetChar_51D56D(file) << 16) | v8;
    v10 = (script_FileService_6B4828->GetChar_51D56D(file) << 8) | v9;
    v29 = script_FileService_6B4828->GetChar_51D56D(file) | v10;
    /* Magic = "CODE" big-endian. byteswap of 0x45444F43 = "CODE". */
    if (_byteswap_ulong(v23[0]) != 1129268293u || v27 != 4097) {
        return -102;
    }
    for (i = 0; i < v28; ++i) {
        script_FileService_6B4828->Read_51D38D(file, v23, 8);
        v11 = script_FileService_6B4828->GetChar_51D56D(file) << 24;
        v12 = (script_FileService_6B4828->GetChar_51D56D(file) << 16) | v11;
        v13 = (script_FileService_6B4828->GetChar_51D56D(file) << 8) | v12;
        i = script_FileService_6B4828->GetChar_51D56D(file) | v13;
        script_FileService_6B4828->Read_51D38D(file, &v22, 268);
        v14 = (struct script_code_entry *)script_MemoryService_6B4820->Alloc_55032D(
            v22.codeCapacity + 268, CODE_C_633160, 793);
        script_CodeEntries_6B491C[i] = v14;
        v24 = (script_CodeEntries_6B491C[i] != 0) - 1;
        if (v24) {
            return v24;
        }
        memset(script_CodeEntries_6B491C[i], 0, (size_t)(v22.codeCapacity + 268));
        memcpy(script_CodeEntries_6B491C[i], &v22, sizeof(struct script_code_entry));
        entry = script_CodeEntries_6B491C[i];
        if (entry->externalPath[0]) {
            v21 = (void *)script_FileService_6B4828->Open_51D360(
                entry->externalPath, RB_633184);
            if (!v21) {
                script_Share_6B4830->Printf_50C66C(
                    CAN_T_LOAD_CODE_MODULE_S_633188, entry->externalPath);
                return -103;
            }
            script_FileService_6B4828->Read_51D38D(
                v21, entry->code, entry->codeCapacity);
            script_FileService_6B4828->Close_51D378(v21);
        } else {
            /* Save wrote codeCapacity + 268 bytes from the entry start, so
             * the first two code bytes travel in the 268-byte header and
             * the body continues at entry + 0x10C (&entry[1]). */
            script_FileService_6B4828->Read_51D38D(
                file, (char *)(entry + 1), entry->codeCapacity);
        }
    }
    for (i = 0; i < v29; ++i) {
        script_FileService_6B4828->Read_51D38D(file, v23, 8);
        v15 = script_FileService_6B4828->GetChar_51D56D(file) << 24;
        v16 = (script_FileService_6B4828->GetChar_51D56D(file) << 16) | v15;
        v17 = (script_FileService_6B4828->GetChar_51D56D(file) << 8) | v16;
        i = script_FileService_6B4828->GetChar_51D56D(file) | v17;
        v18 = script_FileService_6B4828->GetChar_51D56D(file) << 24;
        v19 = (script_FileService_6B4828->GetChar_51D56D(file) << 16) | v18;
        v20 = (script_FileService_6B4828->GetChar_51D56D(file) << 8) | v19;
        v25 = -(script_FileService_6B4828->GetChar_51D56D(file) | v20);
        script_FileService_6B4828->Read_51D38D(
            file, &script_CodeBlocks_6B4920[i], 21700);
        v25 += (int)(intptr_t)script_CodeEntries_6B491C[
            script_CodeBlocks_6B4920[i].stringId - 1]->code;
        script_CodeBlocks_6B4920[i].thread.codeBase += v25;
        script_CodeBlocks_6B4920[i].thread.codeEnd  += v25;
        script_CodeBlocks_6B4920[i].thread.ip       += v25;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  ReportError -- 3-line context dump with caret.                      */
/* ------------------------------------------------------------------ */

/** @brief Reports a script error with source-line context.
 *  Original: CODE.C */
void __cdecl script_ReportError_511079(struct script_code_block *block, char *errorPos)
{
    struct script_code_entry *entry;
    char  *Line_5100CA;
    char  *v4, *v5, *v6, *v7, *v8;
    size_t v9, v10, Count, v12, v13, v14;
    char   Destination[88];
    int    size;
    char  *Str;
    int    outLine = 0;
    int    outCol  = 0;

    script_PosToLineCol_5113CE(block->stringId, &outCol, &outLine, errorPos);
    entry = script_CodeEntries_6B491C[block->stringId - 1];
    script_Share_6B4830->Printf_50C66C(
        THREAD_S_STOPPED_ON_LINE_HD_COL_HD_6334DC,
        entry->name,
        outLine + 1,
        outCol + 1);
    if (!entry->compiledStart) {
        size = 1;
        Line_5100CA = script_GetLine_5100CA(block->stringId, outLine - 1);
        if (strlen(Line_5100CA)) {
            v4 = script_GetLine_5100CA(block->stringId, outLine - 1);
            v14 = strlen(v4);
        } else {
            v14 = (size_t)size;
        }
        size = (int)v14 + 1;
        v5 = script_GetLine_5100CA(block->stringId, outLine);
        if (v14 + 1 <= strlen(v5)) {
            v6 = script_GetLine_5100CA(block->stringId, outLine);
            v13 = strlen(v6);
        } else {
            v13 = (size_t)size;
        }
        size = (int)v13 + 1;
        v7 = script_GetLine_5100CA(block->stringId, outLine + 1);
        if (v13 + 1 <= strlen(v7)) {
            v8 = script_GetLine_5100CA(block->stringId, outLine + 1);
            v12 = strlen(v8);
        } else {
            v12 = (size_t)size;
        }
        size = (int)v12 + 1;
        if ((int)(v12 + 1) > 80) {
            size = 80;
        }
        memset(Destination, ' ', (size_t)size);
        Destination[size] = 0;
        Str = script_GetLine_5100CA(block->stringId, outLine - 1);
        if (size >= (int)strlen(Str)) {
            Count = strlen(Str);
            strncpy(Destination, Str, Count);
        } else {
            strncpy(Destination, Str, (size_t)size);
        }
        script_Share_6B4830->Printf_50C66C(FMT_3HS_S_633508, outLine, Destination);
        memset(Destination, ' ', (size_t)size);
        Destination[size] = 0;
        Str = script_GetLine_5100CA(block->stringId, outLine);
        if (size >= (int)strlen(Str)) {
            v10 = strlen(Str);
            strncpy(Destination, Str, v10);
        } else {
            strncpy(Destination, Str, (size_t)size);
        }
        script_Share_6B4830->Printf_50C66C(FMT_3HS_S_633514, outLine + 1, Destination);
        memset(Destination, ' ', (size_t)size);
        Destination[size] = 0;
        Destination[outCol] = '^';
        script_Share_6B4830->Printf_50C66C(FMT_S_633520, Destination);
        memset(Destination, ' ', (size_t)size);
        Destination[size] = 0;
        Str = script_GetLine_5100CA(block->stringId, outLine + 1);
        if (size >= (int)strlen(Str)) {
            v9 = strlen(Str);
            strncpy(Destination, Str, v9);
        } else {
            strncpy(Destination, Str, (size_t)size);
        }
        script_Share_6B4830->Printf_50C66C(FMT_3HS_S_63352C, outLine + 2, Destination);
    }
}
