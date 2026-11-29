#pragma once

/**
 * @file database.h
 * @brief Public interface for the @c database module -- a CSV
 *        (@c .csv) record-file reader with an in-memory line-offset
 *        index and an optional @c .csi sidecar.
 *
 * The database module wraps a CSV file with an in-memory line-offset
 * index and exposes record-/field-level random access plus the
 * editor-side offline tools (index create / sort / filter).
 *
 * Extracted from game.lib in the SCROLL-driver prerequisite refactor:
 * the module now lives BELOW the SCROBJECT type-driver layer so both
 * game.lib (above) and the SCROLL driver (sscr.lib) can consume it.
 *
 * Original source file: database.c.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 292-byte database handle (@c .csv reader + .csi index).
 *
 * Field offsets are load-bearing for the @c database_* wrappers.
 *
 * Original: database_handle (typelib).
 */
struct database_handle {
    char   filename[268];
    void  *fileHandle;
    int    currentPos;
    int    prevIndex;
    int    indexCapacity;
    int    indexCount;
    void  *data;             /**< pointer to int[indexCapacity] of byte offsets */
};
_Static_assert(sizeof(struct database_handle) == 292, "database_handle must be 292 bytes");

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

/* FileDialog filter spec; defined in gui/gui.h. */
struct gui_file_filter;

/** Handle cache: three slots (0..2), oldest first. */
extern struct database_handle *database_Handles_6A6AC8[3];

/** Non-zero while closed handles are cached; 0 after database_Shutdown. */
extern int database_CacheEnabled_6A6AD4;

/** Number of upcoming database_Close calls that free the handle instead of
 *  caching it (set to 5 by database_CloseAll, counted down by Close). */
extern int database_BypassCount_6A6AD8;

/** Scratch buffer for a single field read (WriteRecord / Sort / Filter). */
extern char database_FieldBuffer_6ABA08[10000];

/** Sort / Filter / IndexCreate working buffers (module statics). */
extern char database_IndexDirPath_6A6AE0[200];      /**< IndexCreate: directory */
extern char database_IndexFileName_6A6BA8[64];      /**< IndexCreate: file name */
extern char database_SortCandidate_6A6BE8[10000];   /**< Sort: smallest value of the pass */
extern char database_CompareValue_6A92F8[10000];    /**< Sort: last written value / Filter: value */
extern char database_SrcDirPath_6AE118[200];        /**< Sort / Filter: source directory */
extern char database_SrcFileName_6AE1E0[64];        /**< Sort / Filter: source file */
extern char database_DstDirPath_6AE220[200];        /**< Sort / Filter: destination directory */
extern char database_DstFileName_6AE2E8[64];        /**< Sort / Filter: destination file */
extern char database_DstFullPath_6AE328[264];       /**< Sort / Filter: destination path */
extern char database_FilterInitialText_6AE430[8];   /**< Filter: initial text of the prompt */

/** File dialog filter: "*.csv", "*.*". */
extern struct gui_file_filter database_CsvFileFilter_62CA70;

/** Dialog titles used by the Sort / Filter tools. */
extern char F02_CREATE_DATABASE_619CAC[];
extern char F02_CREATE_DATABASE_619CFC[];
extern char F02_CHECK_AGAINST_619D14[];

/* ------------------------------------------------------------------ */
/*  API                                                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Reset the handle cache and enable caching.
 * @return Always 0.
 * @details Clears the three cache slots, sets @c database_CacheEnabled_6A6AD4 = 1 and @c
 *          database_BypassCount_6A6AD8 = 0. Frees nothing: a slot that still holds a handle is leaked.
 */
int  __cdecl database_Init_503F00(void);
/**
 * @brief Close and free every cached handle and disable caching.
 * @details For each non-empty cache slot: closes the file, frees the offset index and the handle
 *          (allocator call sites at lines 58, 59) and clears the slot. Then sets @c
 *          database_CacheEnabled_6A6AD4 = 0 so every later @c database_Close frees its handle at once.
 *          The bypass counter is left unchanged. Handles currently checked out by callers are not
 *          touched.
 *
 * Original: Database.c
 */
