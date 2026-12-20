/**
 * @file script_code.c
 * @brief Code-entry allocator + #define / #include preprocessor +
 *        text/binary persistence helpers.
 *
 * Functions in this TU:
 *   - script_AllocCodeEntry_50F4A3 + script_AllocCodeEntryInternal_50F4C9
 *   - script_FinalizeCode_50F5D2 (preprocessor: #define / #include)
 *   - script_PrepareSource_50FBAA (inverse of FinalizeCode)
 *   - script_GetLine_5100CA + script_GetLineCount_510206
 *   - script_LoadCode_50F421 + script_LoadFromText_50E0B5
 *   - script_SaveToText_50E643 + script_Save_50E82E
 *
 * Entries are @c struct script_code_entry (script/types.h): a 0x10A-byte
 * header followed by the code bytes at @c code (offset 0x10A); every
 * entry is allocated as @c codeCapacity + sizeof(script_code_entry).
 *
 * Original source file: CODE.C
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lecshare/types.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "script/types.h"
#include "script/service.h"
#include "symtable/service.h"

#include "internal/script_internal.h"

static char CODE_C_6331DC[]           = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_633268[]           = "F:\\btm\\insane\\source\\clami\\Code.c";
static char CODE_C_63334C[]           = "F:\\btm\\insane\\source\\clami\\Code.c";
static char MAXIMUM_CODE_COUNT_EXCEEDED_6331C0[] = "Maximum code count exceeded";
static char ERROR_ALLOCATING_CODE_BLOCK_6331A4[] = "Error allocating code block";
static char DEFINE_633200[]           = "#define";
static char INCLUDE_633208[]          = "#include";
static char DEFINE_633318[]           = "#define";
static char INCLUDE_633320[]          = "//$$INCLUDE:";
static char INCLUDE_633330[]          = "//$$INCLUDE:";
static char ENDIINC_633340[]          = "//$$ENDINC";
static char INCLUDE_6332A0[]          = "//$$INCLUDE:";
static char ENDIINC_63328C[]          = "//$$ENDINC\r\n";
static char asc_63329C[]              = "\r\n";
static char RB_633264[]               = "rb";
static char RB_633184[]               = "rb";
static char CODE_INCLUDE_MANGLED_INCLUDE_FOUND_633214[] = "code_include() - mangled #include found";
static char CODE_INCLUDE_MANGLED_INCLUDE_FOUND_63323C[] = "code_include() - mangled #include found";
static char CODE_INCLUDE_NOT_ENOUGH_MEMORY_TO_INCLUDE_FILE_S_6332B0[] =
    "code_include(): Not enough memory to include file %s.";
static char CODE_INCLUDE_CANNOT_OPEN_INCLUDE_FILE_S_6332E8[] =
    "code_include(): Cannot open include file %s.";

static char ERROR_ALLOCATING_CODE_BLOCK_632FA8[]   = "Error allocating code block";
static char ERROR_ALLOCATING_CODE_BLOCK_632FFC[]   = "Error allocating code block";
static char ERROR_ALLOCATING_CODE_BLOCK_633088[]   = "Error allocating code block";
static char CODE_LOAD_CANNOT_OPEN_XCODE_FILE_S_632FC4[] =
    "code_load(): Cannot open XCODE file %s.";
static char UNEXPECTED_END_OF_FILE_IN_FCODE_BLOCK_633020[] =
    "Unexpected End of File in FCODE block.";
static char UNEXPECTED_END_OF_FILE_IN_FCODE_BLOCK_633054[] =
    "Unexpected End of File in FCODE block.";
static char UNKNOWN_CODE_TYPE_S_6330A4[] = "Unknown code type %s";
static char XCODE_632F94[]            = "XCODE";
static char CODE_632FEC[]             = "CODE";
static char FCODE_633018[]            = "FCODE";
static char FCSTART_63304C[]          = "FCSTART";
static char FCEND_633080[]            = "FCEND";
static char RB_632FA4[]               = "rb";

/* SaveToText format-string slots. */
static char asc_6330BC[]              = " ";
static char SCODE_D_S_6330C0[]        = "%sCODE %d %s\n";
static char S_6330D0[]                = "%s\n";
static char SFCODE_S_6330D4[]         = "%sFCODE %s\n";
static char S_FCSTART_6330E0[]        = "%s   FCSTART -----------------\n";
static char S_633100[]                = "%s\n";
static char S_FCEND_633104[]          = "%s   FCEND -------------------\n";
static char S_XCODE__S__S_633124[]    = "%sXCODE %s %s\n";
static char SCODE_0_633134[]          = "%sCODE 0\n";

