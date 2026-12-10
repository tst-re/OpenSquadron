/**
 * @file sfld.c
 * @brief SFLD -- the FIELD (text-input) SCROBJECT type driver. The whole
 *        driver: the module-init + the 19-slot vtable, the metadata/lifecycle
 *        path (Query / Create / Destroy / Load / Save), the content path
 *        (Refresh / Interpolate / Render / Modify + the edit-window
 *        callback), the editor slot EditProperties (a stub in the playable
 *        build) and the property accessors.
 *
 * Original source file: Fett\source\O_field.c
 */

#include <stdint.h>  /* intptr_t */
#include <stdio.h>   /* sscanf */
#include <string.h>  /* memset, strcat */

#include "sfld/sfld.h"
#include "lecshare/log.h"     /* lec_LogMessage_550950 */
#include "insane/memory.h"    /* insane_Memory_708658 */
#include "insane/stdfile.h"   /* insane_File_708644 */
#include "insane/services.h"  /* insane_Gui_708640 */
#include "dirtyrect/dirtyrect.h"    /* dirtyrect_AddRectMerge_50309C */

_Static_assert(sizeof(struct sfld_instance) == 500, "sfld_instance must be 500 bytes");

/* ------------------------------------------------------------------ */
/*  String-literal constants (O_field.c .rdata).                       */
/* ------------------------------------------------------------------ */

static char       LECMODULE_SWE_STRING_6151EC[] = "LECMODULE=swe_string";
static char       SCROBJECT_STRING_615204[]     = "SCROBJECT=string";
static char       SCROBJECT_STRING_615218[]     = "SCROBJECT=string";    /* writable: UnregisterService strips in place */
static char       LECMODULE_SWE_STRING_61522C[] = "LECMODULE=swe_string"; /* writable: UnregisterService strips in place */

static const char asc_615244[] = "f";   /* charId */
static char FIELD_615248[]      = "Field";
static char FIELD_SCREEN_OBJECT_SHORT_DESCRIPTION_615250[] = "Field Screen Object (Short description)";
static char FIELD_SCREEN_OBJECT_LONG_DESCRIPTION_615278[]  = "Field Screen Object (Long description)";
static char FELD_6152A0[]       = "FELD";
static char FIELD_6152A8[]      = "Field";