void __cdecl database_Shutdown_503F46(void);
/**
 * @brief Close and free every cached handle and start a bypass countdown.
 * @details Same release loop as @c database_Shutdown_503F46 (allocator call sites at lines 77, 78),
 *          then sets @c database_BypassCount_6A6AD8 = 5: the next five @c database_Close calls free
 *          their handle instead of caching it. The cache flag is not changed.
 *
 * Original: Database.c
 */
void __cdecl database_CloseAll_50404F(void);
/**
 * @brief Open a database (CSV) file and return a handle with a record index.
 * @param basePath Directory prefix (may be empty).
 * @param fileName File name, concatenated directly after basePath.
 * @return New or cached handle, or NULL on failure.
 *
 * Original: Database.c
 */
struct database_handle *__cdecl database_Open_504158(const char *basePath, const char *fileName);
/**
 * @brief Release a database handle into the 3-slot cache, or free it.
 * @param handle Handle returned by @c database_Open_504158 (or NULL).
 * @details Direct free: when @c database_CacheEnabled_6A6AD4 is 0 or @c database_BypassCount_6A6AD8 is
 *          non-zero the file is closed and the index and the handle are freed (lines 213, 214); a NULL
 *          handle does nothing. Caching: slot 0 (the oldest) is closed and freed (lines 204, 205),
 *          slots 1 and 2 move down and the new handle becomes slot 2. A NULL handle is stored as well,
 *          so it evicts the oldest entry for nothing. In both cases a non-zero bypass counter is then
 *          decremented.
 *
 * Original: Database.c
 */
void __cdecl database_Close_504529(struct database_handle *handle);
/**
 * @brief Return the current record position of a database handle.
 * @param handle Open database handle.
 * @return handle->currentPos (zero-based index of the current record).
 * @details No NULL check: the handle is dereferenced directly.
 */
int  __cdecl database_RecordTell_5046E9(struct database_handle *handle);
/**
 * @brief Move the current position to a record and return the record index.
 * @param dbHandle Open database handle.
 * @param offset Record index or record delta, depending on whence.
 * @param whence 0 = absolute, 2 = from the end, other = relative.
 * @return handle->currentPos after the seek.
 *
 * Original: Database.c
 */
int  __cdecl database_SeekLine_504700(struct database_handle *dbHandle, int offset, int whence);
/**
 * @brief Return the number of records, counting them on first use.
 * @param handle Open database handle.
 * @return Record count (handle->prevIndex).
 *
 * Original: Database.c
 */
int  __cdecl database_RecordCount_504B3F(struct database_handle *handle);
/**
 * @brief Measure the bytes from the current file position to the next record.
 * @param handle Open database handle.
 * @return Number of bytes between the current position and the next record.
 * @details Saves the file position and currentPos, advances one record with @c
 *          database_SeekLine_504700(handle, 1, 1), takes the difference of the file positions and
 *          restores both. The count includes the line terminator(s); on the last record it is the
 *          distance to end of file.
 */
int  __cdecl database_GetRemainingLineLen_504BCC(struct database_handle *handle);
/**
 * @brief Copy the rest of the current record (with its line terminator) into a buffer.
 * @param handle Open database handle.
 * @param buffer Destination, at least maxLen + 1 bytes.
 * @param maxLen Requested size; the effective size is min(maxLen, lineLen).
 * @return Always 0.
 * @details lineLen = @c database_GetRemainingLineLen_504BCC + 1; maxLen is lowered to lineLen when that
 *          is smaller. maxLen - 1 bytes are read from the current file position, then buffer[maxLen] is
 *          set to 0, so the buffer must hold maxLen + 1 bytes and buffer[maxLen - 1] is left as it was.
 *          The file position is restored. The text keeps its CR/LF characters; callers cut the string
 *          at the first character below 32.
 */
