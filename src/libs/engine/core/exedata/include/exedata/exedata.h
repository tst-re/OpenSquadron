#pragma once

/**
 * @file exedata.h
 * @brief Data that exists only in the original game executable: locating it in a loaded copy of the file, and
 *        placeholders for builds that run without it.
 *
 * Seven items are used by the engine and are not in the game's data files: the end-credits markup script, the
 * copyright screen lines (two variants of ten lines) and five PRes font sheets (the four sheets of the GUI font list
 * and the built-in sheet of the pageres module). The game reads them at start from the player's own executable
 * (Rogue Squadron.EXE v1.01.00). This library works on a copy of that file in memory; finding and reading the file
 * is left to the caller.
 *
 * The placeholders are valid data that the consumers handle: an end-credits script that ends after one empty page,
 * empty copyright lines and one small PRes sheet of 128 box glyphs used for all five sheets.
 *
 * Namespace prefix: exedata_
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief File name of the original game executable. */
#define EXEDATA_FILE_NAME "Rogue Squadron.EXE"
/** @brief Size in bytes of the supported version (v1.01.00). */
#define EXEDATA_FILE_SIZE 2492928u
/** @brief CRC-32 (IEEE 802.3) of the whole supported file, as the GOG release installs it. */
#define EXEDATA_FILE_CRC32 0x0E796A69u

/** @brief Number of copyright line variants ([0] PC, [1] N64). */
#define EXEDATA_COPYRIGHT_BLOCKS 2
/** @brief Number of lines in one copyright variant. */
#define EXEDATA_COPYRIGHT_LINES 10

/** @brief The PRes font sheets, in the order of exedata_targets::sheets. */
enum exedata_sheet
{
    EXEDATA_SHEET_GUI_FONT0, /**< game_FontPres0_61A648, 18435 bytes. */
    EXEDATA_SHEET_GUI_FONT1, /**< game_FontPres1_61EE50, 21067 bytes. */
    EXEDATA_SHEET_GUI_FONT2, /**< game_FontPres2_6240A0, 23227 bytes. */
    EXEDATA_SHEET_GUI_FONT3, /**< game_FontPres3_629B60, 12044 bytes. */
    EXEDATA_SHEET_PAGERES,   /**< PRES_62DF68, 18435 bytes. */
    EXEDATA_SHEET_COUNT
};

/** @brief Result of the functions that check or fill data. */
enum exedata_result
{
    EXEDATA_OK = 0,       /**< Success. */
    EXEDATA_ERR_SIZE,     /**< The file does not have the size of the supported version. */
    EXEDATA_ERR_CHECKSUM, /**< The file has the right size but a different CRC-32. */
    EXEDATA_ERR_LAYOUT,   /**< An item is not where it is expected (headers, ranges, text ends, sheet magic). */
    EXEDATA_ERR_ARGUMENT  /**< A NULL argument or a destination of the wrong size. */
};

/**
 * @brief Where the data goes.
 *
 * The sheets are copied into the destination buffers. The credits pointer and the copyright line pointers are
 * set to text inside the image (exedata_Extract) or to static placeholder text (exedata_LoadPlaceholders), so the
 * image must stay allocated while the pointers are in use.
 */
struct exedata_targets
{
    unsigned char *sheets[EXEDATA_SHEET_COUNT];       /**< Destination of each sheet. */
    size_t sheetSizes[EXEDATA_SHEET_COUNT];           /**< Size of each destination; must equal exedata_SheetSize. */
    const char **credits;                             /**< Receives the end-credits script. */
    const char **copyright[EXEDATA_COPYRIGHT_BLOCKS]; /**< Each receives EXEDATA_COPYRIGHT_LINES line pointers. */
};

/**
 * @brief CRC-32 (IEEE 802.3, reflected, as in zip and PNG).
 * @param data Bytes to checksum; may be NULL when @p size is 0.
 * @param size Number of bytes.
 * @return The checksum.
 */
uint32_t exedata_Crc32(const unsigned char *data, size_t size);

/**
 * @brief Checks that a loaded file is the supported executable (size, then CRC-32 of the whole file).
 * @param image The file contents.
 * @param size Number of bytes in @p image.
 * @return EXEDATA_OK, EXEDATA_ERR_SIZE, EXEDATA_ERR_CHECKSUM or EXEDATA_ERR_ARGUMENT (@p image NULL).
 */
enum exedata_result exedata_CheckImage(const unsigned char *image, size_t size);

/**
 * @brief Maps a virtual address of a 32-bit PE image to an offset in the file.
 * @param image The file contents.
 * @param size Number of bytes in @p image.
 * @param va Virtual address (image base included).
 * @param length Number of bytes that must follow @p va inside the raw data of the same section.
 * @param[out] offset File offset of @p va.
 * @return 1 on success; 0 when the headers are damaged or the range is not inside one section's raw data.
 */
int exedata_VaToOffset(const unsigned char *image, size_t size, uint32_t va, uint32_t length, uint32_t *offset);

/**
 * @brief Size in bytes of a sheet in the supported executable, which is also the size of its destination.
 * @param sheet The sheet.
 * @return The size, or 0 for a value outside the enum.
 */
size_t exedata_SheetSize(enum exedata_sheet sheet);

/**
 * @brief Locates every item in a loaded executable and fills the targets.
 *
 * Everything is located and checked first; the targets are written only when all items were found, so on an error
 * they are left as they were. Does not check the CRC-32 (see exedata_CheckImage).
 *
 * @param image The file contents; must stay allocated while the text pointers are used.
 * @param size Number of bytes in @p image.
 * @param targets Destinations; every pointer must be set and every sheet size must match exedata_SheetSize.
 * @return EXEDATA_OK, EXEDATA_ERR_LAYOUT or EXEDATA_ERR_ARGUMENT.
 */
enum exedata_result exedata_Extract(const unsigned char *image, size_t size, const struct exedata_targets *targets);

/**
 * @brief Writes the placeholder PRes sheet: 772x10 pixels, 128 frames of 5x8 pixels in one row.
 *
 * Frame i is at x = 1 + 6 i, y = 1, with background around every frame. Every frame uses colour 255 (drawn as a
 * solid box in the text colour), except frame 32 (space), which uses colour 1 (not drawn). Palette entry 255 is
 * white, the others black.
 *
 * @param dst Destination.
 * @param capacity Size of @p dst.
 * @return Number of bytes written, or 0 when @p dst is NULL or too small.
 */
size_t exedata_BuildPlaceholderSheet(unsigned char *dst, size_t capacity);

/**
 * @brief Fills the targets with placeholder data.
 *
 * Every sheet destination gets the placeholder sheet followed by zero bytes; the credits pointer gets the script
 * "#q" (one empty page, then the credits end); every copyright line pointer gets an empty string.
 *
 * @param targets Destinations, as for exedata_Extract.
 * @return EXEDATA_OK or EXEDATA_ERR_ARGUMENT.
 */
enum exedata_result exedata_LoadPlaceholders(const struct exedata_targets *targets);

/**
 * @brief Short English description of a result, for logs and messages.
 * @param result The result.
 * @return A static string.
 */
const char *exedata_ResultText(enum exedata_result result);

#ifdef __cplusplus
}
#endif
