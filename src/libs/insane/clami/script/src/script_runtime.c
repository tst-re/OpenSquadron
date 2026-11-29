/**
 * @file script_runtime.c
 * @brief Runtime-side accessors that don't drag in the
 *        ExecuteStep / Tick cycle.
 *
 * Functions in this TU:
 *   - script_GetSource_51002C   (returns a malloc'd copy of the
 *                                source-text body; reverses the
 *                                preprocessor before copying and
 *                                re-applies it after)
 *   - script_IsRunning_510F79   (string-id occupancy scan over
 *                                the code-block pool)
 *   - script_IsParamRunning_510FDB (param-value occupancy scan)
 *   - script_DebugDisplay_511486 (VIRTHERC console dump; flag-gated;
 *                                no-op when DebugFlags low bits
 *                                aren't set or when VIRTHERC service
 *                                wasn't acquired)
 *
 * Original source file: CODE.C
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lecshare/types.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "script/types.h"
#include "script/service.h"
#include "symtable/service.h"

#include "internal/script_internal.h"

/* String slots referenced by DebugDisplay. */
static char CODE_C_633394[]               = "F:\\btm\\insane\\source\\clami\\Code.c";
static char GLOBAL_SYMBOLS_633538[]       = "GLOBAL SYMBOLS";
static char CODE_BLOCKS_D_633548[]        = "CODE BLOCKS: %d\n";
static char THREADS_63355C[]              = "THREADS:\n\n";
static char SCRIPT_633568[]               = "(script)";
static char SCRIPT_LABEL_FORMAT_633574[]  = " %02d. %c(%d,%d): %s [%s]\n";
static char LOCALS_633590[]               = " Locals";
static char STATICS_633598[]              = " Statics";
static char DEBUG_LABEL_DEFAULT[]         = ""; /* script_DebugLabel_6B492C */

/* singleStep argument Tick and Compile pass to ExecuteStep /
 * CompileStep (0 in the shipping binary: nothing writes it). */
int script_CompilerState_6B4928;

/* 4-byte runtime label embedded in DebugDisplay output. The
 * binary leaves it BSS-zero unless an external tool sets it, so we
 * define an all-zero default. */
char script_DebugLabel_6B492C[4];

/* ------------------------------------------------------------------ */
/*  GetSource                                                          */
/* ------------------------------------------------------------------ */

void *__cdecl script_GetSource_51002C(int stringId)
{
    void *v2;
    struct script_code_entry *entry;
    int   codeCapacity;

    if (!stringId) {
        return NULL;
    }
    script_PrepareSource_50FBAA(stringId);
    entry = script_CodeEntries_6B491C[stringId - 1];
    codeCapacity = entry->codeCapacity;
    v2 = (void *)script_MemoryService_6B4820->Alloc_55032D(
        codeCapacity, CODE_C_633394, 1224);
    if (v2 != 0) {
        memcpy(v2, entry->code, (size_t)codeCapacity);
    }
    script_FinalizeCode_50F5D2(stringId);
    return v2;
}

/* ------------------------------------------------------------------ */
/*  IsRunning / IsParamRunning                                          */
/* ------------------------------------------------------------------ */

int __cdecl script_IsRunning_510F79(int stringId)
{
    int i;
    for (i = 0; i < script_CodeBlockCount_632D48; ++i) {
        if (script_CodeBlocks_6B4920[i].stringId == stringId
            || (script_CodeBlocks_6B4920[i].stringId && stringId == -1))
        {
            return 1;
        }
    }
    return 0;
}

int __cdecl script_IsParamRunning_510FDB(int param)
{
    int i;
    for (i = 0; i < script_CodeBlockCount_632D48; ++i) {
        if (script_CodeBlocks_6B4920[i].stringId
            && (param == -1
                || script_CodeBlocks_6B4920[i].thread.param == param))
        {
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  DebugDisplay                                                        */
/* ------------------------------------------------------------------ */

void __cdecl script_DebugDisplay_511486(void)
{
    int v0;
    int v1;
    int outLine = 0;
    int outCol  = 0;
    int i;
    int v7 = 0;
    struct script_code_entry *entry;
    struct script_code_block *block;
    char *name;
    int   compiledStart;

    if (!script_VirthercService_6B4908
        || (script_DebugFlags_6B4924 & 0xC0000000) == 0)
    {
        return;
    }

    v0 = script_VirthercService_6B4908->GetHeight_5B8C13();
    v1 = script_VirthercService_6B4908->GetWidth_5B8C20();
    script_VirthercService_6B4908->DrawBox_5B8BE8(0, 0, v1, v0, ' ');
    script_VirthercService_6B4908->SetCursor_5B89A6(0, 0);

    for (i = 0; i < script_StringCapacity_632D44; ++i) {
        if (script_CodeEntries_6B491C[i]) {
            ++v7;
        }
    }

    script_SymtableService_6B4918->DumpEntry_512E58(
        GLOBAL_SYMBOLS_633538, 0);
    script_VirthercService_6B4908->Printf_5B8A7E(CODE_BLOCKS_D_633548, v7);
    script_VirthercService_6B4908->Printf_5B8A7E(THREADS_63355C);

    for (i = 0; i < script_CodeBlockCount_632D48; ++i) {
        block = &script_CodeBlocks_6B4920[i];
        if (!block->stringId) {
            continue;
        }
        entry         = script_CodeEntries_6B491C[block->stringId - 1];
        name          = entry->name;
        compiledStart = entry->compiledStart;

        script_PosToLineCol_5113CE(block->stringId, &outCol, &outLine,
                                    block->thread.ip);
        if (compiledStart) {
            script_VirthercService_6B4908->PrintNoWrap_5B8B28(
                SCRIPT_LABEL_FORMAT_633574,
                v7, block->prevBlock != 0 ? 87 : 82,
                outLine, outCol, name, script_DebugLabel_6B492C);
        } else {
            script_VirthercService_6B4908->PrintNoWrap_5B8B28(
                SCRIPT_LABEL_FORMAT_633574,
                v7, block->prevBlock != 0 ? 87 : 82,
                outLine, outCol, name, SCRIPT_633568);
        }
        if (script_DebugFlags_6B4924 < 0) {
            script_SymtableService_6B4918->DumpEntry_512E58(
                LOCALS_633590, block->thread.runtimeScope);
            script_SymtableService_6B4918->DumpEntry_512E58(
                STATICS_633598, block->thread.entryScopeIndex);
        }
        ++v7;
    }
    (void)DEBUG_LABEL_DEFAULT;
}
