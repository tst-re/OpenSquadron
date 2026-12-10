/**
 * @file database.c
 * @brief Port of the @c database_* module (CSV reader + .csi index +
 *        offline index / sort / filter tools).
 *
 * A database is a CSV text file. A record is a line, a field a
 * comma-separated token; a double quote toggles a quoted section in which
 * commas and line breaks are ordinary characters. The module keeps a
 * line-offset index per open file (loaded from a .csi sidecar or grown
 * while scanning) and a three-slot cache of closed handles.
 *
 * - Init / Shutdown / CloseAll -- cache setup and teardown.
 * - Open / Close -- cache hit or allocation + .csi sidecar; Close caches
 *   the handle or frees it.
 * - RecordTell / SeekLine / RecordCount / GetRemainingLineLen -- record
 *   navigation (the index grows while seeking forward).
 * - ReadLine / FieldCount / ReadField / GetFieldLength -- non-consuming
 *   reads at the current file position; each restores the file position.
 * - WriteRecord / IndexCreate / SortDatabase / FilterDatabase -- offline
 *   tools (script builtins): write a .csi sidecar, a sorted copy or a
 *   filtered copy, with a progress bar.
 *
 * Cross-namespace edges resolved at link time:
 *   - @c lec_LogMessage_550950          (lecshare)
 *   - @c str_StriCmp_505849             (str)
 *   - @c swe_UpdateDatabasePath_5085A3  (game; circular swe <-> database)
 *   - @c insane_* services              (insane)
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Database.c.
 */

#include <ctype.h>      /* toupper */
#include <stdint.h>     /* intptr_t */
#include <stdio.h>      /* sprintf, sscanf */
#include <string.h>     /* strcpy, strcat, strlen, memmove, _strcmpi */

#include "database/database.h"
#include "gui/gui.h" /* struct gui_file_filter */

#include "insane/services.h"
#include "insane/stdfile.h"

/* ------------------------------------------------------------------ */
/*  Cross-namespace symbols (resolved at link time).                   */
/* ------------------------------------------------------------------ */

#include "str/str.h"   /* str_StriCmp_505849 */

/* lec_LogMessage -- lecshare.lib. */
extern int lec_LogMessage_550950(const char *fmt, ...);

/* Source / destination chooser of the Tools menu (circular edge
 * swe <-> database). Returns -1 when the file dialog is cancelled, 0
 * otherwise; a3 / a4 receive the chosen record / field. */
extern int swe_UpdateDatabasePath_5085A3(char *basePath, char *fileName, int *a3, int *a4);

/* ------------------------------------------------------------------ */
/*  Module-owned globals.                                              */
/* ------------------------------------------------------------------ */

struct database_handle *database_Handles_6A6AC8[3];
int                     database_CacheEnabled_6A6AD4;
int                     database_BypassCount_6A6AD8;
char                    database_IndexDirPath_6A6AE0[200];
char                    database_IndexFileName_6A6BA8[64];
char                    database_SortCandidate_6A6BE8[10000];
char                    database_CompareValue_6A92F8[10000];
char                    database_FieldBuffer_6ABA08[10000];
char                    database_SrcDirPath_6AE118[200];
char                    database_SrcFileName_6AE1E0[64];
char                    database_DstDirPath_6AE220[200];
char                    database_DstFileName_6AE2E8[64];
char                    database_DstFullPath_6AE328[264];
char                    database_FilterInitialText_6AE430[8];

/* String-literal globals consumed by the bodies below. The binary
 * stores these as writable .data char[]. */
