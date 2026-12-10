/**
 * @file game_swe_database.c
 * @brief The SWE "Use Database" picker (Gui.c), compiled into game.lib.
 *
 * Called by database.lib (database.c) and by the SCROLL / TEXT object
 * drivers' Modify paths (sscr.c / stxt.c); its own translation unit keeps the
 * database and list-dialog dependencies out of consumers that do not need them.
 *
 * Original source file: Fett\source\Gui.c.
 */

#include "game/menu_app.h"
#include "database/database.h"  /* database_Open / RecordCount / SeekLine / FieldCount / Close, CSV filter */
#include "insane/services.h"    /* insane_Gui_708640 */
#include "swe/swe_scripts.h"    /* swe_dbHandle_6B0578, swe_ReadDbString_5086E5, swe_ReadDbField_508752 */

/* .rdata. */
static char F02_USE_DATABASE_62D348[]           = "^f02Use Database...";
static char F02_CHOOSE_DATABASE_RECORD_62D35C[] = "^f02Choose Database Record...";
static char F02_CHOOSE_DATABASE_FIELD_62D37C[]  = "^f02Choose Database Field...";

int __cdecl swe_UpdateDatabasePath_5085A3(char *basePath, char *fileName, int *recordIndex, int *fieldIndex)
{
    int                     count;
    int                     selection;
    struct database_handle *handle;

    if (insane_Gui_708640->FileDialog_55AF00(0, F02_USE_DATABASE_62D348, basePath, fileName,
                                             &database_CsvFileFilter_62CA70, basePath, fileName))
        return -1;
    handle = database_Open_504158(basePath, fileName);
    if (handle) {
        count = database_RecordCount_504B3F(handle);
        swe_dbHandle_6B0578 = handle;
        if (recordIndex)
            selection = *recordIndex;
        else
            selection = 0;
        if ((!recordIndex
             || !count
             || !insane_Gui_708640->ListDialog_5585A0(0, F02_CHOOSE_DATABASE_RECORD_62D35C, count, 1,
                                                      &selection, swe_ReadDbString_5086E5))
            && fieldIndex) {
            if (recordIndex)
                *recordIndex = selection;
            database_SeekLine_504700(handle, selection, 0);
            count = database_FieldCount_504CE6(handle);
            selection = *fieldIndex;
            if (!count
                || !insane_Gui_708640->ListDialog_5585A0(0, F02_CHOOSE_DATABASE_FIELD_62D37C, count, 1,
                                                         &selection, swe_ReadDbField_508752))
                *fieldIndex = selection;
        }
        database_Close_504529(handle);
    }
    return 0;
}
