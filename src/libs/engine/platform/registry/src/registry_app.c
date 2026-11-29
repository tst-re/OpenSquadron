/**
 * @file registry_app.c
 * @brief App-bootstrap registry helpers ported from the binary at
 *        @c 0x4D9F40 / @c 0x4DA085 (with an HKCU fallback, see below).
 *
 * Both bodies open / create the same 4-nested-key path
 * @c HKLM\Software\LucasArts Entertainment Company LLC\Rogue Squadron\v1.0
 * with hardcoded segment strings (the INSANE LecShare module at
 * @c 0x552420 carries its own configurable copies; these are the
 * pre-LecShare app-bootstrap mirrors).
 *
 * The 4 @c lpClass uninitialised BSS slots at @c 0x652FF0..0x652FFC
 * are reproduced as file-scope statics. Their contents are never
 * written by the binary -- @c RegCreateKeyExA accepts NULL or
 * any pointer for @c lpClass and ignores the contents on existing
 * keys; the binary's choice of "uninitialised BSS" was a
 * compiler artefact, preserved here for behavioural fidelity.
 *
 * Original source file: app-bootstrap section of the monolith.
 */

#include "registry/registry_app.h"

/* ------------------------------------------------------------------ */
/*  Registry root -- environmental concession                          */
/* ------------------------------------------------------------------ */

/* The binary opens/creates its key tree under HKEY_LOCAL_MACHINE: the 1998
 * Win9x target had no per-user ACLs, so HKLM was freely writable. On
 * Windows 2000+/NT it is not, and without elevation RegCreateKeyExA fails --
 * the key is never created and persisted values never survive. That matters
 * for "CurrentPlayer", the active player index the login menu reads to
 * auto-select a saved player and slide the button panels open.
 *
 * So HKLM is tried first and HKCU is the fallback: faithful when the process
 * has the rights, working when it does not. The sub-path and the value names
 * are identical under either root -- only the hive differs.
 *
 * Whichever root first satisfies an operation is remembered for the rest of
 * the process, so a later read cannot answer from a stale HKLM key after a
 * write has landed in HKCU. */
static const HKEY registry_RootCandidates[2] = {
    HKEY_LOCAL_MACHINE,
    HKEY_CURRENT_USER
};
#define REGISTRY_ROOT_COUNT 2

/* Index into registry_RootCandidates, or -1 while unresolved. */
static int registry_ResolvedRootIdx = -1;

/* ------------------------------------------------------------------ */
/*  Path globals                                                       */
/* ------------------------------------------------------------------ */

/* Hard-coded path segments. Original addresses 0x602B30 / 0x602B98 /
 * 0x602C00 / 0x602C68; preserved as compile-time constants here
 * (the binary stored them in rdata; storage class is irrelevant for
 * the C port). Names match the original uppercase string-literal globals
 * (they are intentionally not renamed). */
static CHAR SOFTWARE_602B30[]                          = "Software";
static CHAR LUCASARTS_ENTERTAINMENT_COMPANY_LLC_602B98[] =
    "LucasArts Entertainment Company LLC";
static CHAR ROGUE_SQUADRON_602C00[]                    = "Rogue Squadron";
static CHAR V1_0_602C68[]                              = "v1.0";

/* ------------------------------------------------------------------ */
/*  RegCreateKeyExA lpClass slots (BSS @ 0x652FF0..0x652FFC)            */
/* ------------------------------------------------------------------ */

/* All four are preserved as 4-byte / 8-byte BSS buffers per the
 * decompiler recon. Contents are never written; they exist purely so the
 * @c RegCreateKeyExA @c lpClass argument has a valid (if zero-
 * initialised) pointer. Original behaviour preserved -- a NULL
 * could legitimately replace these in a cleanup pass, but matching
 * the binary keeps the reverse-engineering audit trail clean. */
static CHAR registry_Class_652FF0[4];
static CHAR registry_byte_652FF4[4];
static CHAR registry_byte_652FF8[4];
static CHAR registry_byte_652FFC[8];

/* ------------------------------------------------------------------ */
/*  registry_ReadAppValue_4D9F40                                       */
/* ------------------------------------------------------------------ */

