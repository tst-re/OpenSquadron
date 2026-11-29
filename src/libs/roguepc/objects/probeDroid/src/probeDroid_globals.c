/**
 * @file probeDroid_globals.c
 * @brief probeDroid.lib-owned data: the instance vtable-pad float, the HOB
 *        model-name literal, and assertion source-file + condition strings.
 *
 * Faithful 1:1 port of ProbeDroid.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\ProbeDroid.c). String contents
 * recovered from the shipped EXE .rdata at the labelled virtual addresses;
 * assertion-condition texts (empty in the pseudocode export) are reconstructed
 * from the symbol names.
 */

#include <stdint.h>
#include "internal/probeDroid_internal.h"

/* ================================================================== */
/*  Instance vtable-pad slot                                          */
/* ================================================================== */

/* Reserved instance-vtable pad slot assigned to object_instance_hdr::
   lodDepths on INIT (vars->inst->header.lodDepths = &unk_5FE98C).
   Original bytes at 0x5FE98C == IEEE-754 5.4f. */
uint8_t unk_5FE98C[4] = { 0xCD, 0xCC, 0xAC, 0x40 };

/* ================================================================== */
/*  HOB model-name literal                                            */
/* ================================================================== */

char PROBE_DROID_5FE9D0[] = "probe_droid";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char PROBE_DROID_C_5FE990[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ProbeDroid.c";
char PROBE_DROID_C_5FE9DC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ProbeDroid.c";

/* Condition texts reconstructed from symbol names (export bytes empty). */
char DROID_NEQ_NULL_5FE9C4[]      = "droid!=NULL";
char DROID_INST_NEQ_NULL_5FEA10[] = "droid->inst != NULL";