/* Save (binary) markers. */
static char CODEXXXXCHDR_633140[]     = "CODExxxxCHDR";
static char BLCK_633150[]             = "BLCK";
static char THRD_633158[]             = "THRD";

/* ------------------------------------------------------------------ */
/*  AllocCodeEntry / AllocCodeEntryInternal                            */
/* ------------------------------------------------------------------ */

int __cdecl script_AllocCodeEntry_50F4A3(int codeCapacity, int parentScope, char *name)
{
    size_t v4 = strlen(name);
    return script_AllocCodeEntryInternal_50F4C9(codeCapacity, parentScope, name, v4);
}

int __cdecl script_AllocCodeEntryInternal_50F4C9(int codeCapacity,
                                                  int parentScope,
                                                  char *name,
                                                  size_t nameLen)
{
    struct script_code_entry *entry;
    int i;

    for (i = 0; i < script_StringCapacity_632D44 && script_CodeEntries_6B491C[i]; ++i) {
        ;
    }
    if (i >= script_StringCapacity_632D44) {
        script_Share_6B4830->Printf_50C66C(MAXIMUM_CODE_COUNT_EXCEEDED_6331C0);
        return 0;
    }

    /* The size includes code[2]: the two bytes after codeCapacity are 0. */
    entry = (struct script_code_entry *)script_MemoryService_6B4820->Alloc_55032D(
        codeCapacity + (int)sizeof(struct script_code_entry), CODE_C_6331DC, 899);
    if (entry == 0)
    {
        return 0;
    }
    memset(entry, 0, (size_t)codeCapacity + sizeof(struct script_code_entry));
    script_CodeEntries_6B491C[i] = entry;

    /* Guard: the name is cut to name[40]. */
    if (nameLen > sizeof(entry->name) - 1)
    {
        nameLen = sizeof(entry->name) - 1;
    }
    strncpy(entry->name, name, nameLen);
    entry->name[nameLen] = 0;
    entry->externalPath[0] = 0;
    entry->codeCapacity = codeCapacity;
    entry->scopeIndex = script_SymtableService_6B4918->AllocEntry_512494(parentScope);
    entry->parentScope = parentScope;
    return i + 1;
}

/* ------------------------------------------------------------------ */
/*  GetLine / GetLineCount                                             */
/* ------------------------------------------------------------------ */

int __cdecl script_GetLineCount_510206(int stringId)
{
    struct script_code_entry *entry = script_CodeEntries_6B491C[stringId - 1];
    char *v2    = entry->code;
    char *v3    = v2 + entry->codeCapacity;
    char  v4    = 13;
    char  v5;
    int   v6    = 0;

    while (v2 < v3) {
        v5 = v4;
        v4 = *v2++;
        if (v5 == 10) {
            ++v6;
        }
    }
    return v6;
}

