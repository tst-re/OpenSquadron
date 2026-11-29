/**
 * @file glide_device.c
 * @brief Glide device lifecycle: availability probe, device enumeration,
 *        glide2x.dll loading, renderer init / shutdown, display-mode + gamma,
 *        and linear-framebuffer lock / unlock.
 *
 * Faithful port of the device half of Glide.c
 * (D:\Scoundrel\Code\RoguePC\src\Hal\). The glide2x export table is resolved
 * through the generated resolve list (glide_loadlib.inc); the SST board
 * enumeration + display-mode search use the SDK GrHwConfiguration / packed
 * mode table.
 */

#include "internal/glide_internal.h"

char __fastcall glide_SetDisplayMode_576710(
        int16_t width,
        int16_t height,
        int colorDepthPacked,
        int16_t backHeight,
        int16_t extraHeight,
        char flags)
{
    uint16_t lo;
    int v7;
    int targetH;
    int modeIdx;

    (void)colorDepthPacked;
    lo = (uint16_t)glide_ModeTable_63B3B8[0].grResolution;
    v7 = 0;
    targetH = extraHeight + backHeight + height;
    if ( lo )
    {
        do
        {
            if ( lo == (uint16_t)width
              && (uint16_t)(glide_ModeTable_63B3B8[v7].grResolution >> 16) == (uint16_t)targetH )
                break;
            lo = (uint16_t)glide_ModeTable_63B3B8[v7 + 1].grResolution;
            ++v7;
        }
        while ( lo );
    }
    if ( (uint16_t)glide_ModeTable_63B3B8[v7].grResolution )
    {
        glide_ExtraHeight_72E07A = extraHeight;
        glide_BackHeight_72E078 = backHeight;
        glide_RenderFlags_72E074 = 0;
        if ( (flags & 1) != 0 )
            glide_RenderFlags_72E074 = 8;
        if ( glide_HwConfig_72DFE0.SSTs[glide_SelectedBoard_72E080].type != 1 )
            glide_RenderFlags_72E074 |= 0x10000u;
        modeIdx = *(int *)&glide_ModeTable_63B3B8[v7].width;
        if ( glide_dword_72E07C == modeIdx )
        {
            return 1;
        }
        else
        {
            if ( glide_dword_72E07C != 255 )
                glide_api_6D1330.grSstWinClose();
            if ( glide_api_6D1330.grSstWinOpen((unsigned int)(uintptr_t)app_Instance_796620.handle, modeIdx, 0, 1, 0, 2, 1) )
            {
                glide_dword_72E07C = modeIdx;
                glide_api_6D1330.grGammaCorrectionValue(1.3f);
                return 1;
            }
            else
            {
                app_LogMessage_587A10(COULD_NOT_OPEN_DISPLAY_DRIVER_DOES_NOT_SUPPORT_SELECTED_RESOLUTION_63B470);
                return 0;
            }
        }
    }
    else
    {
        app_LogMessage_587A10(GLIDE_DOES_NOT_SUPPORT_SELECTED_RESOLUTION_63B440);
        return 0;
    }
}

char glide_IsAvailable_576850(void)
{
    LPSTR FilePart;
    CHAR Buffer[512];

    return SearchPathA(0, GLIDE2X_DLL_63B4BC, 0, 0x200u, Buffer, &FilePart) != 0;
}

