/**
 * @file script_tick.c
 * @brief Runs the threads of the scripts, starts and stops them, frees scripts, loads a saved state and reports where
 *        a script ended with an error.
 *
 * How the scripts take turns is described in docs/architecture/insane/clami.md.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "insane/memory.h"
#include "insane/stdfile.h"
#include "lecshare/types.h"
#include "script/service.h"
#include "script/types.h"
#include "symtable/service.h"

#include "internal/script_codes.h"
#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  Strings.                                                          */
/* ------------------------------------------------------------------ */

/* The memory service gets the source file of each allocation and release. */
static char CODE_C_632F24[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_632F48[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_632F6C[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_633160[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_633370[] = "F:\\btm\\insane\\source\\clami\\Code.c";
static char RB_633184[] = "rb";
static char CAN_T_LOAD_CODE_MODULE_S_633188[] = "Can't load code module %s";
static char THREAD_STUCK_IN_LOOP_6334C4[] = "Thread stuck in loop";
static char THREAD_S_STOPPED_ON_LINE_HD_COL_HD_6334DC[] = "Thread '%s' stopped on line %hd, col %hd";
static char FMT_3HS_S_633508[] = "%03hd   %s";
static char FMT_3HS_S_633514[] = "%03hd   %s";
static char FMT_S_633520[] = "      %s";
static char FMT_3HS_S_63352C[] = "%03hd   %s";

/** Steps that a script and the procedures it calls can take in one tick. */
#define SCRIPT_TICK_STEPS 50000

/** Value of `param` that stands for every thread. */
#define SCRIPT_PARAM_ALL (-1)

/* ------------------------------------------------------------------ */
/*  Freeing threads and scripts.                                      */
/* ------------------------------------------------------------------ */

/** @brief Gets the thread with a number, from 1. */
static struct script_code_block *script_BlockOf(int threadId)
{
    return &script_CodeBlocks_6B4920[threadId - 1];
}

/** @brief Ends one thread: its block is free, its caller has no running call, and its scope is freed. */
void __cdecl script_ClearCodeBlock_510C44(struct script_code_block *block)
{
    block->stringId = 0;

    if (block->parentThread)
    {
        script_BlockOf(block->parentThread)->prevBlock = 0;
    }

    script_SymtableService_6B4918->FreeEntry_51253F(block->thread.runtimeScope);
}

/** @brief Ends every thread that runs a script, with its callers and the calls it waits for. */
void __cdecl script_CleanupStringRefs_50FF08(int stringId)
{
    struct script_code_block *block;
    int i;

    if (!stringId || !script_CodeEntries_6B491C[stringId - 1])
    {
        return;
    }

    for (i = 0; i < script_CodeBlockCount_632D48; ++i)
    {
        if (script_CodeBlocks_6B4920[i].stringId != stringId)
        {
            continue;
        }

        script_ClearCodeBlock_510C44(&script_CodeBlocks_6B4920[i]);

        for (block = &script_CodeBlocks_6B4920[i]; block->parentThread;)
        {
            block = script_BlockOf(block->parentThread);
            script_ClearCodeBlock_510C44(block);
        }

        for (block = &script_CodeBlocks_6B4920[i]; block->prevBlock;)
        {
            block = script_BlockOf(block->prevBlock);
            script_ClearCodeBlock_510C44(block);
        }
    }
}

void __cdecl script_FreeString_510839(int *stringIdPtr)
{
    if (script_CodeEntries_6B491C && *stringIdPtr && script_CodeEntries_6B491C[*stringIdPtr - 1])
    {
        script_ReleaseString_50FE7E(*stringIdPtr);
        *stringIdPtr = 0;
    }
}

int __cdecl script_ReleaseString_50FE7E(int stringId)
{
    struct script_code_entry *entry;

    if (!stringId)
    {
        return 0;
    }

    if (!script_CodeEntries_6B491C[stringId - 1])
    {
        return stringId;
    }

    script_CleanupStringRefs_50FF08(stringId);
    entry = script_CodeEntries_6B491C[stringId - 1];
    script_SymtableService_6B4918->FreeEntry_51253F(entry->scopeIndex);

    if (script_CodeEntries_6B491C[stringId - 1])
    {
        script_MemoryService_6B4820->Free_550477(script_CodeEntries_6B491C[stringId - 1], CODE_C_633370, 1164);
    }

    script_CodeEntries_6B491C[stringId - 1] = NULL;
    return (int)(intptr_t)script_CodeEntries_6B491C;
}

int __cdecl script_Reset_50DFEF(void)
{
    int i;

    for (i = 0; i < script_StringCapacity_632D44; ++i)
    {
        if (script_CodeEntries_6B491C[i])
        {
            script_MemoryService_6B4820->Free_550477(script_CodeEntries_6B491C[i], CODE_C_632F6C, 414);
            script_CodeEntries_6B491C[i] = NULL;
        }
    }

    for (i = 0; i < script_CodeBlockCount_632D48; ++i)
    {
        if (script_CodeBlocks_6B4920[i].stringId)
        {
            script_CleanupStringRefs_50FF08(script_CodeBlocks_6B4920[i].stringId);
        }
    }

    return i;
}

/** @brief Frees all scripts and threads and the tables that hold them. */
void __cdecl script_FreeState_50DF82(void)
{
    script_Reset_50DFEF();

    if (script_CodeEntries_6B491C)
    {
        script_MemoryService_6B4820->Free_550477(script_CodeEntries_6B491C, CODE_C_632F24, 397);
    }

    script_CodeEntries_6B491C = NULL;

    if (script_CodeBlocks_6B4920)
    {
        script_MemoryService_6B4820->Free_550477(script_CodeBlocks_6B4920, CODE_C_632F48, 398);
    }

    script_CodeBlocks_6B4920 = NULL;
    script_ClearGlobals_512F52();
}

void __cdecl script_Cleanup_50DDC0(void)
{
    script_Share_6B4830->ReleaseService_50BDBD(script_MemoryService_6B4820);
    script_Share_6B4830->ReleaseService_50BDBD(script_FileService_6B4828);
    script_Share_6B4830->ReleaseService_50BDBD(script_SymtableService_6B4918);

    if (script_VirthercService_6B4908)
    {
        script_Share_6B4830->ReleaseService_50BDBD(script_VirthercService_6B4908);
    }

    script_FreeState_50DF82();
}

/* ------------------------------------------------------------------ */
/*  Starting, stopping and running threads.                           */
/* ------------------------------------------------------------------ */

int __cdecl script_Execute_510881(int stringId, int param)
{
    const struct script_code_entry *entry;

    if (script_AutoCompile_632D4C && !script_CodeEntries_6B491C[stringId - 1]->compiledStart)
    {
        script_Compile_510534(stringId, 0);
    }

    /* The compiler allocates the entry again. A script that did not compile runs from its source text. */
    entry = script_CodeEntries_6B491C[stringId - 1];
    return script_CreateThread_510A49(stringId, 0, entry->compiledStart,
                                      entry->compiledStart ? entry->compiledEnd : entry->codeCapacity, param);
}

int __cdecl script_StopThread_510913(int param)
{
    const struct script_code_block *block;
    int i;

    for (i = 0; i < script_CodeBlockCount_632D48; ++i)
    {
        block = &script_CodeBlocks_6B4920[i];

        if (!block->stringId || (param != block->thread.param && param != SCRIPT_PARAM_ALL))
        {
            continue;
        }

        script_CleanupStringRefs_50FF08(block->stringId);

        if (param == SCRIPT_PARAM_ALL)
        {
            continue;
        }

        while (block->parentThread)
        {
            block = script_BlockOf(block->parentThread);
            script_CleanupStringRefs_50FF08(block->stringId);
        }

        for (block = &script_CodeBlocks_6B4920[i]; block->prevBlock;)
        {
            block = script_BlockOf(block->prevBlock);
            script_CleanupStringRefs_50FF08(block->stringId);
        }
    }

    return i;
}

/**
 * @brief Ends the running call of a thread.
 *
 * @return The thread of the caller.
 */
static struct script_code_block *script_ReturnToCaller(const struct script_code_block *block)
{
    struct script_code_block *caller = script_BlockOf(block->parentThread);

    script_ClearCodeBlock_510C44(script_BlockOf(caller->prevBlock));
    return caller;
}

/**
 * @brief Runs a script, in the procedure it is in, until it waits, ends or has used the steps of the tick. While
 *        script_CompilerState_6B4928 is set, it takes one step.
 */
static void script_RunThread(struct script_code_block *block, struct swe_tick_context *tickContext)
{
    int stepBudget = SCRIPT_TICK_STEPS;
    int stepResult;

    do
    {
        while (block->prevBlock && script_BlockOf(block->prevBlock)->stringId)
        {
            block = script_BlockOf(block->prevBlock);
        }

        block->thread.yieldFlag = 0;
        block->thread.tickContext = tickContext;
        stepResult = script_ExecuteStep_512FD0(&block->thread, script_CompilerState_6B4928);

        if (stepResult == SCRIPT_ENDED && block->parentThread)
        {
            int childResult = block->thread.frames[0].result;

            block = script_ReturnToCaller(block);
            block->thread.frames[0].result = childResult;
        }
        else if (stepResult)
        {
            if (stepResult != SCRIPT_ENDED)
            {
                script_ReportError_511079(block, block->thread.ip);

                while (block->parentThread)
                {
                    block = script_ReturnToCaller(block);
                }
            }

            script_ClearCodeBlock_510C44(block);
            return;
        }
    } while (!block->thread.yieldFlag && !script_CompilerState_6B4928 && --stepBudget);

    if (!stepBudget)
    {
        script_Share_6B4830->Printf_50C66C(THREAD_STUCK_IN_LOOP_6334C4);
        script_ClearCodeBlock_510C44(block);
    }
}

void __cdecl script_Tick_510C8E(struct swe_tick_context *tickContext, int tickId)
{
    struct script_code_entry *entry;
    struct script_code_block *block;
    int i;

    for (i = 0; i < script_StringCapacity_632D44; ++i)
    {
        if (script_CodeEntries_6B491C[i])
        {
            script_CodeEntries_6B491C[i]->refCount = 0;
        }
    }

    for (i = 0; i < script_CodeBlockCount_632D48; ++i)
    {
        block = &script_CodeBlocks_6B4920[i];

        if (!block->stringId)
        {
            continue;
        }

        ++script_CodeEntries_6B491C[block->stringId - 1]->refCount;

        if (!block->parentThread && block->thread.tickGroupId == tickId)
        {
            script_RunThread(block, tickContext);
        }
    }

    for (i = 0; i < script_StringCapacity_632D44; ++i)
    {
        entry = script_CodeEntries_6B491C[i];

        if (entry && (entry->flags & SCRIPT_ENTRY_RELEASE_UNUSED) && !entry->refCount)
        {
            script_ReleaseString_50FE7E(i + 1);
        }
    }

    script_DebugDisplay_511486();
}

/* ------------------------------------------------------------------ */
/*  Loading a saved state.                                            */
/* ------------------------------------------------------------------ */

/** Version of the file with the state of the scripts. */
#define SCRIPT_SAVE_VERSION 0x1001

/** What script_Load_50EED9 returns when it fails, besides -1 for memory. */
enum script_load_error
{
    SCRIPT_LOAD_BAD_HEADER = -102,
    SCRIPT_LOAD_NO_EXTERNAL_FILE = -103,
    SCRIPT_LOAD_NO_HEADER = -107
};

/** @brief Reads a 32-bit big-endian number. */
static int script_ReadBigEndian(void *file)
{
    unsigned int value = 0;
    int i;

    for (i = 0; i < 4; ++i)
    {
        value = (value << 8) | (unsigned int)script_FileService_6B4828->GetChar_51D56D(file);
    }

    return (int)value;
}

/**
 * @brief Loads one script of a saved state.
 *
 * @param file The file, behind the header of the chunk.
 * @param index The slot of the script, from 0.
 * @return 0, -1 without memory, or a value of enum script_load_error.
 */
static int script_LoadEntry(void *file, int index)
{
    struct script_code_entry entryHeader;
    struct script_code_entry *entry;
    void *extFile;
    int size;

    script_FileService_6B4828->Read_51D38D(file, &entryHeader, (int)sizeof(entryHeader));
    size = entryHeader.codeCapacity + (int)sizeof(entryHeader);
    entry = script_MemoryService_6B4820->Alloc_55032D(size, CODE_C_633160, 793);
    script_CodeEntries_6B491C[index] = entry;

    if (!entry)
    {
        return -1;
    }

    memset(entry, 0, (size_t)size);
    memcpy(entry, &entryHeader, sizeof(entryHeader));

    if (!entry->externalPath[0])
    {
        /* The first two bytes of the code are in the header. */
        script_FileService_6B4828->Read_51D38D(file, entry + 1, entry->codeCapacity);
        return 0;
    }

    extFile = script_FileService_6B4828->Open_51D360(entry->externalPath, RB_633184);

    if (!extFile)
    {
        script_Share_6B4830->Printf_50C66C(CAN_T_LOAD_CODE_MODULE_S_633188, entry->externalPath);
        return SCRIPT_LOAD_NO_EXTERNAL_FILE;
    }

    script_FileService_6B4828->Read_51D38D(extFile, entry->code, entry->codeCapacity);
    script_FileService_6B4828->Close_51D378(extFile);
    return 0;
}

/**
 * @brief Loads one thread of a saved state.
 *
 * @param file The file, behind the header of the chunk.
 * @param index The slot of the thread, from 0.
 */
static void script_LoadBlock(void *file, int index)
{
    struct script_code_block *block = &script_CodeBlocks_6B4920[index];
    int savedCode = script_ReadBigEndian(file);
    int relocDelta;

    script_FileService_6B4828->Read_51D38D(file, block, (int)sizeof(*block));

    /* The addresses in the thread are those of the run that saved it. */
    relocDelta = (int)(intptr_t)script_CodeEntries_6B491C[block->stringId - 1]->code - savedCode;
    block->thread.codeBase += relocDelta;
    block->thread.codeEnd += relocDelta;
    block->thread.ip += relocDelta;
}

int __cdecl script_Load_50EED9(void *file)
{
    char chunkHeader[16];
    int version;
    int entryCount;
    int blockCount;
    int rc;
    int i;

    script_Reset_50DFEF();

    if (!script_FileService_6B4828->Read_51D38D(file, chunkHeader, 16))
    {
        return SCRIPT_LOAD_NO_HEADER;
    }

    version = script_ReadBigEndian(file);
    entryCount = script_ReadBigEndian(file);
    blockCount = script_ReadBigEndian(file);

    if (memcmp(chunkHeader, "CODE", 4) || version != SCRIPT_SAVE_VERSION)
    {
        return SCRIPT_LOAD_BAD_HEADER;
    }

    /* Quirk: the slot read from a chunk is also the counter, so with empty slots the last chunks can stay unread. */
    for (i = 0; i < entryCount; ++i)
    {
        script_FileService_6B4828->Read_51D38D(file, chunkHeader, 8);
        i = script_ReadBigEndian(file);
        rc = script_LoadEntry(file, i);

        if (rc)
        {
            return rc;
        }
    }

    for (i = 0; i < blockCount; ++i)
    {
        script_FileService_6B4828->Read_51D38D(file, chunkHeader, 8);
        i = script_ReadBigEndian(file);
        script_LoadBlock(file, i);
    }

    return 0;
}

/* ------------------------------------------------------------------ */
/*  Reporting an error.                                               */
/* ------------------------------------------------------------------ */

/** @brief Fills @p lineBuf with the first @p width characters of @p line, with blanks behind it, and a 0. */
static void script_FillLine(char *lineBuf, int width, const char *line)
{
    size_t length = strlen(line);

    memset(lineBuf, ' ', (size_t)width);
    lineBuf[width] = 0;
    memcpy(lineBuf, line, length < (size_t)width ? length : (size_t)width);
}

void __cdecl script_ReportError_511079(struct script_code_block *block, char *errorPos)
{
    struct script_code_entry *entry = script_CodeEntries_6B491C[block->stringId - 1];
    char lineBuf[88];
    char *line;
    int prevWidth;
    int curWidth;
    int nextWidth;
    int width;
    int outLine = 0;
    int outCol = 0;

    script_PosToLineCol_5113CE(block->stringId, &outCol, &outLine, errorPos);
    script_Share_6B4830->Printf_50C66C(THREAD_S_STOPPED_ON_LINE_HD_COL_HD_6334DC, entry->name, outLine + 1, outCol + 1);

    if (entry->compiledStart)
    {
        return;
    }

    /* The printed lines are as wide as the longest of the three, at most 80 characters. */
    prevWidth = (int)strlen(script_GetLine_5100CA(block->stringId, outLine - 1));

    if (!prevWidth)
    {
        prevWidth = 1;
    }

    curWidth = (int)strlen(script_GetLine_5100CA(block->stringId, outLine));

    if (prevWidth + 1 > curWidth)
    {
        curWidth = prevWidth + 1;
    }

    nextWidth = (int)strlen(script_GetLine_5100CA(block->stringId, outLine + 1));

    if (curWidth + 1 > nextWidth)
    {
        nextWidth = curWidth + 1;
    }

    width = nextWidth + 1;

    if (width > 80)
    {
        width = 80;
    }

    line = script_GetLine_5100CA(block->stringId, outLine - 1);
    script_FillLine(lineBuf, width, line);
    script_Share_6B4830->Printf_50C66C(FMT_3HS_S_633508, outLine, lineBuf);

    line = script_GetLine_5100CA(block->stringId, outLine);
    script_FillLine(lineBuf, width, line);
    script_Share_6B4830->Printf_50C66C(FMT_3HS_S_633514, outLine + 1, lineBuf);

    script_FillLine(lineBuf, width, "");

    /* Guard: an error behind the end of the printed line gets no mark, and a mark right at the end keeps the text
     * ended. */
    if (outCol <= width)
    {
        lineBuf[outCol] = '^';
        lineBuf[width + 1] = 0;
    }

    script_Share_6B4830->Printf_50C66C(FMT_S_633520, lineBuf);

    line = script_GetLine_5100CA(block->stringId, outLine + 1);
    script_FillLine(lineBuf, width, line);
    script_Share_6B4830->Printf_50C66C(FMT_3HS_S_63352C, outLine + 2, lineBuf);
}
