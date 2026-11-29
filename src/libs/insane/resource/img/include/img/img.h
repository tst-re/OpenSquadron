#pragma once

/**
 * @file img.h
 * @brief IMG -- shared sequenced-file helpers for the INSANE image readers.
 *
 * A tiny foundational module used by every multi-frame image reader
 * (readtga, readjpeg, readgif, readilbm, readpcx, writetga). Multi-frame
 * animations are stored as numerically-sequenced still files
 * (@c frame0001.tga, @c frame0002.tga, ...); these two helpers count how
 * many sequence members exist on disk and generate the next member's name
 * by incrementing the zero-padded numeric suffix.
 *
 * Namespace prefix: img_
 * Original source file: Img.c (name inferred from the sibling INSANE image
 * sources; the executable holds no assert string for it)
 */

#include "insane/stdfile.h"   /* struct stdfile_file_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Counts the members of a numerically-sequenced file set on disk.
 * @param fileService FILE.io service vtable used for Open/Close.
 * @param filename Base filename (the first sequence member).
 * @return Number of sequenced files found (>= 0).
 * @details Starting from @p filename, repeatedly derives the next sequence name via @ref
 *          img_NextSequencedName_53CF6F and probes it with the FILE service's Open; the loop stops at
 *          the first name that fails to open. The base file itself counts as index 0.
 */
int __cdecl img_CountSequencedFiles_53CEC0(const struct stdfile_file_vtable *fileService,
                                           const char *filename);

/**
 * @brief Generates the next filename in a numeric sequence.
 * @param outName Destination buffer for the generated name.
 * @param currentName Current filename carrying the numeric suffix.
 * @param index 0 = copy @p currentName verbatim, non-zero = increment.
 * @return 0 on success, -1 if no >= 3-digit suffix was found, -2 if the incremented number is wider
 *         than the original field (999 -> 1000); @p outName then holds the prefix and the number
 *         without the extension.
 * @details Scans from the end for the last run of >= 3 digits that is followed by a '.' or by the
 *          string terminator (shorter runs are skipped), increments it by one preserving the zero
 *          padding, and writes the result to @p outName. When @p index is 0 the source name is copied
 *          through unchanged. Buffers are not bounds-checked.
 */
int __cdecl img_NextSequencedName_53CF6F(char *outName, const char *currentName, int index);

#ifdef __cplusplus
}
#endif