char *__cdecl script_GetLine_5100CA(int stringId, int lineIndex)
{
    struct script_code_entry *entry = script_CodeEntries_6B491C[stringId - 1];
    char *v4    = entry->code;
    char *v6    = v4 + entry->codeCapacity;
    char  v7    = 10;
    char  v8;
    int   v5    = 0;
    int   v3;

    script_LineBuffer_6B4838[0] = 0;
    if (lineIndex < 0) {
        return script_LineBuffer_6B4838;
    }
    while (v4 < v6 && lineIndex > -2) {
        v8 = v7;
        v7 = *v4++;
        if (lineIndex < 0) {
            ++v5;
        }
        if (v8 == 10) {
            --lineIndex;
        }
    }
    if (v5) {
        if (v5 <= 199) {
            strncpy(script_LineBuffer_6B4838, v4 - v5 - 1, (size_t)v5);
        } else {
            strncpy(script_LineBuffer_6B4838, v4 - v5 - 1, 199);
        }
        v3 = (v5 <= 199) ? v5 : 199;
        script_LineBuffer_6B4838[v3] = 0;
        if (script_LineBuffer_6B4838[0]) {
            size_t lblen = strlen(script_LineBuffer_6B4838);
            if (lblen > 0 && script_LineBuffer_6B4838[lblen - 1] < 32) {
                script_LineBuffer_6B4838[lblen - 1] = 0;
            }
        }
    }
    return script_LineBuffer_6B4838;
}

/* ------------------------------------------------------------------ */
/*  FinalizeCode  --  #define + #include preprocessor                  */
/* ------------------------------------------------------------------ */