char __fastcall glide_EnumerateDevices_576880(struct hal_device_list *deviceList)
{
    char *EnvironmentVariable_5A3C30;
    int v3;
    unsigned int i;
    struct hal_resolution *res;
    unsigned int fbRam;
    char v8;

    EnvironmentVariable_5A3C30 = getenv(FX_GLIDE_NO_SPLASH_63B558);
    if ( EnvironmentVariable_5A3C30 )
        strcpy(&glide_byte_72E0E1, EnvironmentVariable_5A3C30);
    else
        glide_byte_72E0E1 = 0;
    _putenv(FX_GLIDE_NO_SPLASH_EQ_ONE_63B540);
    v3 = 0;
    if ( glide_IsAvailable_576850() )
    {
        if ( !glide_Initialized_6D1514 )
        {
            if ( glide_LoadLibrary_576BD0() )
            {
                glide_Initialized_6D1514 = 1;
            }
            else if ( !glide_Initialized_6D1514 )
            {
                return glide_Initialized_6D1514;
            }
        }
        v3 = glide_api_6D1330.grSstQueryBoards(&glide_HwConfig_72DFE0);
        if ( v3 )
        {
            glide_api_6D1330.grGlideInit();
            if ( !glide_api_6D1330.grSstQueryHardware(&glide_HwConfig_72DFE0) )
            {
                glide_api_6D1330.grGlideShutdown();
                return (char)v3;
            }
            if ( glide_HwConfig_72DFE0.num_sst )
            {
                res = glide_unk_6D12FA;
                i = 0;
                while ( 1 )
                {
                    if ( res < &glide_unk_6D12FA[8] )
                    {
                        v3 = (v3 & ~0xFF) | deviceList->sst_count;
                        if ( deviceList->sst_count != 4 )
                        {
                            deviceList->board_index[deviceList->sst_count] = (uint8_t)i;
                            deviceList->device_type[deviceList->sst_count] = 1;
                            deviceList->resolutions[deviceList->sst_count] = res;
                            switch ( glide_HwConfig_72DFE0.SSTs[i].type )
                            {
                                case 0:
                                    if ( (glide_HwConfig_72DFE0.SSTs[i].sstBoard.VoodooConfig.fbiRev & 0x1000) != 0 )
                                    {
                                        fbRam = 8;
                                        strcpy(deviceList->driver_name[deviceList->sst_count], "Banshee (Glide)");
                                    }
                                    else
                                    {
                                        fbRam = glide_HwConfig_72DFE0.SSTs[i].sstBoard.VoodooConfig.fbRam;
                                        strcpy(deviceList->driver_name[deviceList->sst_count], "Voodoo (Glide)");
                                    }
                                    v8 = (char)glide_HwConfig_72DFE0.SSTs[i].sstBoard.VoodooConfig.sliDetect;
                                    break;
                                case 1:
                                    fbRam = glide_HwConfig_72DFE0.SSTs[i].sstBoard.VoodooConfig.fbRam;
                                    strcpy(deviceList->driver_name[deviceList->sst_count], "Voodoo Rush - SST96 (Glide)");
                                    v8 = 0;
                                    break;
                                case 2:
                                    fbRam = 2;
                                    strcpy(deviceList->driver_name[deviceList->sst_count], "Voodoo Rush - AT3D (Glide)");
                                    v8 = 0;
                                    break;
                                case 3:
                                    fbRam = glide_HwConfig_72DFE0.SSTs[i].sstBoard.VoodooConfig.fbRam;
                                    strcpy(deviceList->driver_name[deviceList->sst_count], "Voodoo2 (Glide)");
                                    v8 = (char)glide_HwConfig_72DFE0.SSTs[i].sstBoard.VoodooConfig.sliDetect;
                                    break;
                                default:
                                    fbRam = 2;
                                    strcpy(deviceList->driver_name[deviceList->sst_count], "Unknown (Glide)");
                                    v8 = 0;
                                    break;
                            }
                            deviceList->resolutions[deviceList->sst_count]->x = 640;
                            deviceList->resolutions[deviceList->sst_count]->y = 480;
                            deviceList->resolutions[deviceList->sst_count]->bpp = 16;
                            if ( fbRam < 4 )
                            {
                                deviceList->resolutions_count[deviceList->sst_count] = 1;
                            }
                            else
                            {
                                deviceList->resolutions[deviceList->sst_count][1].x = 800;
                                deviceList->resolutions[deviceList->sst_count][1].y = 600;
                                deviceList->resolutions[deviceList->sst_count][1].bpp = 16;
                                if ( v8 || fbRam >= 8 )
                                {
                                    deviceList->resolutions[deviceList->sst_count][2].x = 1024;
                                    deviceList->resolutions[deviceList->sst_count][2].y = 768;
                                    deviceList->resolutions[deviceList->sst_count][2].bpp = 16;
                                    deviceList->resolutions_count[deviceList->sst_count] = 3;
                                }
                                else
                                {
                                    deviceList->resolutions_count[deviceList->sst_count] = 2;
                                }
                            }
                            res += 2;
                            ++deviceList->sst_count;
                            ++i;
                            if ( i < (unsigned int)glide_HwConfig_72DFE0.num_sst )
                                continue;
                            glide_api_6D1330.grGlideShutdown();
                        }
                    }
                    else
                    {
                        glide_api_6D1330.grGlideShutdown();
                    }
                    break;
                }
            }
            else
            {
                glide_api_6D1330.grGlideShutdown();
            }
        }
    }
    return (char)v3;
}

