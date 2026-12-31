#pragma once

/**
 * @file game_disk_prompt.h
 * @brief Text of the disk swap prompt, built without using it as a printf format.
 *
 * The text can come from a script or from @c language.tab, also those of a mod.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Puts the disk number into the text of the disk swap prompt.
 *
 * @c %d becomes the number, @c %% one percent sign. Every other percent sign stays as it is. A text that is too long
 * is cut; the number is never cut, the result then ends before it.
 *
 * @param buffer Receives the text, always terminated; does not overlap @p text.
 * @param size Size of @p buffer in bytes, at least 1.
 * @param text Text of the prompt; not NULL.
 * @param diskNumber Number of the disk, counted from 1.
 */
void game_FormatDiskPrompt(char *buffer, size_t size, const char *text, int diskNumber);

#ifdef __cplusplus
}
#endif