int __cdecl script_FinalizeCode_50F5D2(int stringId)
{
    int   i;
    int   insertSize;
    void *includeFile;
    int   pathStart;
    int   entryIdx;
    char *code;
    char  includePath[200];
    int   directiveOff;
    int   pathLen;
    int   srcIdx;
    int   pathEnd;
    char  savedChar;
    char *cursor;
    int   includeSize;
    int includeCount;
    struct script_code_entry *grown;

    includeCount = 0;
    entryIdx = stringId - 1;
    code = script_CodeEntries_6B491C[entryIdx]->code;
    for (cursor = code; *cursor; ++cursor) {
        if (*cursor == 35 && !strncmp(cursor, DEFINE_633200, 7u)) {
            for (cursor += 7; *cursor && (*cursor == 32 || *cursor == 9); ++cursor) {
                ;
            }
            while (*cursor && *cursor != 32 && *cursor != 9) {
                ++cursor;
            }
            if (*cursor) {
                *cursor++ = 61;
            }
            while (*cursor && *cursor != 10) {
                ++cursor;
            }
            if (*cursor) {
                *cursor = 59;
            }
        }
        /* Guard: a directive at the end of the code stops the scan at its
         * terminator instead of stepping past it. */
        if (!*cursor)
        {
            break;
        }
        if (*cursor == 35 && !strncmp(cursor, INCLUDE_633208, 8u)) {
            directiveOff = (int)(cursor - code);
            for (cursor += 8; *cursor > 0 && *cursor <= 32; ++cursor) {
                ;
            }
            if (*cursor == 34) {
                pathStart = (int)(++cursor - code);
                while (*cursor && *cursor != 34) {
                    ++cursor;
                }
                pathEnd = (int)(cursor - code);
            } else {
                if (*cursor != 60) {
                    script_Share_6B4830->Printf_50C66C(
                        CODE_INCLUDE_MANGLED_INCLUDE_FOUND_633214);
                    return -1;
                }
                pathStart = (int)(++cursor - code);
                while (*cursor && *cursor != 62) {
                    ++cursor;
                }
                pathEnd = (int)(cursor - code);
            }
            /* Guard: a path without its closing quote or '>' is mangled too. */
            if (pathEnd <= pathStart || !code[pathEnd])
            {
                script_Share_6B4830->Printf_50C66C(
                    CODE_INCLUDE_MANGLED_INCLUDE_FOUND_63323C);
                return -2;
            }
            /* Guard: a path longer than includePath, or more includes than
             * SCRIPT_MAX_INCLUDES in one code entry (a file that includes
             * itself), is not opened. */
            if (pathEnd - pathStart >= (int)sizeof(includePath) || includeCount >= SCRIPT_MAX_INCLUDES)
            {
                script_Share_6B4830->Printf_50C66C(CODE_INCLUDE_CANNOT_OPEN_INCLUDE_FILE_S_6332E8,
                                                   "(too long or too deep)");
                continue;
            }
            ++includeCount;
            savedChar = code[pathEnd];
            code[pathEnd] = 0;
            srcIdx = 0;
            pathLen = 0;
            while (srcIdx <= pathEnd - pathStart) {
                if (code[srcIdx + pathStart] != 92 || code[srcIdx + 1 + pathStart] != 92) {
                    includePath[pathLen++] = code[srcIdx + pathStart];
                }
                ++srcIdx;
            }
            includeFile = (void *)script_FileService_6B4828->Open_51D360(includePath, RB_633264);
            if (includeFile) {
                code[pathEnd] = savedChar;
                includeSize = script_FileService_6B4828->GetSizeViaTell_51D40B(includeFile);
                insertSize = includeSize + 26;
                /* Guard: a failed Realloc keeps the old entry (the original
                 * stored NULL in the slot and went on scanning the old
                 * buffer). */
                grown = (struct script_code_entry *)script_MemoryService_6B4820->Realloc_5505F7(
                    script_CodeEntries_6B491C[entryIdx],
                    script_CodeEntries_6B491C[entryIdx]->codeCapacity + includeSize + 26 +
                        (int)sizeof(struct script_code_entry),
                    CODE_C_633268, 1029);
                if (grown != 0)
                {
                    script_CodeEntries_6B491C[entryIdx] = grown;
                    code = script_CodeEntries_6B491C[entryIdx]->code;
                    memmove(&code[pathEnd + 1 + insertSize],
                            &code[pathEnd + 1],
                            (size_t)(script_CodeEntries_6B491C[entryIdx]->codeCapacity
                                     - (pathEnd + 1)));
                    memcpy(&code[pathEnd - 11 + insertSize], ENDIINC_63328C, 0xCu);
                    memmove(&code[directiveOff + 12], &code[directiveOff],
                            (size_t)(pathEnd - directiveOff + 1));
                    memcpy(&code[pathEnd + 13], asc_63329C, 2u);
                    memcpy(&code[directiveOff], INCLUDE_6332A0, 0xCu);
                    script_CodeEntries_6B491C[entryIdx]->codeCapacity += insertSize;
                    /* Guard: the grown buffer ends with 0 again; Realloc
                     * leaves the bytes after the moved code undefined. */
                    script_CodeEntries_6B491C[entryIdx]->code[script_CodeEntries_6B491C[entryIdx]->codeCapacity] = 0;
                    script_FileService_6B4828->Read_51D38D(
                        includeFile, &code[pathEnd + 15], includeSize);
                    for (i = 0; i < includeSize; ++i) {
                        if (!code[pathEnd + 15 + i]) {
                            code[pathEnd + 15 + i] = 32;
                        }
                    }
                    cursor = &code[pathEnd + 14];
                }
                else
                {
                    script_Share_6B4830->Printf_50C66C(
                        CODE_INCLUDE_NOT_ENOUGH_MEMORY_TO_INCLUDE_FILE_S_6332B0,
                        &code[pathStart]);
                    cursor = &code[pathEnd];
                }
                script_FileService_6B4828->Close_51D378(includeFile);
            } else {
                script_Share_6B4830->Printf_50C66C(
                    CODE_INCLUDE_CANNOT_OPEN_INCLUDE_FILE_S_6332E8,
                    &code[pathStart]);
                code[pathEnd] = savedChar;
            }
        }
    }
    return 0;
}