char DATABASE_C_619930[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_61995C[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619988[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_6199B4[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_6199E8[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619A34[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619A64[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619A90[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619ABC[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619AE8[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619B14[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619B40[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619B6C[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619B98[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char DATABASE_C_619BF0[]           = "D:\\Scoundrel\\Code\\Fett\\source\\Database.c";
char RB_619A14[]                   = "rb";
char RB_619A20[]                   = "rb";
char RB_619C4C[]                   = "rb";
char WB_619CCC[]                   = "wb";
char WB_619D34[]                   = "wb";
char WT_619C58[]                   = "wt";
char CSI_EXTENSION_619A18[]        = ".csi";
char CSI_EXTENSION_619C50[]        = ".csi";
char LD_619A60[]                   = "%ld";
char LD_619C98[]                   = "%ld\n";
char D_LD_D_D_619C5C[]             = "%d %ld %d %d\n";
char PROCESSING_RECORDS_619C74[]   = "Processing Records";
char PROCESSING_RECORDS_619CD8[]   = "Processing Records";
char PROCESSING_RECORDS_619D40[]   = "Processing Records";
char CANCEL_619C6C[]               = "Cancel";
char CANCEL_619CD0[]               = "Cancel";
char CANCEL_619D38[]               = "Cancel";
char RECORD_D_D_619C88[]           = "Record %d/%d";
char RECORD_D_D_619CEC[]           = "Record %d/%d";
char RECORD_D_D_D_WRITTEN_619D54[] = "Record %d/%d, %d written";
char database_CommaStr_619CA8[4]   = ",";
char F02_CREATE_DATABASE_619CAC[]  = "^f02Create Database...";
char F02_CREATE_DATABASE_619CFC[]  = "^f02Create Database...";
char F02_CHECK_AGAINST_619D14[]    = "^f02Check Against...";
char CSV_EXTENSION_62D2BC[]        = "*.csv";
char ANY_EXTENSION_62D2C4[]        = "*.*";

/* File dialog filter of the Tools menu: "*.csv", "*.*". */
struct gui_file_filter database_CsvFileFilter_62CA70 = {
    0, 2, { CSV_EXTENSION_62D2BC, ANY_EXTENSION_62D2C4 }
};

/* ------------------------------------------------------------------ */
/*  Init / Shutdown / CloseAll -- handle cache lifecycle.              */
/* ------------------------------------------------------------------ */

int __cdecl database_Init_503F00(void) {
    int i;

    for (i = 0; i < 3; ++i)
        database_Handles_6A6AC8[i] = 0;
    database_CacheEnabled_6A6AD4 = 1;
    database_BypassCount_6A6AD8  = 0;
    return 0;
}

void __cdecl database_Shutdown_503F46(void) {
    int i;

    for (i = 0; i < 3; ++i) {
        if (database_Handles_6A6AC8[i]) {
            if (database_Handles_6A6AC8[i]->fileHandle)
                insane_File_708644->Close_51D378(database_Handles_6A6AC8[i]->fileHandle);
            if (database_Handles_6A6AC8[i]->data) {
                insane_Memory_708658->Free_550477(database_Handles_6A6AC8[i]->data,
                                                  DATABASE_C_619930, 58);
                database_Handles_6A6AC8[i]->data = 0;
            }
            if (database_Handles_6A6AC8[i])
                insane_Memory_708658->Free_550477(database_Handles_6A6AC8[i],
                                                  DATABASE_C_61995C, 59);
            database_Handles_6A6AC8[i] = 0;
        }
    }
    database_CacheEnabled_6A6AD4 = 0;
}

void __cdecl database_CloseAll_50404F(void) {
    int i;

    for (i = 0; i < 3; ++i) {
        if (database_Handles_6A6AC8[i]) {
            if (database_Handles_6A6AC8[i]->fileHandle)
                insane_File_708644->Close_51D378(database_Handles_6A6AC8[i]->fileHandle);
            if (database_Handles_6A6AC8[i]->data) {
                insane_Memory_708658->Free_550477(database_Handles_6A6AC8[i]->data,
                                                  DATABASE_C_619988, 77);
                database_Handles_6A6AC8[i]->data = 0;
            }
            if (database_Handles_6A6AC8[i])
                insane_Memory_708658->Free_550477(database_Handles_6A6AC8[i],
                                                  DATABASE_C_6199B4, 78);
            database_Handles_6A6AC8[i] = 0;
        }
    }
    database_BypassCount_6A6AD8 = 5;
}

/* ------------------------------------------------------------------ */
/*  Open / Close -- cache hit or allocation + .csi sidecar.            */
/* ------------------------------------------------------------------ */

struct database_handle *__cdecl database_Open_504158(const char *basePath, const char *fileName) {
    void                   *v3;
    int                     v4;
    void                   *v5;
    void                   *v6;
    char                    csiLine[84];
    int                     recordIdx;
    int                     csiVersion;
    int                     csiFieldCount;
    int                     csiSourceSize;
    int                     csiRecordCount;
    void                   *csiFile;
    char                    pathBuffer[268];
    int                     slot;
    struct database_handle *handle;

    sprintf(pathBuffer, "%s%s", basePath, fileName);
    for (slot = 0; slot < 3; ++slot) {
        if (database_Handles_6A6AC8[slot]
         && !_strcmpi(database_Handles_6A6AC8[slot]->filename, pathBuffer)) {
            handle = database_Handles_6A6AC8[slot];
            database_Handles_6A6AC8[slot] = 0;
            handle->currentPos = 0;
            insane_File_708644->Seek_51D3DA(handle->fileHandle, 0, 0);
            return handle;
        }
    }
    handle = (struct database_handle *)
             insane_Memory_708658->Alloc_55032D(292, DATABASE_C_6199E8, 114);
    if (handle == 0) {
        return 0;
    }
    strcpy(handle->filename, pathBuffer);
    /* The handle is passed as the path: filename is its first field. */
    v3 = (void *)insane_File_708644->Open_51D360((char *)handle, RB_619A14);
    handle->fileHandle = v3;
    if (!handle->fileHandle) {
        if (handle) {
            insane_Memory_708658->Free_550477(handle, DATABASE_C_619A90, 186);
        }
        return 0;
    }
    handle->currentPos = 0;
    handle->prevIndex  = -1;
    handle->data       = 0;
    /* Sidecar path: the last 4 characters become ".csi" (pathBuffer reused). */
    if (strlen(pathBuffer) <= 4
     || (pathBuffer[strlen(pathBuffer) - 4] = 0,
         strcat(pathBuffer, CSI_EXTENSION_619A18),
         (csiFile = (void *)insane_File_708644->Open_51D360(pathBuffer, RB_619A20)) == 0)) {
        goto fallbackIndex;
    }
    insane_File_708644->ReadLine_51D467(csiFile, csiLine, 80);
    sscanf(csiLine, "%ld %ld %ld %ld",
           &csiVersion, &csiSourceSize, &csiRecordCount, &csiFieldCount);
    v4 = insane_File_708644->GetSizeViaTell_51D40B(handle->fileHandle);
    if (csiSourceSize != v4
     || (v5 = insane_Memory_708658->Alloc_55032D(4 * csiRecordCount, DATABASE_C_619A34, 150),
         handle->data = v5,
         handle->data == 0)) {
        insane_File_708644->Close_51D378(csiFile);
        goto fallbackIndex;
    }
    handle->prevIndex     = csiRecordCount;
    handle->indexCapacity = csiRecordCount;
    handle->indexCount    = csiRecordCount;
    for (recordIdx = 0; recordIdx < csiRecordCount; ++recordIdx) {
        insane_File_708644->ReadLine_51D467(csiFile, csiLine, 80);
        sscanf(csiLine, LD_619A60, ((int *)handle->data) + recordIdx);
    }
    insane_File_708644->Close_51D378(csiFile);
    return handle;

fallbackIndex:
    v6 = insane_Memory_708658->Alloc_55032D(400, DATABASE_C_619A64, 174);
    handle->data = v6;
    if (handle->data != 0) {
        handle->indexCapacity = 100;
        *(int *)handle->data  = 0;
        handle->indexCount    = 1;
        return handle;
    }
    insane_File_708644->Close_51D378(handle->fileHandle);
    if (handle) {
        insane_Memory_708658->Free_550477(handle, DATABASE_C_619A90, 186);
    }
    return 0;
}

void __cdecl database_Close_504529(struct database_handle *handle) {
    int i;

    if (!database_CacheEnabled_6A6AD4 || database_BypassCount_6A6AD8) {
        if (handle) {
            if (handle->fileHandle) {
                insane_File_708644->Close_51D378(handle->fileHandle);
            }
            if (handle->data) {
                insane_Memory_708658->Free_550477(handle->data, DATABASE_C_619B14, 213);
                handle->data = 0;
            }
            insane_Memory_708658->Free_550477(handle, DATABASE_C_619B40, 214);
        }
    } else {
        if (database_Handles_6A6AC8[0]) {
            if (database_Handles_6A6AC8[0]->fileHandle) {
                insane_File_708644->Close_51D378(database_Handles_6A6AC8[0]->fileHandle);
            }
            if (database_Handles_6A6AC8[0]->data) {
                insane_Memory_708658->Free_550477(database_Handles_6A6AC8[0]->data,
                                                  DATABASE_C_619ABC, 204);
                database_Handles_6A6AC8[0]->data = 0;
            }
            if (database_Handles_6A6AC8[0]) {
                insane_Memory_708658->Free_550477(database_Handles_6A6AC8[0],
                                                  DATABASE_C_619AE8, 205);
            }
            database_Handles_6A6AC8[0] = 0;
        }
        for (i = 0; i < 2; ++i) {
            database_Handles_6A6AC8[i] = database_Handles_6A6AC8[i + 1];
        }
        database_Handles_6A6AC8[2] = handle;
    }
    if (database_BypassCount_6A6AD8) {
        --database_BypassCount_6A6AD8;
    }
}

/* ------------------------------------------------------------------ */
/*  RecordTell / SeekLine / RecordCount / GetRemainingLineLen.         */
/* ------------------------------------------------------------------ */

int __cdecl database_RecordTell_5046E9(struct database_handle *handle) {
    return handle->currentPos;
}

int __cdecl database_SeekLine_504700(struct database_handle *dbHandle, int offset, int whence) {
    int filePos;
    int inQuotes;
    int prevChar;
    int prevCharRev;
    int curChar;
    int linesLeft;

    inQuotes = 0;
    curChar  = 0;
    if (whence) {
        if (whence == 2) {
            offset = offset + database_RecordCount_504B3F(dbHandle) - dbHandle->currentPos;
        }
    } else {
        offset -= dbHandle->currentPos;
    }
    if (offset + dbHandle->currentPos >= dbHandle->indexCount) {
        insane_File_708644->Seek_51D3DA(dbHandle->fileHandle,
                                        ((int *)dbHandle->data)[dbHandle->indexCount - 1], 0);
        linesLeft = offset - (dbHandle->indexCount - 1 - dbHandle->currentPos);
        dbHandle->currentPos = dbHandle->indexCount - 1;
        if (linesLeft <= 0) {
            if (linesLeft < 0) {
                lec_LogMessage_550950("%s line %d: Unexpected reverse seek.",
                                      DATABASE_C_619BF0, 327);
                filePos = insane_File_708644->Tell_51D3C5(dbHandle->fileHandle);
                while (linesLeft <= 0 && filePos > 0) {
                    prevCharRev = curChar;
                    insane_File_708644->Seek_51D3DA(dbHandle->fileHandle, -1, 1);
                    curChar = insane_File_708644->GetChar_51D56D(dbHandle->fileHandle);
                    insane_File_708644->Seek_51D3DA(dbHandle->fileHandle, -1, 1);
                    if (!--filePos
                     || (prevCharRev != 10 && prevCharRev != 13
                         && (curChar == 10 || curChar == 13) && !inQuotes)) {
                        ++linesLeft;
                        --dbHandle->currentPos;
                    }
                    if (curChar == 34) {
                        inQuotes = !inQuotes;
                    }
                }
                if (filePos > 0) {
                    insane_File_708644->GetChar_51D56D(dbHandle->fileHandle);
                }
            }
        } else {
            while (linesLeft > 0 && curChar != -1) {
                prevChar = curChar;
                curChar  = insane_File_708644->GetChar_51D56D(dbHandle->fileHandle);
                if ((prevChar == 10 || prevChar == 13) && curChar != 10 && curChar != 13
                 && !inQuotes) {
                    --linesLeft;
                    if (++dbHandle->currentPos >= dbHandle->indexCapacity) {
                        dbHandle->data = insane_Memory_708658->Realloc_5505F7(
                                             dbHandle->data,
                                             4 * dbHandle->currentPos + 400,
                                             DATABASE_C_619B6C, 287);
                        if (dbHandle->data != 0) {
                            dbHandle->indexCapacity = dbHandle->currentPos + 100;
                        }
                    }
                    if (dbHandle->currentPos < dbHandle->indexCapacity) {
                        if (dbHandle->indexCount != dbHandle->currentPos) {
                            lec_LogMessage_550950("%s line %d: Unexpected quickseek location.",
                                                  DATABASE_C_619B98, 300);
                        }
                        ((int *)dbHandle->data)[dbHandle->currentPos] =
                            insane_File_708644->Tell_51D3C5(dbHandle->fileHandle) - 1;
                        dbHandle->indexCount = dbHandle->currentPos + 1;
                    }
                }
                if (curChar == 34) {
                    inQuotes = !inQuotes;
                }
                if (curChar == -1 && dbHandle->prevIndex < 0) {
                    dbHandle->prevIndex = dbHandle->currentPos;
                }
                if (!linesLeft) {
                    --dbHandle->currentPos;
                    insane_File_708644->Seek_51D3DA(dbHandle->fileHandle, -1, 1);
                }
            }
        }
        return dbHandle->currentPos;
    } else {
        dbHandle->currentPos += offset;
        insane_File_708644->Seek_51D3DA(dbHandle->fileHandle,
                                        ((int *)dbHandle->data)[dbHandle->currentPos], 0);
        return dbHandle->currentPos;
    }
}

int __cdecl database_RecordCount_504B3F(struct database_handle *handle) {
    int filePos;
    int savedPos;

    if (handle->prevIndex < 0) {
        filePos  = insane_File_708644->Tell_51D3C5(handle->fileHandle);
        savedPos = handle->currentPos;
        handle->prevIndex = database_SeekLine_504700(handle, 10000, 1);
        insane_File_708644->Seek_51D3DA(handle->fileHandle, filePos, 0);
        handle->currentPos = savedPos;
    }
    return handle->prevIndex;
}

int __cdecl database_GetRemainingLineLen_504BCC(struct database_handle *handle) {
    int filePos;
    int savedPos;
    int lineLen;

    filePos  = insane_File_708644->Tell_51D3C5(handle->fileHandle);
    savedPos = handle->currentPos;
    database_SeekLine_504700(handle, 1, 1);
    lineLen  = insane_File_708644->Tell_51D3C5(handle->fileHandle) - filePos;
    insane_File_708644->Seek_51D3DA(handle->fileHandle, filePos, 0);
    handle->currentPos = savedPos;
    return lineLen;
}

/* ------------------------------------------------------------------ */
/*  ReadLine / FieldCount / ReadField / GetFieldLength.                */
/* ------------------------------------------------------------------ */

int __cdecl database_ReadLine_504C56(struct database_handle *handle, char *buffer, int maxLen) {
    int filePos;
    int lineLen;

    lineLen = database_GetRemainingLineLen_504BCC(handle) + 1;
    if (lineLen < maxLen) {
        maxLen = lineLen;
    }
    filePos = insane_File_708644->Tell_51D3C5(handle->fileHandle);
    insane_File_708644->Read_51D38D(handle->fileHandle, buffer, maxLen - 1);
    buffer[maxLen] = 0;
    insane_File_708644->Seek_51D3DA(handle->fileHandle, filePos, 0);
    return 0;
}

int __cdecl database_FieldCount_504CE6(struct database_handle *handle) {
    int filePos;
    int inQuotes;
    int fieldCount;
    int curChar;

    fieldCount = 1;
    inQuotes   = 0;
    filePos    = insane_File_708644->Tell_51D3C5(handle->fileHandle);
    do {
        curChar = insane_File_708644->GetChar_51D56D(handle->fileHandle);
        if (curChar == 34) {
            inQuotes = !inQuotes;
        }
        if (curChar == 44 && !inQuotes) {
            ++fieldCount;
        }
    } while (curChar != -1 && (inQuotes || (curChar != 10 && curChar != 13)));
    insane_File_708644->Seek_51D3DA(handle->fileHandle, filePos, 0);
    return fieldCount;
}

int __cdecl database_ReadField_504D91(struct database_handle *dbHandle,
                                      char *outBuffer, int bufSize, int fieldIndex) {
    int filePos;
    int inQuotes;
    int prevChar;
    int curChar;

    curChar  = 0;
    inQuotes = 0;
    filePos  = insane_File_708644->Tell_51D3C5(dbHandle->fileHandle);
    do {
        prevChar = curChar;
        curChar  = insane_File_708644->GetChar_51D56D(dbHandle->fileHandle);
        if ((curChar == '\n' || curChar == '\r') && !inQuotes) {
            break;
        }
        if (curChar != ',' || inQuotes) {
            if (curChar == '"') {
                inQuotes = !inQuotes;
            }
        } else {
            --fieldIndex;
        }
        if (!fieldIndex && (inQuotes || curChar != ',')
         && (curChar != '"' || (inQuotes && prevChar == '"'))) {
            if (bufSize <= 1) {
                break;
            }
            *outBuffer++ = (char)curChar;
            --bufSize;
        }
    } while (curChar != -1 && fieldIndex >= 0);
    *outBuffer = 0;
    insane_File_708644->Seek_51D3DA(dbHandle->fileHandle, filePos, 0);
    return 0;
}

int __cdecl database_GetFieldLength_504EAF(struct database_handle *dbHandle, int fieldIndex) {
    int filePos;
    int inQuotes;
    int prevChar;
    int curChar;
    int charCount;

    curChar   = 0;
    inQuotes  = 0;
    charCount = 0;
    filePos   = insane_File_708644->Tell_51D3C5(dbHandle->fileHandle);
    do {
        prevChar = curChar;
        curChar  = insane_File_708644->GetChar_51D56D(dbHandle->fileHandle);
        if ((curChar == 10 || curChar == 13) && !inQuotes) {
            break;
        }
        if (curChar != 44 || inQuotes) {
            if (curChar == 34) {
                inQuotes = !inQuotes;
            }
        } else {
            --fieldIndex;
        }
        if (!fieldIndex && (inQuotes || curChar != 44) && (curChar != 34 || prevChar == 34)) {
            ++charCount;
        }
    } while (curChar != -1 && fieldIndex >= 0);
    insane_File_708644->Seek_51D3DA(dbHandle->fileHandle, filePos, 0);
    return charCount + 1;
}

/* ------------------------------------------------------------------ */
/*  WriteRecord / IndexCreate / SortDatabase / FilterDatabase.         */
/* ------------------------------------------------------------------ */

int __cdecl database_WriteRecord_5055C0(void *outFile, struct database_handle *handle,
                                        int recordIndex, int fieldCount) {
    size_t v5;
    int    charIdx;
    int    fieldIndex;

    database_SeekLine_504700(handle, recordIndex, 0);
    for (fieldIndex = 0; fieldIndex < fieldCount; ++fieldIndex) {
        database_ReadField_504D91(handle, database_FieldBuffer_6ABA08, 9999, fieldIndex);
        for (charIdx = 0; database_FieldBuffer_6ABA08[charIdx]; ++charIdx) {
            if (database_FieldBuffer_6ABA08[charIdx] == '"') {
                memmove(&database_FieldBuffer_6ABA08[charIdx + 1],
                        &database_FieldBuffer_6ABA08[charIdx], 9999 - charIdx);
                ++charIdx;
            }
        }
        if (database_FieldBuffer_6ABA08[0]) {
            insane_File_708644->PutChar_51D5AD(outFile, 34);
            v5 = strlen(database_FieldBuffer_6ABA08);
            insane_File_708644->Write_51D3A9(outFile, database_FieldBuffer_6ABA08, (int)v5);
            insane_File_708644->PutChar_51D5AD(outFile, 34);
            insane_File_708644->PutChar_51D5AD(outFile, 44);
        } else {
            insane_File_708644->Printf_51D50C(outFile, database_CommaStr_619CA8);
        }
    }
    insane_File_708644->PutChar_51D5AD(outFile, 13);
    return insane_File_708644->PutChar_51D5AD(outFile, 10);
}

void __cdecl database_IndexCreate_504FA7(char *basePath, char *fileName) {
    void                   *file;
    char                    pathBuffer[200];
    struct gui_window     **progressBar;
    int                     recordIdx;
    int                     recordCount;
    int                     fieldCount;
    int                     sourceSize;
    struct database_handle *handle;

    if ((basePath && fileName)
     || swe_UpdateDatabasePath_5085A3(database_IndexDirPath_6A6AE0,
                                      database_IndexFileName_6A6BA8, 0, 0) == 0) {
        if (!basePath || !fileName) {
            basePath = database_IndexDirPath_6A6AE0;
            fileName = database_IndexFileName_6A6BA8;
        }
        sprintf(pathBuffer, "%s%s", basePath, fileName);
        file = (void *)insane_File_708644->Open_51D360(pathBuffer, RB_619C4C);
        if (file) {
            sourceSize = insane_File_708644->GetSizeViaTell_51D40B(file);
            insane_File_708644->Close_51D378(file);
            if (strlen(pathBuffer) > 4) {
                pathBuffer[strlen(pathBuffer) - 4] = 0;
                strcat(pathBuffer, CSI_EXTENSION_619C50);
                insane_Directory_708604->Delete_520C76(pathBuffer);
                handle = database_Open_504158(basePath, fileName);
                if (handle) {
                    recordCount = database_RecordCount_504B3F(handle);
                    fieldCount  = database_FieldCount_504CE6(handle);
                    file = (void *)insane_File_708644->Open_51D360(pathBuffer, WT_619C58);
                    if (file) {
                        insane_File_708644->Printf_51D50C(file, D_LD_D_D_619C5C, 100,
                                                          sourceSize, recordCount, fieldCount);
                        progressBar = insane_Gui_708640->CreateProgressBar_557020(
                                0, PROCESSING_RECORDS_619C74, CANCEL_619C6C, 99);
                        for (recordIdx = 0; recordIdx < recordCount; ++recordIdx) {
                            if (progressBar) {
                                insane_Gui_708640->UpdateProgressBar_557263(
                                    progressBar, recordIdx, recordCount,
                                    RECORD_D_D_619C88, recordIdx, recordCount);
                            }
                            database_SeekLine_504700(handle, recordIdx, 0);
                            insane_File_708644->Printf_51D50C(file, LD_619C98,
                                ((int *)handle->data)[recordIdx]);
                        }
                        if (progressBar) {
                            insane_Gui_708640->DestroyProgressBar_5575D6(progressBar);
                        }
                        insane_File_708644->Close_51D378(file);
                    }
                    database_Close_504529(handle);
                }
            }
        }
    }
}

void __cdecl database_SortDatabase_5059BB(char *srcBasePath, char *srcFileName,
                                          const char *dstBasePath,
                                          const char *dstFileName,
                                          int fieldIndex) {
    void                   *outFile;
    struct gui_window     **progressBar;
    int                     recordIdx;
    int                     passIdx;
    int                     recordCount;
    int                     fieldCount;
    int                     lastIdx;
    int                     cmp;
    int                     candidateIdx;
    struct database_handle *handle;

    if (((srcBasePath && srcFileName)
       || swe_UpdateDatabasePath_5085A3(database_SrcDirPath_6AE118,
                                        database_SrcFileName_6AE1E0, 0, &fieldIndex) == 0)
     && ((dstBasePath && dstFileName)
       || insane_Gui_708640->FileDialog_55AF00(
              0, F02_CREATE_DATABASE_619CAC,
              database_DstDirPath_6AE220, database_DstFileName_6AE2E8,
              &database_CsvFileFilter_62CA70,
              database_DstDirPath_6AE220, database_DstFileName_6AE2E8) == 0)) {
        if (!srcBasePath) srcBasePath = database_SrcDirPath_6AE118;
        if (!srcFileName) srcFileName = database_SrcFileName_6AE1E0;
        if (!dstBasePath) dstBasePath = database_DstDirPath_6AE220;
        if (!dstFileName) dstFileName = database_DstFileName_6AE2E8;
        handle = database_Open_504158(srcBasePath, srcFileName);
        if (handle) {
            recordCount = database_RecordCount_504B3F(handle);
            fieldCount  = database_FieldCount_504CE6(handle);
            sprintf(database_DstFullPath_6AE328, "%s%s", dstBasePath, dstFileName);
            outFile = (void *)insane_File_708644->Open_51D360(database_DstFullPath_6AE328,
                                                              WB_619CCC);
            if (outFile) {
                progressBar = insane_Gui_708640->CreateProgressBar_557020(
                                0, PROCESSING_RECORDS_619CD8, CANCEL_619CD0, 99);
                database_CompareValue_6A92F8[0] = 0;
                lastIdx = -1;
                for (passIdx = 0; passIdx < recordCount; ++passIdx) {
                    if (progressBar) {
                        insane_Gui_708640->UpdateProgressBar_557263(
                            progressBar, passIdx, recordCount,
                            RECORD_D_D_619CEC, passIdx, recordCount);
                    }
                    database_SortCandidate_6A6BE8[0] = 0;
                    candidateIdx = -1;
                    for (recordIdx = 0; recordIdx < recordCount; ++recordIdx) {
                        database_SeekLine_504700(handle, recordIdx, 0);
                        database_ReadField_504D91(handle, database_FieldBuffer_6ABA08,
                                                  9999, fieldIndex);
                        cmp = str_StriCmp_505849(database_FieldBuffer_6ABA08,
                                                 database_CompareValue_6A92F8);
                        if ((cmp > 0 || (!cmp && recordIdx > lastIdx))
                         && (str_StriCmp_505849(database_FieldBuffer_6ABA08,
                                                database_SortCandidate_6A6BE8) < 0
                             || candidateIdx < 0)) {
                            strcpy(database_SortCandidate_6A6BE8, database_FieldBuffer_6ABA08);
                            candidateIdx = recordIdx;
                        }
                    }
                    database_WriteRecord_5055C0(outFile, handle, candidateIdx, fieldCount);
                    strcpy(database_CompareValue_6A92F8, database_SortCandidate_6A6BE8);
                    lastIdx = candidateIdx;
                }
                if (progressBar) {
                    insane_Gui_708640->DestroyProgressBar_5575D6(progressBar);
                }
                insane_File_708644->Close_51D378(outFile);
            }
            database_Close_504529(handle);
        }
    }
}

void __cdecl database_FilterDatabase_505C7E(char *srcBasePath, char *srcFileName,
                                            const char *dstBasePath,
                                            const char *dstFileName,
                                            int fieldIndex,
                                            char *filterValue,
                                            int compareMode) {
    int                     v7;
    void                   *outFile;
    struct gui_window     **progressBar;
    int                     written;
    int                     recordIdx;
    int                     recordCount;
    int                     fieldCount;
    int                     matches;
    struct database_handle *handle;

    if (((srcBasePath && srcFileName)
       || swe_UpdateDatabasePath_5085A3(database_SrcDirPath_6AE118,
                                        database_SrcFileName_6AE1E0, 0, &fieldIndex) == 0)
     && ((dstBasePath && dstFileName)
       || insane_Gui_708640->FileDialog_55AF00(
              0, F02_CREATE_DATABASE_619CFC,
              database_DstDirPath_6AE220, database_DstFileName_6AE2E8,
              &database_CsvFileFilter_62CA70,
              database_DstDirPath_6AE220, database_DstFileName_6AE2E8) == 0)) {
        if (!srcBasePath) srcBasePath = database_SrcDirPath_6AE118;
        if (!srcFileName) srcFileName = database_SrcFileName_6AE1E0;
        if (!dstBasePath) dstBasePath = database_DstDirPath_6AE220;
        if (!dstFileName) dstFileName = database_DstFileName_6AE2E8;
        if (filterValue
         || insane_Gui_708640->TextInputDialog_559350(
                0, F02_CHECK_AGAINST_619D14, 1999,
                database_CompareValue_6A92F8,
                database_FilterInitialText_6AE430) == 0) {
            if (filterValue) {
                strcpy(database_CompareValue_6A92F8, filterValue);
            }
            handle = database_Open_504158(srcBasePath, srcFileName);
            if (handle) {
                recordCount = database_RecordCount_504B3F(handle);
                fieldCount  = database_FieldCount_504CE6(handle);
                sprintf(database_DstFullPath_6AE328, "%s%s", dstBasePath, dstFileName);
                outFile = (void *)insane_File_708644->Open_51D360(database_DstFullPath_6AE328,
                                                                  WB_619D34);
                if (outFile) {
                    progressBar = insane_Gui_708640->CreateProgressBar_557020(
                                0, PROCESSING_RECORDS_619D40, CANCEL_619D38, 99);
                    recordIdx = 0;
                    written   = 0;
                    while (recordIdx < recordCount) {
                        if (progressBar) {
                            insane_Gui_708640->UpdateProgressBar_557263(
                                progressBar, recordIdx, recordCount,
                                RECORD_D_D_D_WRITTEN_619D54,
                                recordIdx, recordCount, written);
                        }
                        database_SeekLine_504700(handle, recordIdx, 0);
                        database_ReadField_504D91(handle, database_FieldBuffer_6ABA08,
                                                  9999, fieldIndex);
                        matches = str_StriCmp_505849(database_FieldBuffer_6ABA08,
                                                     database_CompareValue_6A92F8);
                        switch (compareMode) {
                            case 0:  matches = (matches == 0);                                  break;
                            case 1:  matches = (matches != 0);                                  break;
                            case 2:  matches = (matches  < 0);                                  break;
                            case 3:  matches = (matches  > 0);                                  break;
                            case 4:
                                v7      = toupper((unsigned char)database_FieldBuffer_6ABA08[0]);
                                matches = (v7 == toupper((unsigned char)database_CompareValue_6A92F8[0]));
                                break;
                            default: break;
                        }
                        if (matches) {
                            ++written;
                            database_WriteRecord_5055C0(outFile, handle, recordIdx, fieldCount);
                        }
                        ++recordIdx;
                    }
                    if (progressBar) {
                        insane_Gui_708640->DestroyProgressBar_5575D6(progressBar);
                    }
                    insane_File_708644->Close_51D378(outFile);
                }
                database_Close_504529(handle);
            }
        }
    }
}