static const char O_FIELD_C_6152B0[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_field.c";
static const char O_FIELD_C_6152D8[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_field.c";
static const char O_FIELD_C_615320[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_field.c";
static const char O_FIELD_C_615368[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_field.c";


/* Save() format + indent strings. One indent unit is a single space. */
static const char asc_61539C[]     = " ";                 /* one indent unit               */
static const char SFELD_6153A0[]   = "%sFELD\n";          /* save header line              */
static const char S_LX_D_D_6153A8[] = "%s   %lx %d %d\n"; /* flags maxCharCount field_1E8  */
static const char S_6153B8[]       = "%s   \n";           /* empty line                    */
static const char S_6153C0[]       = "%s   \n";           /* empty line                    */

/* Empty strings (.bss). */
static char sfld_str_Empty_67026C[4];      /* Query default                     */
static char sfld_EmptyString_670270[8];    /* TextInput initial text            */

/* ------------------------------------------------------------------ */
/*  Module globals (O_field.c .data / .bss).                           */
/* ------------------------------------------------------------------ */

struct lec_share *sfld_Share_670198;
void             *sfld_Config_670268;

static char sfld_LineBuffer_6701A0[200];   /* file read-line scratch */

struct lec_module_vtable sfld_ModuleVtable_615190 = {
    &sfld_Init_4FBFD0,
    &sfld_Shutdown_4FC011,
    &sfld_Startup_4FC037,
    &sfld_Cleanup_4FC03E,
};

/* The slots take the generic struct sobj_instance; the definitions take this
 * driver's struct sfld_instance (or fewer arguments than the callers push), so
 * those entries are cast to the slot type. All slots are cdecl: the caller
 * pushes and pops every argument, extra trailing arguments are not read. */
struct scrobject_vtable sfld_ObjectVtable_6151A0 = {
    &sfld_Query_4FC043,
    (int (__cdecl *)(void **))&sfld_Create_4FC0A8,
    (int (__cdecl *)(void **))&sfld_Destroy_4FC116,
    (int (__cdecl *)(void *, struct sobj_instance *))&sfld_Load_4FC1B2,
    (int (__cdecl *)(void *, struct sobj_instance *, int))&sfld_Save_4FC252,
    &sfld_ObjCleanup_4FC313,
    &sfld_Finalize_4FC318,
    (void (__cdecl *)(struct sobj_instance *))&sfld_PostLoad_4FC31D,
    (int (__cdecl *)(struct sobj_instance *, int))&sfld_Refresh_4FC32B,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sfld_Interpolate_4FC367,
    (int (__cdecl *)(struct sobj_instance *, struct insane_bitmap *, struct rect_xywh *, int, int))&sfld_Render_4FC39D,
    (int (__cdecl *)(struct sobj_instance *))&sfld_Modify_4FC4C5,
    (int (__cdecl *)(struct sobj_instance *))&sfld_EditProperties_4FC4D8,
    (int (__cdecl *)(struct sobj_instance *))&sfld_ImportFile_4FC534,
    (void (__cdecl *)(struct sobj_instance *))&sfld_Export_4FC539,
    (int (__cdecl *)(struct sobj_instance *, int, int *, int *, int, int, int))&sfld_DragOverride_4FC53E,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sfld_OnClick_4FC545,
    (int (__cdecl *)(struct sobj_instance *, int, char *, char *, int, int))&sfld_SetProperty_4FC54C,
    (int (__cdecl *)(struct sobj_instance *, int, void *, void *, void *, void *))&sfld_GetProperty_4FC564,
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl sfld_Init_4FBFD0(struct lec_share *share, void *param)
{
    sfld_Share_670198 = share;
    sfld_Config_670268 = param;
    share->RegisterService_50BB16((char *)LECMODULE_SWE_STRING_6151EC, &sfld_ModuleVtable_615190);
    sfld_Share_670198->RegisterService_50BB16((char *)SCROBJECT_STRING_615204, &sfld_ObjectVtable_6151A0);
    return 0;
}

int sfld_Shutdown_4FC011(void)
{
    sfld_Share_670198->UnregisterService_50BBDE((char *)SCROBJECT_STRING_615218);
    return sfld_Share_670198->UnregisterService_50BBDE((char *)LECMODULE_SWE_STRING_61522C);
}

int sfld_Startup_4FC037(void)
{
    return 0;
}

void sfld_Cleanup_4FC03E(void)
{
}

/* ------------------------------------------------------------------ */
/*  Metadata + instance lifecycle.                                     */
/* ------------------------------------------------------------------ */

char *__cdecl sfld_Query_4FC043(int cmd)
{
    char *result;

    switch ( cmd )
    {
        case 0:  result = FIELD_615248; break;
        case 1:  result = FIELD_SCREEN_OBJECT_SHORT_DESCRIPTION_615250; break;
        case 2:  result = FIELD_SCREEN_OBJECT_LONG_DESCRIPTION_615278; break;
        case 3:  result = FELD_6152A0; break;
        case 4:  result = FIELD_6152A8; break;
        case 5:  result = (char *)asc_615244; break;
        default: result = sfld_str_Empty_67026C; break;
    }
    return result;
}

int __cdecl sfld_Create_4FC0A8(struct sfld_instance **outInstance)
{
    struct sfld_instance *field;

    *outInstance = insane_Memory_708658->Alloc_55032D(500, O_FIELD_C_6152B0, 170);
    if ( *outInstance == 0 )
        return (*outInstance != 0) - 1;
    field = *outInstance;
    memset(*outInstance, 0, 500);
    field->maxCharCount = 20;
    return 0;
}

int __cdecl sfld_Destroy_4FC116(struct sfld_instance **instance)
{
    int result;
    struct sfld_instance *field;

    field = *instance;
    if ( !instance )
        return lec_LogMessage_550950("%s line %d: Free Null handle.", O_FIELD_C_6152D8, 191);
    if ( !field )
        return lec_LogMessage_550950("%s line %d: Free Null object.", O_FIELD_C_615320, 192);
    if ( field->guiWindow )
        insane_Gui_708640->DestroyWindow_566ABD(&field->guiWindow);
    if ( *instance )
        insane_Memory_708658->Free_550477(*instance, O_FIELD_C_615368, 196);
    result = (int)(intptr_t)instance;
    *instance = 0;
    return result;
}

int __cdecl sfld_Load_4FC1B2(void *file, struct sfld_instance *field)
{
    insane_File_708644->ReadLine_51D467(file, sfld_LineBuffer_6701A0, 199);
    insane_File_708644->ReadLine_51D467(file, sfld_LineBuffer_6701A0, 199);
    sscanf(sfld_LineBuffer_6701A0, "%lx %d %d", &field->flags, &field->maxCharCount, &field->field_1E8);
    insane_File_708644->ReadLine_51D467(file, sfld_LineBuffer_6701A0, 79);
    insane_File_708644->ReadLine_51D467(file, sfld_LineBuffer_6701A0, 79);
    return 0;
}

int __cdecl sfld_Save_4FC252(void *file, struct sfld_instance *field, int indent)
{
    int i;
    char indentStr[80];
    struct sfld_instance *self;

    self = field;
    indentStr[0] = 0;
    for ( i = 0; i < indent; ++i )
        strcat(indentStr, asc_61539C);
    insane_File_708644->Printf_51D50C(file, (char *)SFELD_6153A0, indentStr);
    insane_File_708644->Printf_51D50C(file, (char *)S_LX_D_D_6153A8, indentStr,
                                      self->flags, self->maxCharCount, self->field_1E8);
    insane_File_708644->Printf_51D50C(file, (char *)S_6153B8, indentStr);
    insane_File_708644->Printf_51D50C(file, (char *)S_6153C0, indentStr);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Lifecycle no-ops (empty bodies in the binary).                     */
/* ------------------------------------------------------------------ */

void sfld_ObjCleanup_4FC313(void)
{
}

void sfld_Finalize_4FC318(void)
{
}

void __cdecl sfld_PostLoad_4FC31D(struct sfld_instance *field)
{
    (void)field;
}

/* ------------------------------------------------------------------ */
/*  Content path.                                                      */
/* ------------------------------------------------------------------ */

int __cdecl sfld_Refresh_4FC32B(struct sfld_instance *field)
{
    int result;

    result = (int)(intptr_t)field;
    if ( field->guiWindow )
        result = insane_Gui_708640->DestroyWindow_566ABD(&field->guiWindow);
    field->dirtyFlag = 0;
    return result;
}

int __cdecl sfld_Interpolate_4FC367(struct sfld_instance *field)
{
    int result;

    result = (int)(intptr_t)field;
    if ( !field->dirtyFlag )
    {
        dirtyrect_AddRectMerge_50309C(&field->base.rect);
        result = (int)(intptr_t)field;
        field->dirtyFlag = 1;
    }
    return result;
}

int __cdecl sfld_Render_4FC39D(struct sfld_instance *field,
                               struct insane_bitmap *bitmap, struct rect_xywh *clipRect)
{
    int ret;
    struct rect_xywh clipped;
    struct sfld_instance *self;

    (void)bitmap;
    memset(&clipped, 0, sizeof(clipped));
    ret = (int)(intptr_t)field;
    self = field;
    if ( !clipRect || (ret = rect_IntersectRect_5507E3(&clipped, &self->base.rect, clipRect)) == 0 )
    {
        if ( self->guiWindow )
        {
            insane_Gui_708640->InvalidateRect_566EE7(self->guiWindow, &clipped, 0);
            return ret; /* the original returns the EAX residue of InvalidateRect (void) */
        }
        else
        {
            if ( self->base.rect.width > 20 )
            {
                ret = (int)(intptr_t)self;
                if ( self->base.rect.height > 20 )
                    ret = insane_Gui_708640->CreateTextInput_5614D0(
                              &self->guiWindow,
                              50,
                              0,
                              self->base.rect.x + 5,
                              self->base.rect.y + 5,
                              self->base.rect.width - 10,
                              self->base.rect.height - 10,
                              (gui_wndproc)&sfld_TextInputCallback_4FC4A2,
                              (int)(intptr_t)self,
                              0,
                              0,
                              sfld_EmptyString_670270,
                              self->maxCharCount);
            }
            if ( self->guiWindow )
                insane_Gui_708640->InvalidateRect_566EE7(self->guiWindow, 0, 0);
        }
    }
    return ret;
}

int __cdecl sfld_TextInputCallback_4FC4A2(struct gui_window *window, int msg, int submsg, struct sfld_instance *field)
{
    (void)window;
    (void)submsg;
    if ( msg == 5 )
        field->dirtyFlag = 0;
    return 0;
}

int __cdecl sfld_Modify_4FC4C5(struct sfld_instance *field)
{
    return sfld_Refresh_4FC32B(field);
}

/* ------------------------------------------------------------------ */
/*  Editor: single-value properties dialog (stub).                     */
/* ------------------------------------------------------------------ */

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl sfld_EditProperties_4FC4D8(struct sfld_instance *field)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

/* ------------------------------------------------------------------ */
/*  Trailing stubs + property accessors.                               */
/* ------------------------------------------------------------------ */

void sfld_ImportFile_4FC534(void)
{
}

void sfld_Export_4FC539(void)
{
}

int sfld_DragOverride_4FC53E(void)
{
    return 0;
}

int sfld_OnClick_4FC545(void)
{
    return 0;
}

int __cdecl sfld_SetProperty_4FC54C(struct sfld_instance *field, int propId)
{
    (void)field;
    (void)propId;
    return 0;
}

int __cdecl sfld_GetProperty_4FC564(struct sfld_instance *field, int propId, char *outBuffer)
{
    if ( propId == 1 && outBuffer && field->guiWindow && field->guiWindow->callback )
        field->guiWindow->callback(field->guiWindow, 12, 24, 0, outBuffer, 0, 0, 0);
    return 0;
}
