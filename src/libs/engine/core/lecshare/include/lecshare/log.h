#pragma once

/**
 * @file log.h
 * @brief LecShare fixed-slot message ring + default printf stub.
 *
 * The ring buffer is a 20-slot / 200-byte-per-slot array. New messages
 * written via @ref lec_LogMessage_550950 advance a write index that wraps
 * at slot 19. A separate saturation counter tops out at 19, meaning the
 * oldest message is lost silently once the ring is full (the ring has 20
 * slots but at most 19 messages stay readable).
 *
 * @ref lec_ReadMessage_5509C2 returns the oldest message still live and
 * pops it (or clears the whole ring when the caller asks).
 *
 * This mechanism is independent of GSYS's @c gsys_log_588F60. The
 * application installs @ref lec_LogMessage_550950 as the @c Printf_50C66C
 * slot of @c lec_Share_632950, so the messages printed by Startup,
 * BatchSubscribe and BatchUnsubscribe end up in this ring; it is drained by
 * @ref lec_ReadMessage_5509C2.
 *
 * Namespace prefix: lec_
 * Original module: lec (source file name not recorded in the binary)
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Default @c Printf_50C66C slot of @c lec_Share_632950.
 * @param format Ignored.
 * @return Always 0.
 * @details Returns 0 unconditionally regardless of arguments. It is the static initial value of the
 *          slot; @c lec_Initialize_50B720 replaces it when the caller supplies a printf-compatible
 *          function.
 */
int __cdecl lec_DefaultPrintf_50C66C(const char *format, ...);

/**
 * @brief Append a formatted message to the ring buffer.
 * @param format printf-style format string.
 * @param ... Format arguments.
 * @return Number of characters written into the slot (vsprintf return).
 * @details The message is formatted via @c vsprintf into the current write slot. There is no length
 *          check: the output must stay below 200 bytes. After the write the write index advances
 *          (wrapping 19 -> 0) and the saturation counter is incremented as long as it is below 19. Not
 *          thread-safe: there is no lock.
 */
int lec_LogMessage_550950(char *format, ...);

/**
 * @brief Pop the oldest buffered message, or flush the entire ring.
 * @param flushAll Non-zero to discard every pending message, 0 to pop one.
 * @return Pointer to the oldest message, or NULL.
 */
char *__cdecl lec_ReadMessage_5509C2(int flushAll);

#ifdef __cplusplus
}
#endif