int __cdecl script_PrepareSource_50FBAA(int stringId)
{
    int lineEndOff;
    int directiveOff;
    int entryIdx;
    char *code;
    int nestDepth;
    int blockEndOff;
    char *cursor;
    char *scanPtr;

    entryIdx = stringId - 1;
    code = script_CodeEntries_6B491C[entryIdx]->code;
    for (cursor = code; *cursor; ++cursor)
    {
        if (*cursor == '#' && !strncmp(cursor, DEFINE_633318, 7u))
        {
            for (cursor += 7; *cursor && *cursor != '='; ++cursor)
            {
                ;
            }
            if (*cursor)
            {
                *cursor++ = ' ';
            }
            while (*cursor && *cursor != ';')
            {
                ++cursor;
            }
            if (*cursor)
            {
                *cursor = 10;
            }
        }
        if (*cursor == '/' && !strncmp(cursor, INCLUDE_633320, 0xCu))
        {
            directiveOff = (int)(cursor - code);
            for (scanPtr = cursor + 12; *scanPtr && *scanPtr != 13; ++scanPtr)
            {
                ;
            }
            lineEndOff = (int)(scanPtr - code);
            nestDepth = 1;
            while (nestDepth && *scanPtr)
            {
                if (*scanPtr == '/')
                {
                    if (!strncmp(scanPtr, INCLUDE_633330, 0xCu))
                    {
                        ++nestDepth;
                    }
                    else if (!strncmp(scanPtr, ENDIINC_633340, 0xAu))
                    {
                        --nestDepth;
                    }
                }
                ++scanPtr;
            }
            if (!nestDepth)
            {
                blockEndOff = (int)(scanPtr + 12 - code - 1);
                memmove(&code[directiveOff], &code[directiveOff + 12], (size_t)(lineEndOff - directiveOff - 12));
                memmove(&code[lineEndOff - 12], scanPtr + 11,
                        (size_t)(script_CodeEntries_6B491C[entryIdx]->codeCapacity - blockEndOff));
                script_CodeEntries_6B491C[entryIdx] =
                    (struct script_code_entry *)script_MemoryService_6B4820->Realloc_5505F7(
                        script_CodeEntries_6B491C[entryIdx],
                        script_CodeEntries_6B491C[entryIdx]->codeCapacity + (int)sizeof(struct script_code_entry) -
                            (blockEndOff - lineEndOff + 12),
                        CODE_C_63334C, 1138);
                if (script_CodeEntries_6B491C[entryIdx] != 0)
                {
                    script_CodeEntries_6B491C[entryIdx]->codeCapacity -= (blockEndOff - lineEndOff + 12);
                    /* Guard: the shrunk code ends with 0. */
                    script_CodeEntries_6B491C[entryIdx]->code[script_CodeEntries_6B491C[entryIdx]->codeCapacity] = 0;
                }
            }
            code = script_CodeEntries_6B491C[entryIdx]->code;
            cursor = &code[directiveOff];
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  LoadCode -- in-memory bytes -> code entry + finalize               */
/* ------------------------------------------------------------------ */

int __cdecl script_LoadCode_50F421(char *codeData,
                                    int parentScope,
                                    char *name,
                                    int codeSize,
                                    int flags)
{
    struct script_code_entry *v6;
    int stringId;

    stringId = script_AllocCodeEntry_50F4A3(codeSize, parentScope, name);
    if (stringId) {
        v6 = script_CodeEntries_6B491C[stringId - 1];
        memcpy(v6->code, codeData, (size_t)codeSize);
        v6->flags = flags;
        script_FinalizeCode_50F5D2(stringId);
    } else {
        script_Share_6B4830->Printf_50C66C(ERROR_ALLOCATING_CODE_BLOCK_6331A4);
    }
    return stringId;
}

/* ------------------------------------------------------------------ */
/*  LoadFromText -- XCODE / CODE / FCODE config-file format            */
/* ------------------------------------------------------------------ */

int __cdecl script_LoadFromText_50E0B5(void *file, int parentScope)
{
    char *xcodeNamePtr;
    char *codeNamePtr;
    char *fcodeNamePtr;
    char *fcodeWritePtr;
    int fcStartPos;
    char *codeWritePtr;
    struct script_code_entry *entry;
    char wordBuf[204];
    int lineIdx;
    char lineBuf[204];
    int lineCount;
    int    stringId;
    char argBuf[204];
    int xcodeSize;
    void *xcodeFile;

    stringId = 0;
    /* Guard: at the end of the file the line is empty, not left over. */
    lineBuf[0] = 0;
    wordBuf[0] = 0;
    script_FileService_6B4828->ReadLine_51D467(file, lineBuf, 200);
    sscanf(lineBuf, "%s", wordBuf);
    if (!strcmp(wordBuf, XCODE_632F94))
    {
        sscanf(lineBuf, "%s %s", wordBuf, argBuf);
        xcodeFile = (void *)script_FileService_6B4828->Open_51D360(argBuf, RB_632FA4);
        if (xcodeFile)
        {
            script_FileService_6B4828->Seek_51D3DA(xcodeFile, 0, 2);
            xcodeSize = script_FileService_6B4828->Tell_51D3C5(xcodeFile);
            script_FileService_6B4828->Seek_51D3DA(xcodeFile, 0, 0);
            xcodeNamePtr = script_GetToken_511798(lineBuf, 2);
            script_ExtractName_5116CC(wordBuf, xcodeNamePtr);
            stringId = script_AllocCodeEntry_50F4A3(xcodeSize, parentScope, wordBuf);
            if (stringId) {
                entry = script_CodeEntries_6B491C[stringId - 1];
                strcpy(entry->externalPath, argBuf);
                script_FileService_6B4828->Read_51D38D(xcodeFile, entry->code, xcodeSize);
            } else {
                script_Share_6B4830->Printf_50C66C(ERROR_ALLOCATING_CODE_BLOCK_632FA8);
            }
            script_FileService_6B4828->Close_51D378(xcodeFile);
        }
        else
        {
            script_Share_6B4830->Printf_50C66C(CODE_LOAD_CANNOT_OPEN_XCODE_FILE_S_632FC4, argBuf);
        }
    }
    else if (!strcmp(wordBuf, CODE_632FEC))
    {
        lineCount = 0;
        sscanf(lineBuf, "%s %d", wordBuf, &lineCount);
        codeNamePtr = script_GetToken_511798(lineBuf, 2);
        script_ExtractName_5116CC(wordBuf, codeNamePtr);
        /* Guard: a negative or very large line count loads no code. */
        if (lineCount < 0 || lineCount > SCRIPT_MAX_CODE_LINES)
        {
            script_Share_6B4830->Printf_50C66C(ERROR_ALLOCATING_CODE_BLOCK_632FFC);
            lineCount = 0;
        }
        if (lineCount)
        {
            stringId = script_AllocCodeEntry_50F4A3(200 * lineCount, parentScope, wordBuf);
            if (stringId) {
                codeWritePtr = script_CodeEntries_6B491C[stringId - 1]->code;
                for (lineIdx = 0; lineIdx < lineCount; ++lineIdx)
                {
                    script_FileService_6B4828->ReadLine_51D467(file, codeWritePtr, 200);
                    codeWritePtr += strlen(codeWritePtr);
                }
            } else {
                script_Share_6B4830->Printf_50C66C(ERROR_ALLOCATING_CODE_BLOCK_632FFC);
            }
        }
    }
    else if (!strcmp(wordBuf, FCODE_633018))
    {
        fcodeNamePtr = script_GetToken_511798(lineBuf, 1);
        script_ExtractName_5116CC(wordBuf, fcodeNamePtr);
        do {
            if (!script_FileService_6B4828->ReadLine_51D467(file, lineBuf, 200))
            {
                script_Share_6B4830->Printf_50C66C(
                    UNEXPECTED_END_OF_FILE_IN_FCODE_BLOCK_633020);
                return 0;
            }
            sscanf(lineBuf, "%s", argBuf);
        } while (strcmp(argBuf, FCSTART_63304C));
        fcStartPos = script_FileService_6B4828->Tell_51D3C5(file);
        lineCount = -1;
        do {
            if (!script_FileService_6B4828->ReadLine_51D467(file, lineBuf, 200))
            {
                script_Share_6B4830->Printf_50C66C(
                    UNEXPECTED_END_OF_FILE_IN_FCODE_BLOCK_633054);
                return 0;
            }
            sscanf(lineBuf, "%s", argBuf);
            ++lineCount;
        } while (strcmp(argBuf, FCEND_633080));
        if (lineCount > 0)
        {
            script_FileService_6B4828->Seek_51D3DA(file, fcStartPos, 0);
            stringId = script_AllocCodeEntry_50F4A3(200 * lineCount, parentScope, wordBuf);
            if (stringId) {
                fcodeWritePtr = script_CodeEntries_6B491C[stringId - 1]->code;
                for (lineIdx = 0; lineIdx < lineCount; ++lineIdx)
                {
                    script_FileService_6B4828->ReadLine_51D467(file, fcodeWritePtr, 200);
                    fcodeWritePtr += strlen(fcodeWritePtr);
                }
            } else {
                script_Share_6B4830->Printf_50C66C(ERROR_ALLOCATING_CODE_BLOCK_633088);
            }
            script_FileService_6B4828->ReadLine_51D467(file, lineBuf, 200);
        }
    }
    else
    {
        script_Share_6B4830->Printf_50C66C(UNKNOWN_CODE_TYPE_S_6330A4, wordBuf);
    }
    if (stringId) {
        script_FinalizeCode_50F5D2(stringId);
    }
    return stringId;
}

/* ------------------------------------------------------------------ */
/*  SaveToText -- inverse text serializer                              */
/* ------------------------------------------------------------------ */

int __cdecl script_SaveToText_50E643(void *file, int stringId, int indentLevel)
{
    char *v3;
    char *Line_5100CA;
    struct script_code_entry *v6;
    int   lineIndex;
    int   lineIndexa;
    int   lineIndexb;
    int   LineCount;
    char  Destination[80];

    v6 = script_CodeEntries_6B491C[stringId - 1];
    Destination[0] = 0;
    for (lineIndex = 0; lineIndex < indentLevel; ++lineIndex) {
        strcat(Destination, asc_6330BC);
    }

    if (stringId && v6 && !v6->externalPath[0]) {
        script_PrepareSource_50FBAA(stringId);
        LineCount = script_GetLineCount_510206(stringId);
        if (LineCount >= 5) {
            script_FileService_6B4828->Printf_51D50C(
                file, SFCODE_S_6330D4, Destination, v6->name);
            script_FileService_6B4828->Printf_51D50C(
                file, S_FCSTART_6330E0, Destination);
            for (lineIndexb = 0; lineIndexb < LineCount; ++lineIndexb) {
                Line_5100CA = script_GetLine_5100CA(stringId, lineIndexb);
                script_FileService_6B4828->Printf_51D50C(
                    file, S_633100, Line_5100CA);
            }
            script_FileService_6B4828->Printf_51D50C(
                file, S_FCEND_633104, Destination);
        } else {
            script_FileService_6B4828->Printf_51D50C(
                file, SCODE_D_S_6330C0, Destination, LineCount, v6->name);
            for (lineIndexa = 0; lineIndexa < LineCount; ++lineIndexa) {
                v3 = script_GetLine_5100CA(stringId, lineIndexa);
                script_FileService_6B4828->Printf_51D50C(
                    file, S_6330D0, v3);
            }
        }
        return script_FinalizeCode_50F5D2(stringId);
    } else if (stringId && v6->externalPath[0]) {
        return script_FileService_6B4828->Printf_51D50C(
            file, S_XCODE__S__S_633124, Destination, v6->externalPath, v6->name);
    } else {
        return script_FileService_6B4828->Printf_51D50C(
            file, SCODE_0_633134, Destination);
    }
}

/* ------------------------------------------------------------------ */
/*  Save -- binary serializer                                          */
/* ------------------------------------------------------------------ */

int __cdecl script_Save_50E82E(void *file)
{
    int codeCapacity;
    int v3;
    int i, j, k, m;
    int v8;
    int v9;
    int v10;

    v9 = script_FileService_6B4828->Tell_51D3C5(file);
    if (!script_FileService_6B4828->Write_51D3A9(file, CODEXXXXCHDR_633140, 12)) {
        return -108;
    }
    script_FileService_6B4828->PutChar_51D5AD(file, 0);
    script_FileService_6B4828->PutChar_51D5AD(file, 0);
    script_FileService_6B4828->PutChar_51D5AD(file, 0);
    script_FileService_6B4828->PutChar_51D5AD(file, 12u);
    v8 = 0;
    for (i = 0; i < script_StringCapacity_632D44; ++i) {
        if (script_CodeEntries_6B491C[i]) {
            ++v8;
        }
    }
    v10 = 0;
    for (j = 0; j < script_CodeBlockCount_632D48; ++j) {
        if (script_CodeBlocks_6B4920[j].stringId) {
            ++v10;
        }
    }
    script_FileService_6B4828->PutChar_51D5AD(file, 0);
    script_FileService_6B4828->PutChar_51D5AD(file, 0);
    script_FileService_6B4828->PutChar_51D5AD(file, 16u);
    script_FileService_6B4828->PutChar_51D5AD(file, 1u);
    script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((v8 >> 24) & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((v8 >> 16) & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((v8 >>  8) & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)( v8        & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((v10 >> 24) & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((v10 >> 16) & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((v10 >>  8) & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)( v10        & 0xFF));

    for (k = 0; k < script_StringCapacity_632D44; ++k) {
        if (script_CodeEntries_6B491C[k]) {
            struct script_code_entry *entry = script_CodeEntries_6B491C[k];
            if (entry->externalPath[0]) {
                codeCapacity = 0;
            } else {
                codeCapacity = entry->codeCapacity;
            }
            script_FileService_6B4828->Write_51D3A9(file, BLCK_633150, 4);
            script_FileService_6B4828->PutChar_51D5AD(file,
                (unsigned char)(((unsigned int)(codeCapacity + 272) >> 24) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file,
                (unsigned char)(((unsigned int)(codeCapacity + 272) >> 16) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file,
                (unsigned char)(((unsigned int)(codeCapacity + 272) >>  8) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file,
                (unsigned char)( (codeCapacity + 16)                       & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((k >> 24) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((k >> 16) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((k >>  8) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)( k        & 0xFF));
            script_FileService_6B4828->Write_51D3A9(file, entry,
                (unsigned int)codeCapacity + (unsigned int)sizeof(struct script_code_entry));
        }
    }
    for (m = 0; m < script_CodeBlockCount_632D48; ++m) {
        if (script_CodeBlocks_6B4920[m].stringId) {
            struct script_code_entry *entry = script_CodeEntries_6B491C[
                              script_CodeBlocks_6B4920[m].stringId - 1];
            uintptr_t basePtr = (uintptr_t)entry->code;
            script_FileService_6B4828->Write_51D3A9(file, THRD_633158, 4);
            script_FileService_6B4828->PutChar_51D5AD(file, 0);
            script_FileService_6B4828->PutChar_51D5AD(file, 0);
            script_FileService_6B4828->PutChar_51D5AD(file, 84u);
            script_FileService_6B4828->PutChar_51D5AD(file, 204u);
            script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((m >> 24) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((m >> 16) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)((m >>  8) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file, (unsigned char)( m        & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file,
                (unsigned char)((basePtr >> 24) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file,
                (unsigned char)((basePtr >> 16) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file,
                (unsigned char)((basePtr >>  8) & 0xFF));
            script_FileService_6B4828->PutChar_51D5AD(file,
                (unsigned char)( basePtr        & 0xFF));
            script_FileService_6B4828->Write_51D3A9(
                file, &script_CodeBlocks_6B4920[m], 21700);
        }
    }
    v3 = script_FileService_6B4828->Tell_51D3C5(file);
    script_FileService_6B4828->Seek_51D3DA(file, v9 + 4, 0);
    script_FileService_6B4828->PutChar_51D5AD(file,
        (unsigned char)(((unsigned int)(v3 - v9 - 8) >> 24) & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file,
        (unsigned char)(((unsigned int)(v3 - v9 - 8) >> 16) & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file,
        (unsigned char)(((unsigned int)(v3 - v9 - 8) >>  8) & 0xFF));
    script_FileService_6B4828->PutChar_51D5AD(file,
        (unsigned char)( (unsigned int)(v3 - v9 - 8)        & 0xFF));
    script_FileService_6B4828->Seek_51D3DA(file, v3, 0);
    return 0;
}