/** @brief Load glide2x.dll and resolve its entire entry-point table. */
HMODULE glide_LoadLibrary_576BD0(void)
{
    glide_hModule = LoadLibraryA(GLIDE2X_DLL_63B4BC);
    if ( !glide_hModule )
        return glide_hModule;
#define R(field, sym)                                                        \
    do {                                                                     \
        *(FARPROC *)&glide_api_6D1330.field = GetProcAddress(glide_hModule, sym); \
        if ( !glide_api_6D1330.field )                                       \
            return (HMODULE)0;                                               \
    } while ( 0 )
#include "internal/glide_loadlib.inc"
#undef R
    return (HMODULE)(glide_api_6D1330.guTexSource != 0);
}

char __fastcall glide_InitRenderer_5777A0(
        int16_t width,
        int16_t height,
        int colorDepthPacked,
        int16_t halParam1,
        int16_t halParam2,
        char graphicsFlags,
        uint8_t boardIndex)
{
    if ( glide_IsAvailable_576850() )
    {
        if ( !glide_Initialized_6D1514 )
        {
            if ( glide_LoadLibrary_576BD0() )
            {
                glide_Initialized_6D1514 = 1;
            }
            else if ( !glide_Initialized_6D1514 )
            {
                app_LogMessage_587A10(FATAL_COULD_NOT_LOAD_GLIDE2X_DLL_OR_FIND_ALL_NECCESSARY_FUNCTIONS_63C018);
                return 0;
            }
        }
        if ( !glide_api_6D1330.grSstQueryBoards(&glide_HwConfig_72DFE0) )
        {
            app_LogMessage_587A10(FATAL_COULD_NOT_DETECT_ANY_GLIDE_COMPATIBLE_GFX_CARDS_63C05C);
            return 0;
        }
        if ( glide_HwConfig_72DFE0.num_sst <= boardIndex )
        {
            app_LogMessage_587A10(FATAL_SETUP_CODE_SELECTED_NON_EXISTANT_GLIDE_COMPATIBLE_GFX_CARD_63C094);
            return 0;
        }
        glide_ClipVertexBuf_72E0CC = gsys_Malloc_5846F0(0x28000u, 128);
        if ( !glide_ClipVertexBuf_72E0CC
          || (glide_ScreenVertexBuf_72E0D0 = (struct glide_screen_vertex *)gsys_Malloc_5846F0(0x3C000u, 128)) == 0 )
        {
            app_LogMessage_587A10(FATAL_GLIDE_LAYER_CANNOT_ALLOCATE_MEMORY_63C0D8);
            return 0;
        }
        if ( !hal_AllocHeightmapBuffers_583880() )
        {
            app_LogMessage_587A10(FATAL_HEIGHTMAP_SUBSYSTEM_COULD_NOT_BE_INITIALIZED__63C104);
            return 0;
        }
        glide_api_6D1330.grGlideInit();
        if ( !glide_api_6D1330.grSstQueryHardware(&glide_HwConfig_72DFE0) )
        {
            app_LogMessage_587A10(FATAL_GLIDE_LAYER_COULD_NOT_GET_HARDWARE_INFORMATION_FROM_DRIVER_63C13C);
            return 0;
        }
        glide_api_6D1330.grSstSelect(boardIndex);
        glide_SelectedBoard_72E080 = boardIndex;
        glide_dword_72E07C = 255;
        app_LogMessage_587A10(GLIDE_LIBRARY_IS_INITIALIZED_63C194);
        if ( glide_SetDisplayMode_576710(width, height, colorDepthPacked, halParam1, halParam2, graphicsFlags) )
        {
            app_LogMessage_587A10(GLIDE_SUBSYSTEM_OK_63C180);
            return 1;
        }
    }
    else
    {
        app_LogMessage_587A10(FATAL_COULD_NOT_FIND_GLIDE2X_DLL_63BFF4);
    }
    return 0;
}