int  __cdecl database_ReadLine_504C56(struct database_handle *handle, char *buffer, int maxLen);
/**
 * @brief Count the comma-separated fields from the current file position to the end of the record.
 * @param handle Open database handle.
 * @return Number of fields.
 * @details Starts at 1 and adds 1 for every comma outside a double-quoted section until CR, LF (outside
 *          quotes) or end of file. The count starts at the current file position, so it is the whole
 *          record only right after a seek. The file position is restored.
 */
int  __cdecl database_FieldCount_504CE6(struct database_handle *handle);
/**
 * @brief Copy field number fieldIndex of the current record into outBuffer.
 * @param dbHandle Open database handle.
 * @param outBuffer Destination buffer.
 * @param bufSize Size of outBuffer in bytes.
 * @param fieldIndex Zero-based field number.
 * @return Always 0.
 */
int  __cdecl database_ReadField_504D91(struct database_handle *dbHandle, char *outBuffer, int bufSize, int fieldIndex);
/**
 * @brief Return the buffer size needed for field number fieldIndex.
 * @param dbHandle Open database handle.
 * @param fieldIndex Zero-based field number.
 * @return Characters in the field + 1.
 * @details Same scan as @c database_ReadField_504D91, but counting the characters it would copy and
 *          returning that count + 1 (room for the terminator). The quote test differs slightly: a
 *          double quote is counted whenever the previous character was a double quote, without
 *          requiring a quoted section, so an empty quoted field counts 1 more than ReadField copies.
 *          The file position is restored.
 */
int  __cdecl database_GetFieldLength_504EAF(struct database_handle *dbHandle, int fieldIndex);
/**
 * @brief Build the .csi index sidecar of a database file.
 * @param basePath Directory prefix, or NULL to ask.
 * @param fileName File name, or NULL to ask.
 */
void __cdecl database_IndexCreate_504FA7(char *basePath, char *fileName);
/**
 * @brief Write one record of a database as a quoted CSV line.
 * @param outFile File handle opened for writing.
 * @param handle Open source database handle.
 * @param recordIndex Zero-based record to copy.
 * @param fieldCount Number of fields to write.
 * @return Result of the last PutChar call; callers ignore it.
 * @details Seeks to recordIndex (absolute), then for each of the first fieldCount fields reads it with
 *          @c database_ReadField_504D91 (at most 9999 characters) into @c database_FieldBuffer_6ABA08,
 *          doubles every double quote in place (an overlapping copy, hence @c memmove) and writes
 *          "text", for a non-empty field or a bare "," for an empty one. The line ends with CR LF.
 *          Every line therefore ends with a comma after the last field.
 */
int  __cdecl database_WriteRecord_5055C0(void *outFile, struct database_handle *handle, int recordIndex, int fieldCount);
/**
 * @brief Write a copy of a database sorted by one field.
 * @param srcBasePath Source directory, or NULL to ask.
 * @param srcFileName Source file, or NULL to ask.
 * @param dstBasePath Destination directory, or NULL to ask.
 * @param dstFileName Destination file, or NULL to ask.
 * @param fieldIndex Field to sort on (replaced by the dialog choice when the source is asked for).
 */
void __cdecl database_SortDatabase_5059BB(char *srcBasePath, char *srcFileName,
                                          const char *dstBasePath,
                                          const char *dstFileName,
                                          int fieldIndex);
/**
 * @brief Write the records of a database whose field matches a value.
 * @param srcBasePath Source directory, or NULL to ask.
 * @param srcFileName Source file, or NULL to ask.
 * @param dstBasePath Destination directory, or NULL to ask.
 * @param dstFileName Destination file, or NULL to ask.
 * @param fieldIndex Field to compare (replaced by the dialog choice when the source is asked for).
 * @param filterValue Value to compare against, or NULL to ask.
 * @param compareMode 0..4, see above.
 */
void __cdecl database_FilterDatabase_505C7E(char *srcBasePath, char *srcFileName,
                                            const char *dstBasePath,
                                            const char *dstFileName,
                                            int fieldIndex,
                                            char *filterValue,
                                            int compareMode);

#ifdef __cplusplus
}
#endif
