/**
 * @file swe_editor_stubs.c
 * @brief Stubs for the SWE layout editor, which is not part of the playable build.
 *
 * sobj_ApplyTransformDelta_4EFA38 is only reached from the editor branches of sobj_EditorInput_4EDE73
 * (showMenuBar set). The link-index path globals are written by the swe.set reader.
 */
#pragma warning(disable : 4100) /* stubs ignore their parameters */
#include "swe/swe_editor.h"
#include "swe/sobj.h"
#include "gui/gui.h"

void __cdecl sobj_ApplyTransformDelta_4EFA38(struct sobj_instance *instance, int handleId, int mouseX, int mouseY, int screenW, int screenH, int init)
{
    /* STUB */
}

/* Link index loaded from swe.set (swe_LoadSetFile_507A46, swe_LoadLinkIndex_50818E). */
char swe_LinkIndexBasePath_6B03F0[200];
char swe_LinkIndexFileName_6B04B8[64];