int glide_ShutdownRenderer_577950(void)
{
    glide_api_6D1330.grSstWinClose();
    glide_api_6D1330.grGlideShutdown();
    if ( glide_ScreenVertexBuf_72E0D0 )
        gsys_free_584960(glide_ScreenVertexBuf_72E0D0);
    if ( glide_ClipVertexBuf_72E0CC )
        gsys_free_584960(glide_ClipVertexBuf_72E0CC);
    hal_FreeHeightmapBuffers_5838F0();
    if ( glide_byte_72E0E1 )
        return _putenv(&glide_byte_72E0E1);
    else
        return _putenv(FX_GLIDE_NO_SPLASH_EQ_63C1B4);
}

char __stdcall glide_SetGamma_5779B0(float gamma)
{
    if ( (glide_RenderFlags_72E074 & 0x10000) == 0 )
        return 0;
    glide_api_6D1330.grGammaCorrectionValue(gamma);
    return 1;
}

char __fastcall glide_LockSurface_577A00(char bufferSelect, struct hal_lock_info *lockInfo)
{
    char v4;
    FxU32 strideInBytes;
    uint16_t height;
    GrLfbInfo_t v8;

    v8.size = 20;
    if ( (bufferSelect & 0x7F) != 0 )
        v4 = (char)glide_api_6D1330.grLfbLock((uint8_t)~bufferSelect >> 7, 1, 0, 0, 0, &v8);
    else
        v4 = (char)glide_api_6D1330.grLfbLock(1, 0, 0, 0, 0, &v8);
    if ( !v4 )
        return 0;
    strideInBytes = v8.strideInBytes;
    glide_LockedBuffer_6D12F8 = bufferSelect;
    lockInfo->pixels = (char *)v8.lfbPtr + v8.strideInBytes * glide_BackHeight_72E078;
    lockInfo->width = hal_DisplayState_7907E0.width;
    height = hal_DisplayState_7907E0.height;
    lockInfo->stride = strideInBytes;
    lockInfo->height = height;
    lockInfo->formatFlags = 4;
    lockInfo->bitsPerPixel = 16;
    lockInfo->rShift = 11;
    lockInfo->rBits = 5;
    lockInfo->gShift = 5;
    lockInfo->gBits = 6;
    lockInfo->bShift = 0;
    lockInfo->bBits = 5;
    lockInfo->aShift = 0;
    lockInfo->aBits = 0;
    return 1;
}

char glide_UnlockSurface_577AC0(void)
{
    if ( (glide_LockedBuffer_6D12F8 & 0x7F) != 0 )
        glide_api_6D1330.grLfbUnlock((uint8_t)~glide_LockedBuffer_6D12F8 >> 7, 1);
    else
        glide_api_6D1330.grLfbUnlock(1, 0);
    return 1;
}
