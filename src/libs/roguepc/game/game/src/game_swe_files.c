/**
 * @file game_swe_files.c
 * @brief SWE link-index load (Gui.c), compiled into game.lib.
 *
 * Reached from the swe.set reader (swe_LoadSetFile_507A46) at start-up. The SLB view writer of the
 * editor is not part of the playable build.
 *
 * Original source file: Fett\source\Gui.c.
 */

#include <string.h>     /* strcpy */

#include "game/menu_app.h"
#include "slnk/links.h"         /* slnk_LoadIndexFile_4F1564 */
#include "swe/swe_editor.h"     /* swe_LinkIndexBasePath_6B03F0 / swe_LinkIndexFileName_6B04B8 */

int __cdecl swe_LoadLinkIndex_50818E(char *path, char *fileName)
{
    strcpy(swe_LinkIndexBasePath_6B03F0, path);
    strcpy(swe_LinkIndexFileName_6B04B8, fileName);
    return slnk_LoadIndexFile_4F1564(path, fileName);
}
