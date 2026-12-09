/**
 * @file d3d_dd.c
 * @brief DirectDraw bring-up and teardown: device selection by board
 *        index, IDirectDraw / IDirectDraw4 creation, caps, cooperative
 *        level.
 *
 * One object file of the original executable (0x5812C0..); functions in
 * address order.
 */

#include <string.h>

#include <windows.h>
#include <ddraw.h>

#include "boot/app_state.h"

#include "d3d/init.h"

#include "internal/d3d_internal.h"

/* ------------------------------------------------------------------ */
/*  bss                                                                */
/* ------------------------------------------------------------------ */

uint8_t      dd_EnumCounter_6D2700;
LPDIRECTDRAW dd_DirectDraw_72B580;
IUnknown    *dd_UnusedInterface_72B584;
GUID         dd_SelectedGUID_72B58C;
uint8_t      dd_HasGUID_72B59C;
DDCAPS       dd_HalCaps_72B9C8;
DDCAPS       dd_HelCaps_72BB44;

/* ------------------------------------------------------------------ */
/*  dd_Initialize_5812C0                                               */
/* ------------------------------------------------------------------ */

char __fastcall dd_Initialize_5812C0(uint8_t rendererType,
                                     uint8_t ignoredFlag,
                                     uint8_t boardIndex)
{
    (void)ignoredFlag;

    if ( rendererType )
    {
        if ( rendererType == 1 )
        {
            dd_EnumCounter_6D2700 = 0;
            if ( !DirectDrawEnumerateExA((LPDDENUMCALLBACKEXA)dd_FindDeviceCallback_5813D0,
                                         &boardIndex, 4u)
              && !DirectDrawCreate(dd_HasGUID_72B59C != 0 ? (GUID *)&dd_SelectedGUID_72B58C : 0,
                                   &dd_DirectDraw_72B580, 0) )
            {
                dd_UnusedInterface_72B584 = 0;
                if ( !dd_DirectDraw_72B580->lpVtbl->QueryInterface(
                        dd_DirectDraw_72B580,
                        &IID_IDirectDraw4,
                        (LPVOID *)&d3d_DirectDraw4_72B588) )
                {
                    if ( !d3d_DirectDraw4_72B588->lpVtbl->GetDeviceIdentifier(
                            d3d_DirectDraw4_72B588,
                            &d3d_DeviceIdentifier_72B5A0,
                            0) )
                    {
                        dd_HalCaps_72B9C8.dwSize = 380;
                        dd_HelCaps_72BB44.dwSize = 380;
                        if ( !dd_DirectDraw_72B580->lpVtbl->GetCaps(dd_DirectDraw_72B580,
                                                                   &dd_HalCaps_72B9C8,
                                                                   &dd_HelCaps_72BB44) )
                        {
                            /* Original: DDSCL_FPUSETUP | DDSCL_MULTITHREADED
                             * | DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN = 0xC11.
                             * Not in the original: windowed mode uses DDSCL_NORMAL
                             * instead of EXCLUSIVE | FULLSCREEN. */
                            DWORD coopLevel = d3d_WindowedMode_dev
                                ? (DDSCL_NORMAL | DDSCL_MULTITHREADED | DDSCL_FPUSETUP)
                                : (DDSCL_FPUSETUP | DDSCL_MULTITHREADED
                                   | DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
                            if ( !d3d_DirectDraw4_72B588->lpVtbl->SetCooperativeLevel(
                                    d3d_DirectDraw4_72B588,
                                    app_Instance_796620.handle,
                                    coopLevel) )
                            {
                                return 1;
                            }
                        }
                    }
                    d3d_DirectDraw4_72B588->lpVtbl->Release(d3d_DirectDraw4_72B588);
                }
                dd_DirectDraw_72B580->lpVtbl->Release(dd_DirectDraw_72B580);
            }
        }
        return 0;
    }
    else
    {
        dd_DirectDraw_72B580 = 0;
        dd_UnusedInterface_72B584 = 0;
        d3d_DirectDraw4_72B588 = 0;
        return 1;
    }
}

/* ------------------------------------------------------------------ */
/*  dd_FindDeviceCallback_5813D0                                       */
/* ------------------------------------------------------------------ */

/** @brief DDEnumerateEx callback -- pick the N-th 3D-capable device. */
BOOL __stdcall dd_FindDeviceCallback_5813D0(GUID *lpGUID,
                                            LPSTR lpDriverDescription,
                                            LPSTR lpDriverName,
                                            uint8_t *boardIndex,
                                            HMONITOR hMonitor)
{
    LPDIRECTDRAW  lpDD;
    IDirectDraw4 *dd4;
    DDCAPS        caps1;
    DDCAPS        caps2;

    (void)lpDriverDescription;
    (void)lpDriverName;

    if ( hMonitor )
        return 1;
    caps1.dwCaps = 0;
    if ( !DirectDrawCreate(lpGUID, &lpDD, 0) )
    {
        if ( !lpDD->lpVtbl->QueryInterface(lpDD, &IID_IDirectDraw4, (LPVOID *)&dd4) )
        {
            caps1.dwSize = 380;
            caps2.dwSize = 380;
            if ( dd4->lpVtbl->GetCaps(dd4, &caps1, &caps2) )
                caps1.dwCaps = 0;
            dd4->lpVtbl->Release(dd4);
        }
        lpDD->lpVtbl->Release(lpDD);
    }
    if ( (caps1.dwCaps & 1) == 0 )    /* DDCAPS_3D */
        return 1;
    if ( dd_EnumCounter_6D2700 != *boardIndex )
    {
        ++dd_EnumCounter_6D2700;
        return 1;
    }
    if ( lpGUID )
    {
        dd_SelectedGUID_72B58C = *lpGUID;
        dd_HasGUID_72B59C      = 1;
    }
    else
    {
        dd_HasGUID_72B59C = 0;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  dd_ShutdownDirectDraw_5814E0                                       */
/* ------------------------------------------------------------------ */

void dd_ShutdownDirectDraw_5814E0(void)
{
    if ( d3d_DirectDraw4_72B588 )
        d3d_DirectDraw4_72B588->lpVtbl->Release(d3d_DirectDraw4_72B588);
    if ( dd_UnusedInterface_72B584 )
        dd_UnusedInterface_72B584->lpVtbl->Release(dd_UnusedInterface_72B584);
    if ( dd_DirectDraw_72B580 )
        dd_DirectDraw_72B580->lpVtbl->Release(dd_DirectDraw_72B580);
}

