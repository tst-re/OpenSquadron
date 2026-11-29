/**
 * @file img.c
 * @brief IMG -- shared sequenced-file helpers for the INSANE image readers.
 *
 * Two helpers shared by the multi-frame image readers (readtga / readjpeg /
 * readgif / readilbm / readpcx) and writetga. Multi-frame animations live on
 * disk as numerically-sequenced still files (@c frame0001.tga,
 * @c frame0002.tga, ...). @ref img_NextSequencedName_53CF6F increments the
 * zero-padded numeric suffix; @ref img_CountSequencedFiles_53CEC0 walks the
 * sequence probing each member via the FILE service until one fails to open.
 *
 * Original source file: Img.c (name inferred from the sibling INSANE image
 * sources; the executable holds no assert string for it).
 */

#include "img/img.h"

#include <stdio.h>      /* sscanf, sprintf (substitute sscanf/sprintf). */
#include <string.h>     /* strcpy, strcat, strncpy, strlen (CRT substitutes).   */

/* ------------------------------------------------------------------ */
/*  CRT helper substitutes (engine CRT helpers live in the original).     */
/* ------------------------------------------------------------------ */


/* ".rdata" string used by the sequence-walk Open call. */
static char RB_637CA4[] = "rb";

/* ------------------------------------------------------------------ */
/*  Sequenced-file helpers                                              */
/* ------------------------------------------------------------------ */

int __cdecl img_CountSequencedFiles_53CEC0(const struct stdfile_file_vtable *fileService,
                                           const char *filename)
{
    void *file;
    char curName[200];
    int  index;
    char outName[200];

    index = 0;
    strcpy(curName, filename);
    /* index 0 copies the base name; the loop ends when no next name exists. */
    while (!img_NextSequencedName_53CF6F(outName, curName, index))
    {
        /* Probe the member; the first failure ends the sequence. */
        file = (void *)fileService->Open_51D360(outName, RB_637CA4);
        if (!file)
            break;
        fileService->Close_51D378(file);
        ++index;
        strcpy(curName, outName);
    }
    return index;
}

int __cdecl img_NextSequencedName_53CF6F(char *outName, const char *currentName, const int index)
{
    size_t       newLen;
    size_t       prefixLen;
    int          number;
    signed int   scanIdx;
    signed int   lastDigitIdx;

    if (index)
    {
        prefixLen = 0;
        lastDigitIdx = 0;
        /* Scan from the end for a digit that is followed by '.' or NUL. */
        for (scanIdx = (signed int)strlen(currentName) - 1; ; --scanIdx)
        {
            if (scanIdx < 0)
                return -1;
            if (currentName[scanIdx] >= 48 && currentName[scanIdx] <= 57
                && (currentName[scanIdx + 1] == 46 || !currentName[scanIdx + 1]))
            {
                lastDigitIdx = scanIdx;
                /* Walk left over the whole digit run. */
                do
                    --scanIdx;
                while (scanIdx >= 0 && currentName[scanIdx] >= 48 && currentName[scanIdx] <= 57);
                prefixLen = (size_t)(scanIdx + 1);
                /* The run must be >= 3 digits, else keep scanning left. */
                if (lastDigitIdx - scanIdx >= 3)
                    break;
            }
        }
        if (scanIdx != -1)
            strncpy(outName, currentName, prefixLen);
        outName[prefixLen] = 0;
        sscanf(&currentName[prefixLen], "%d", &number);
        /* Rewrite the run as number+1 with the same zero-padded field width. */
        sprintf(&outName[prefixLen], "%0*d", lastDigitIdx - (int)prefixLen + 1, number + 1);
        newLen = (size_t)(signed int)strlen(outName);
        /* Longer than prefix + old run: the width grew (999 -> 1000). */
        if (newLen <= (size_t)(lastDigitIdx + 1))
        {
            strcat(outName, &currentName[lastDigitIdx + 1]);
            return 0;
        }
        else
        {
            return -2;
        }
    }
    else
    {
        strcpy(outName, currentName);
        return 0;
    }
}