char __cdecl registry_ReadAppValue_4D9F40(
    LPBYTE  data,
    LPCSTR  valueName,
    int     maxSize)
{
    HKEY    hSoftware  = NULL;
    HKEY    hCompany   = NULL;
    HKEY    hProduct   = NULL;
    HKEY    hVersion   = NULL;
    DWORD   cbData;
    LSTATUS status;
    int     rootIdx;
    int     firstIdx;
    int     found = 0;
    char    result = 0;

    if (data == NULL || valueName == NULL) {
        return (char)-1;
    }

    /* Once a root has answered, stay on it; otherwise probe HKLM then HKCU. */
    firstIdx = (registry_ResolvedRootIdx >= 0) ? registry_ResolvedRootIdx : 0;

    for (rootIdx = firstIdx; rootIdx < REGISTRY_ROOT_COUNT && !found; ++rootIdx) {
        hSoftware = NULL;
        hCompany  = NULL;
        hProduct  = NULL;
        hVersion  = NULL;
        cbData    = (DWORD)maxSize;

        status = RegOpenKeyExA(
            registry_RootCandidates[rootIdx],
            SOFTWARE_602B30,
            0,
            KEY_READ,
            &hSoftware);
        if (status == ERROR_SUCCESS) {
            status = RegOpenKeyExA(
                hSoftware,
                LUCASARTS_ENTERTAINMENT_COMPANY_LLC_602B98,
                0,
                KEY_READ,
                &hCompany);
            if (status == ERROR_SUCCESS) {
                status = RegOpenKeyExA(
                    hCompany,
                    ROGUE_SQUADRON_602C00,
                    0,
                    KEY_READ,
                    &hProduct);
                if (status == ERROR_SUCCESS) {
                    status = RegOpenKeyExA(
                        hProduct,
                        V1_0_602C68,
                        0,
                        KEY_READ,
                        &hVersion);
                    if (status == ERROR_SUCCESS) {
                        if (RegQueryValueExA(
                                hVersion,
                                valueName,
                                NULL,
                                NULL,
                                data,
                                &cbData) == ERROR_SUCCESS) {
                            found = 1;
                            registry_ResolvedRootIdx = rootIdx;
                        }
                        result = (found == 0 || cbData == 0) ? 1 : 0;
                    }
                    if (hVersion != NULL) {
                        RegCloseKey(hVersion);
                    }
                }
                if (hProduct != NULL) {
                    RegCloseKey(hProduct);
                }
            }
            if (hCompany != NULL) {
                RegCloseKey(hCompany);
            }
        }
        if (hSoftware != NULL) {
            RegCloseKey(hSoftware);
        }

        /* A pinned root that fails is not a reason to read the other one --
         * that is exactly the stale-value case the pinning exists to stop. */
        if (registry_ResolvedRootIdx >= 0 && !found) {
            break;
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  registry_WriteAppValue_4DA085                                      */
/* ------------------------------------------------------------------ */

int __cdecl registry_WriteAppValue_4DA085(
    BYTE   *data,
    LPCSTR  valueName,
    DWORD   size)
{
    HKEY    hSoftware    = NULL;
    HKEY    hCompany     = NULL;
    HKEY    hProduct     = NULL;
    HKEY    hVersion     = NULL;
    DWORD   dwDisposition;
    LSTATUS status = ERROR_SUCCESS;
    int     rootIdx;
    int     firstIdx;
    int     wrote = 0;

    if (valueName == NULL) {
        return -1;
    }

    /* HKLM first (what the binary does), HKCU when it is not writable. */
    firstIdx = (registry_ResolvedRootIdx >= 0) ? registry_ResolvedRootIdx : 0;

    for (rootIdx = firstIdx; rootIdx < REGISTRY_ROOT_COUNT && !wrote; ++rootIdx) {
        hSoftware = NULL;
        hCompany  = NULL;
        hProduct  = NULL;
        hVersion  = NULL;

        /* KEY_ALL_ACCESS = 0xF003F per the binary's literal. */
        status = RegCreateKeyExA(
            registry_RootCandidates[rootIdx],
            SOFTWARE_602B30,
            0,
            registry_Class_652FF0,
            0,
            KEY_ALL_ACCESS,
            NULL,
            &hSoftware,
            &dwDisposition);
        if (status == ERROR_SUCCESS) {
            status = RegCreateKeyExA(
                hSoftware,
                LUCASARTS_ENTERTAINMENT_COMPANY_LLC_602B98,
                0,
                registry_byte_652FF4,
                0,
                KEY_ALL_ACCESS,
                NULL,
                &hCompany,
                &dwDisposition);
            if (status == ERROR_SUCCESS) {
                status = RegCreateKeyExA(
                    hCompany,
                    ROGUE_SQUADRON_602C00,
                    0,
                    registry_byte_652FF8,
                    0,
                    KEY_ALL_ACCESS,
                    NULL,
                    &hProduct,
                    &dwDisposition);
                if (status == ERROR_SUCCESS) {
                    status = RegCreateKeyExA(
                        hProduct,
                        V1_0_602C68,
                        0,
                        registry_byte_652FFC,
                        0,
                        KEY_ALL_ACCESS,
                        NULL,
                        &hVersion,
                        &dwDisposition);
                    if (status == ERROR_SUCCESS) {
                        if (RegSetValueExA(
                                hVersion,
                                valueName,
                                0,
                                REG_DWORD,
                                data,
                                size) == ERROR_SUCCESS) {
                            wrote = 1;
                            registry_ResolvedRootIdx = rootIdx;
                        }
                    }
                    if (hVersion != NULL) {
                        RegCloseKey(hVersion);
                    }
                }
                if (hProduct != NULL) {
                    RegCloseKey(hProduct);
                }
            }
            if (hCompany != NULL) {
                RegCloseKey(hCompany);
            }
        }
        if (hSoftware != NULL) {
            RegCloseKey(hSoftware);
        }
    }

    return -(status != ERROR_SUCCESS);
}
