/**
 * @file sobj_globals.c
 * @brief Definitions of the swe_object instance-model globals and the
 *        Object.c string literals shared by the sobj_*.c translation units.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Object.c
 */

#include "swe/sobj.h"
#include "internal/sobj_internal.h"

/* Sentinel-terminated doubly-linked list of all live instances. */
struct list_head sobj_list_7085F0;

/* Registry of SCROBJECT type drivers (filled by sobj_InitObjects_4EC7E6). */
struct sobj_entry sobj_ObjectEntries_6596F0[20];
int               sobj_ObjectCount_659988;
int               sobj_InstanceCount_659984;
int               sobj_ObjectChars_6597E8[20];
char             *sobj_ObjectNames_659930[20];

/* Instance whose script is being run / hilited instance. */
struct sobj_instance *sobj_CurrentInstance_65998C;
struct sobj_instance *sobj_HiliteInstance_659990;

/* Non-zero while an OBJLIST is parsed: suppresses the explanation-line update. */
int sobj_BatchMode_659994;

/* Set through the obj_ObjectSetVal sentinel call; enables obj_ObjectFind miss logging. */
int sobj_VerboseLogging_659998;

/* 0 = sobj_EvaluateAll_4EED39 runs the editor input pass before evaluating. */
int sobj_InputStateValid_65999C;

/* "FOUND OBJECT!!!" after an obj_ObjectFind hit, the searched name after a miss. */
char sobj_LastSearchName_659680[100];

/* Object.c string literals (writable .data in the binary). */
char OBJECT_C_60E35C[39]          = "D:\\Scoundrel\\Code\\Fett\\source\\Object.c";
char OBJECT_C_60E3AC[39]          = "D:\\Scoundrel\\Code\\Fett\\source\\Object.c";
char OBJECT_C_60E40C[39]          = "D:\\Scoundrel\\Code\\Fett\\source\\Object.c";
char sobj_str_ObjectC3_60E458[39] = "D:\\Scoundrel\\Code\\Fett\\source\\Object.c";
char OBJECT_C_60E4A0[39]          = "D:\\Scoundrel\\Code\\Fett\\source\\Object.c";
char OBJECT_C_60E510[39]          = "D:\\Scoundrel\\Code\\Fett\\source\\Object.c";
char OBJECT_C_60E58C[39]          = "D:\\Scoundrel\\Code\\Fett\\source\\Object.c";
char OBJECT_C_60E630[39]          = "D:\\Scoundrel\\Code\\Fett\\source\\Object.c";
char SCROBJECT_60E344[10]         = "SCROBJECT";
char SCROBJECT_60E350[10]         = "SCROBJECT";
char SCROBJECT_60E3A0[10]         = "SCROBJECT";
char FOUND_OBJECT_60E800[16]      = "FOUND OBJECT!!!";
char HITPOLY_S_60E8C8[13]         = "HITPOLY (%s)";
