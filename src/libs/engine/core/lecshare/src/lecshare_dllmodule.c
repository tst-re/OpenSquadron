/**
 * @file lecshare_dllmodule.c
 * @brief Optional DLL-plugin loader cluster for the LecShare module system.
 *
 * Faithful 1:1 ports of the five loader helpers at 0x50BA0E..0x50BABD. Together
 * they load a NULL-terminated table of external plugin DLLs (@ref
 * lec_module_entry): each entry names a library + an optional init export, and
 * the loader hands every init export the shared @ref lec_Share_632950 singleton
 * so the plugin can register its services. The retail PC build ships no such
 * table, so nothing in the binary references these helpers -- they are
 * reconstructed for module completeness.
 *
 * Original module: lec (source file name not recorded in the binary).
 */

#include "lecshare/dllmodule.h"
#include "lecshare/subscribe.h"   /* struct lec_share, lec_Share_632950 */

//----- (0050BA0E) --------------------------------------------------------
HMODULE __cdecl lec_LoadModule_50BA0E(LPCSTR libFileName, LPCSTR initProcName, int initArg)
{
    FARPROC initProc;
    HMODULE hModule;

    hModule = LoadLibraryA(libFileName);
    if ( !hModule )
        return 0;
    if ( initProcName )
    {
        initProc = lec_GetModuleProc_50BA6F(hModule, initProcName);
        if ( initProc )
            ((lec_module_init_t)initProc)(&lec_Share_632950, initArg);
    }
    return hModule;
}

//----- (0050BA60) --------------------------------------------------------
BOOL __cdecl lec_FreeModule_50BA60(HMODULE hModule)
{
    return FreeLibrary(hModule);
}

//----- (0050BA6F) --------------------------------------------------------
FARPROC __cdecl lec_GetModuleProc_50BA6F(HMODULE hModule, LPCSTR procName)
{
    return GetProcAddress(hModule, procName);
}

//----- (0050BA82) --------------------------------------------------------
void __cdecl lec_LoadModuleTable_50BA82(struct lec_module_entry *table)
{
    while ( table->libFileName )
    {
        table->handle = lec_LoadModule_50BA0E(table->libFileName, table->initProcName, table->initArg);
        ++table;
    }
}

//----- (0050BABD) --------------------------------------------------------
void __cdecl lec_FreeModuleTable_50BABD(struct lec_module_entry *table)
{
    while ( table->libFileName )
    {
        if ( table->handle )
            lec_FreeModule_50BA60(table->handle);
        ++table;
    }
}
