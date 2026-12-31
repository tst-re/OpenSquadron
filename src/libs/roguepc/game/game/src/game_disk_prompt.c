/**
 * @file game_disk_prompt.c
 * @brief Text of the disk swap prompt.
 *
 * Guard: the whole file.
 */

#include <stdio.h>
#include <string.h>

#include "internal/game_disk_prompt.h"

void game_FormatDiskPrompt(char *buffer, size_t size, const char *text, int diskNumber)
{
    char number[12];
    size_t length = 0;

    snprintf(number, sizeof(number), "%d", diskNumber);

    while (*text)
    {
        const char *part = text;
        size_t partLength = 1;

        if (text[0] == '%' && text[1] == 'd')
        {
            part = number;
            partLength = strlen(number);
            text += 2;
        }
        else if (text[0] == '%' && text[1] == '%')
        {
            text += 2;
        }
        else
        {
            ++text;
        }

        if (partLength >= size - length)
        {
            break;
        }

        memcpy(buffer + length, part, partLength);
        length += partLength;
    }

    buffer[length] = '\0';
}
