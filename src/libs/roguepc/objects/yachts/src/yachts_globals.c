/**
 * @file yachts_globals.c
 * @brief yachts.lib-owned data: the INIT-mode-B spline start-node marker
 *        literal and assertion-message strings.
 *
 * Faithful 1:1 port of Yachts.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\Yachts.c). String contents
 * recovered from the shipped EXE .rdata at the labelled virtual addresses.
 */

#include <stdint.h>
#include "internal/yachts_internal.h"

/* ================================================================== */
/*  Spline start-node marker literal                                  */
/* ================================================================== */

/** @brief Marker byte compared against the spline start-node name (INIT-mode-B fallback path). Original: asc_601A08. */
const char yachts_SplineStartMarker_601A08[2] = "-";

/* ================================================================== */
/*  Assertion source-file + condition-message constants                */
/* ================================================================== */

char YACHTS_C_6019CC[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Yachts.c";
char YACHTS_C_601A0C[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Yachts.c";
char YACHTS_C_601A50[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Yachts.c";

char OBJ_DATA_6019FC[]              = "obj->data";
char YACHT_INST_NEQ_NULL_601A3C[]   = "yacht->inst != NULL";
char SPLINE_NEQ_NULL_601A80[]       = "Spline != NULL";
