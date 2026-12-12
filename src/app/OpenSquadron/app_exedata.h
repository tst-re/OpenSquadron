/**
 * @file app_exedata.h
 * @brief Data read at start from the original game executable, or placeholder data in Debug builds.
 */
#ifndef APP_EXEDATA_H
#define APP_EXEDATA_H

/** @brief Where the data that only the original executable holds came from. */
enum app_exedata_source
{
    APP_EXEDATA_GAME,        /**< Read from the player's Rogue Squadron.EXE. */
    APP_EXEDATA_PLACEHOLDER, /**< Placeholder data (Debug builds only, when the file is missing or different). */
    APP_EXEDATA_MISSING      /**< Nothing loaded: the game must not start. */
};

/**
 * @brief Finds Rogue Squadron.EXE v1.01.00 and fills the engine data taken from it.
 *
 * Looks in the working directory, then in the directory of the running executable. The file must have the
 * expected size and CRC-32. Fills the credits script, the copyright lines and the five PRes font sheets. When no
 * suitable file is found, a Debug build loads placeholder data instead; a Release build loads nothing.
 *
 * @return The source of the data.
 * @note Call once, before anything that uses the data. The file stays in memory for the whole run.
 */
enum app_exedata_source app_LoadExeData(void);

/** @brief Writes one line about the result of app_LoadExeData to the engine log (call once the log is open). */
void app_LogExeDataSource(void);

/** @brief Shows a message box saying that the game executable is required and why it was not accepted. */
void app_ReportMissingExeData(void);

#endif /* APP_EXEDATA_H */
