/**
 * @file img_report.c
 * @brief IMG: messages about damaged pictures, for the image readers.
 */

#include "img/img.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "gsys/log.h"
#include "lecshare/types.h"

/** Pictures that the log names, more than the game has TGA files. */
#define IMG_MAX_REPORTED 128

/** Longest path of a picture with its end; longer ones are compared up to here. */
#define IMG_MAX_PATH 200

/** Longest message of the INSANE library with its end. */
#define IMG_MAX_MESSAGE 200

/** Paths of the pictures in the log, in lower case. */
static char img_Reported[IMG_MAX_REPORTED][IMG_MAX_PATH];
static int img_ReportedCount;
static bool img_IsReportedFull;

/* Remembers the picture. Returns false when the log is not to name it: it does already, or the list is full. */
static bool img_AddReported(const char *filename)
{
    char path[IMG_MAX_PATH];
    int length = 0;

    for (; filename[length] && length < IMG_MAX_PATH - 1; ++length)
    {
        path[length] = (char)tolower((unsigned char)filename[length]);
    }

    path[length] = 0;

    for (int i = 0; i < img_ReportedCount; ++i)
    {
        if (strcmp(img_Reported[i], path) == 0)
        {
            return false;
        }
    }

    if (img_ReportedCount == IMG_MAX_REPORTED)
    {
        if (!img_IsReportedFull)
        {
            img_IsReportedFull = true;
            gsys_log_588F60("[pictures] More than %d pictures are damaged; the others are not named.\n",
                            IMG_MAX_REPORTED);
        }

        return false;
    }

    memcpy(img_Reported[img_ReportedCount], path, (size_t)length + 1);
    ++img_ReportedCount;

    return true;
}

void img_LogBadPicture(const char *filename, const char *reason)
{
    if (img_AddReported(filename))
    {
        gsys_log_588F60("[pictures] \"%s\": %s.\n", filename, reason);
    }
}

void img_ReportBadPicture(const struct lec_share *share, const char *module, const char *filename, const char *reason)
{
    char message[IMG_MAX_MESSAGE];

    img_LogBadPicture(filename, reason);

    /* Guard: a longer message would not fit its place in the INSANE library. */
    snprintf(message, sizeof(message), "%s Module: \"%s\": %s.", module, filename, reason);
    share->Printf_50C66C("%s", message);
}
