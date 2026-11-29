#pragma once

/**
 * @file rle.h
 * @brief The byte-oriented RLE codec used by PRes sheets, the image bank and
 *        the Blocky16 codec types 5 and 8.
 *
 * Stream format (run header byte h):
 *   - count = (h >> 1) + 1 (1..128);
 *   - h & 1 == 0: raw run, @c count literal bytes follow;
 *   - h & 1 == 1: fill run, one byte follows and is repeated @c count times.
 * The stream has no end marker; the reader must know the output size.
 *
 * Two objects of the original link carry the codec: the decoder
 * (@ref rle_DecodeBytes_550B80, @ref rle_Init_550BBB, @ref rle_Finish_550BD2,
 * @ref rle_ReadByte_550BD7) and the encoder (@ref rle_Compress_5BACF0,
 * @ref rle_Init_5BAD44, @ref rle_Flush_5BAD6E, @ref rle_EncodeByte_5BADC6).
 * Neither object has a tracking string, so both source names are unknown.
 * Both live in pageres.lib (src/pageres_rle.c).
 *
 * Namespace prefix: rle_
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Decoder                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Decodes @p size bytes of the RLE stream at @p src into @p dst.
 * @param dst Output buffer (@p size bytes).
 * @param src RLE stream.
 * @param size Number of output bytes.
 * @details Runs rle_Init_550BBB, then rle_ReadByte_550BD7 once per output byte, then rle_Finish_550BD2.
 *          The input is not bounded.
 */
void __cdecl rle_DecodeBytes_550B80(unsigned char *dst, const unsigned char *src, int size);

/**
 * @brief Starts a decode session: source cursor = @p src, state 2 (the next rle_ReadByte_550BD7 reads a
 *        run header).
 * @param src RLE stream.
 */
void __cdecl rle_Init_550BBB(const unsigned char *src);

/**
 * @brief Ends a decode session; the body is empty.
 */
void __cdecl rle_Finish_550BD2(void);

/**
 * @brief Returns the next decoded byte of the stream started by rle_Init_550BBB.
 * @return The decoded byte.
 */
char __cdecl rle_ReadByte_550BD7(void);

/* ------------------------------------------------------------------ */
/*  Encoder                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Compresses @p srcSize bytes from @p src into @p dst (the format read by rle_ReadByte_550BD7).
 * @param dst Output buffer.
 * @param src Input data.
 * @param srcSize Input size in bytes.
 * @param maxDst Output limit in bytes; the callers pass the input size, so data that does not shrink
 *       fails.
 * @return Compressed size in bytes, or 0 when the output limit was hit (also 0 for an empty input).
 * @details Uses module-global encoder state, so it is not reentrant.
 */
int __cdecl rle_Compress_5BACF0(unsigned char *dst, char *src, int srcSize, int maxDst);

/**
 * @brief Resets the RLE encoder: output cursor = @p dst, limit = @p maxDst.
 * @param dst Output buffer.
 * @param maxDst Output limit in bytes.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl rle_Init_5BAD44(unsigned char *dst, int maxDst);

/**
 * @brief Finishes the encoder output (writes a single pending byte as a raw run of length 1).
 * @return Total compressed size, or 0 if the pending byte does not fit.
 */
int __cdecl rle_Flush_5BAD6E(void);

/**
 * @brief Feeds one input byte through the encoder state machine.
 * @param b Input byte.
 * @return 0 on success, -1 if the output limit would be exceeded.
 */
int __cdecl rle_EncodeByte_5BADC6(unsigned char b);

#ifdef __cplusplus
}
#endif
