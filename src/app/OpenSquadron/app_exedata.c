/**
 * @file app_exedata.c
 * @brief Reads data that exists only in the original game executable, at start.
 *
 * The end-credits script, the copyright screen lines and five PRes font sheets are not in the game's data files
 * and are not stored in the repository. The game reads them from the player's own Rogue Squadron.EXE v1.01.00
 * (exedata library) and fills the engine symbols that use them. Without that file a Release build does not start;
 * a Debug build starts with placeholder data, so the code can be run and debugged without the game executable.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "app_exedata.h"
#include "boot/log.h" /* app_LogMessage_587A10 */
#include "exedata/exedata.h"
#include "game/menu_app.h"      /* game_FontPres0_61A648 .. game_FontPres3_629B60 */
#include "pageres/pageres.h"    /* PRES_62DF68 */
#include "title/title_splash.h" /* CREDITS_5EB3DC, app_CopyrightStrings_5F2ED0 */

/* The loaded file stays allocated for the whole run: the text pointers point into it. */
static unsigned char *app_ExeDataImage;
static enum app_exedata_source app_ExeDataSource = APP_EXEDATA_MISSING;
static int app_ExeDataFound;                  /* a file of that name was found and read */
static enum exedata_result app_ExeDataResult; /* why the last file found was not accepted */
static char app_ExeDataPath[MAX_PATH + sizeof(EXEDATA_FILE_NAME)];

static struct exedata_targets app_ExeDataTargets(void)
{
    struct exedata_targets targets;

    memset(&targets, 0, sizeof(targets));
    targets.sheets[EXEDATA_SHEET_GUI_FONT0] = game_FontPres0_61A648;
    targets.sheetSizes[EXEDATA_SHEET_GUI_FONT0] = sizeof(game_FontPres0_61A648);
    targets.sheets[EXEDATA_SHEET_GUI_FONT1] = game_FontPres1_61EE50;
    targets.sheetSizes[EXEDATA_SHEET_GUI_FONT1] = sizeof(game_FontPres1_61EE50);
    targets.sheets[EXEDATA_SHEET_GUI_FONT2] = game_FontPres2_6240A0;
    targets.sheetSizes[EXEDATA_SHEET_GUI_FONT2] = sizeof(game_FontPres2_6240A0);
    targets.sheets[EXEDATA_SHEET_GUI_FONT3] = game_FontPres3_629B60;
    targets.sheetSizes[EXEDATA_SHEET_GUI_FONT3] = sizeof(game_FontPres3_629B60);
    targets.sheets[EXEDATA_SHEET_PAGERES] = PRES_62DF68;
    targets.sheetSizes[EXEDATA_SHEET_PAGERES] = sizeof(PRES_62DF68);
    targets.credits = &CREDITS_5EB3DC;
    targets.copyright[0] = app_CopyrightStrings_5F2ED0[0].lines;
    targets.copyright[1] = app_CopyrightStrings_5F2ED0[1].lines;

    return targets;
}

/* Reads the file at path and, when it is the supported executable, fills the targets. Returns 1 on success. */
static int app_ExeDataTryFile(const char *path, const struct exedata_targets *targets)
{
    FILE *file;
    unsigned char *image;
    size_t size;

    file = fopen(path, "rb");
    if (file == NULL)
    {
        return 0;
    }

    /* One byte more than expected, so a longer file is seen as one. */
    image = (unsigned char *)malloc(EXEDATA_FILE_SIZE + 1u);
    if (image == NULL)
    {
        fclose(file);
        return 0;
    }

    size = fread(image, 1, EXEDATA_FILE_SIZE + 1u, file);
    fclose(file);

    app_ExeDataFound = 1;
    app_ExeDataResult = exedata_CheckImage(image, size);
    if (app_ExeDataResult == EXEDATA_OK)
    {
        app_ExeDataResult = exedata_Extract(image, size, targets);
    }

    if (app_ExeDataResult != EXEDATA_OK)
    {
        free(image);
        return 0;
    }

    app_ExeDataImage = image;
    strncpy(app_ExeDataPath, path, sizeof(app_ExeDataPath) - 1);
    app_ExeDataPath[sizeof(app_ExeDataPath) - 1] = '\0';
    return 1;
}

enum app_exedata_source app_LoadExeData(void)
{
    struct exedata_targets targets = app_ExeDataTargets();
    char path[MAX_PATH + sizeof(EXEDATA_FILE_NAME)];
    char *slash;
    DWORD length;

    if (app_ExeDataTryFile(EXEDATA_FILE_NAME, &targets))
    {
        app_ExeDataSource = APP_EXEDATA_GAME;
        return app_ExeDataSource;
    }

    length = GetModuleFileNameA(NULL, path, MAX_PATH);
    slash = (length > 0 && length < MAX_PATH) ? strrchr(path, '\\') : NULL;
    if (slash != NULL)
    {
        memcpy(slash + 1, EXEDATA_FILE_NAME, sizeof(EXEDATA_FILE_NAME));
        if (app_ExeDataTryFile(path, &targets))
        {
            app_ExeDataSource = APP_EXEDATA_GAME;
            return app_ExeDataSource;
        }
    }

#ifdef _DEBUG
    if (exedata_LoadPlaceholders(&targets) == EXEDATA_OK)
    {
        app_ExeDataSource = APP_EXEDATA_PLACEHOLDER;
    }
#endif
    return app_ExeDataSource;
}

/* Why no file was accepted, for the log and the message box. */
static const char *app_ExeDataReason(void)
{
    return app_ExeDataFound ? exedata_ResultText(app_ExeDataResult) : "file not found";
}

void app_LogExeDataSource(void)
{
    char line[MAX_PATH + 160];

    switch (app_ExeDataSource)
    {
        case APP_EXEDATA_GAME:
            snprintf(line, sizeof(line), "[exedata] game data read from %s", app_ExeDataPath);
            break;
        case APP_EXEDATA_PLACEHOLDER:
            snprintf(line, sizeof(line), "[exedata] %s: %s; Debug build, using placeholder data", EXEDATA_FILE_NAME,
                     app_ExeDataReason());
            break;
        default:
            snprintf(line, sizeof(line), "[exedata] %s: %s", EXEDATA_FILE_NAME, app_ExeDataReason());
            break;
    }

    app_LogMessage_587A10(line);
}

void app_ReportMissingExeData(void)
{
    char text[512];

    snprintf(text, sizeof(text),
             "OpenSquadron needs the original game executable, %s v1.01.00 (%u bytes), in the game folder "
             "(%s).\n\nCopy OpenSquadron.exe into the game folder and start it from there.",
             EXEDATA_FILE_NAME, EXEDATA_FILE_SIZE, app_ExeDataReason());
    MessageBoxA(NULL, text, "OpenSquadron", MB_OK | MB_ICONERROR);
}
