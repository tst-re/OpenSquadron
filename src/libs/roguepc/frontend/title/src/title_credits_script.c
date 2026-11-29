/**
 * @file title_credits_script.c
 * @brief The end-credits markup script (CREDITS_5EB3E0) and its head pointer (CREDITS_5EB3DC).
 *
 * The 6435-byte markup stream drives title_ParseCreditsScript_459DA0 / title_LayoutCreditsPage_45A869.
 * It is not stored in the repository: the build reads it from the user's own game executable
 * (VA 0x5EB3E0, see src/ExeData.targets) into the generated, git-ignored title_credits_script.inc.
 *
 * Original source file: title.c data (binary).
 */

#include "title_credits_script.inc"

const char *const CREDITS_5EB3DC = CREDITS_5EB3E0;
