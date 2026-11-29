/**
 * @file game_fontpres_data.c
 * @brief The four built-in SWE editor-font PRes atlases (game_FontPres0..3).
 *
 * The bytes are not stored in the repository: the build generates them from the
 * user's own game executable (.data at 0x61A648 / 0x61EE50 / 0x6240A0 / 0x629B60,
 * see src/ExeData.targets) into the git-ignored game_FontPres*_*.inc files. Each
 * is a full embedded PRes font sheet (a big-endian 0x422-byte header [10-byte
 * magic+reserved, u16 width, u16 height, u32 uncompressed-size, u32
 * decoded-byte-count, 6-byte reserved, 256-entry palette] followed by an RLE
 * pixel stream, decoded by pageres_OpenPres_50AF0F -> rle_DecodeBytes_550B80).
 *
 * swe_SetupDisplay_5081D0 loads these four atlases into swe_EditorFont_6B062C
 * via insane_Text->LoadFontList_55351D, then hands the font to
 * the gui via insane_Gui->SetFont (gui_SetFont_556BAE), which seeds
 * gui_CharHeight_72B528 from the font's line height. Without the real atlases
 * the gui falls back to gui_CharHeight=5 and renders no glyphs -- the config
 * menu's text + menu-bar/panel titles come up blank. Restoring the full blobs
 * (same technique as pageres_fontdata.c / PRES_62DF68) makes the editor font
 * load exactly as the binary does.
 *
 * Extents derived by simulating the RLE decoder (rle_ReadByte_550BD7) over the
 * live EXE bytes until it emitted the header's decoded-byte count, then
 * extent = 0x422 (header) + RLE-input-consumed -- the same method that
 * validated PRES_62DF68 (18435 bytes). Per-atlas (sheet WxH, decoded bytes):
 *   game_FontPres0_61A648: 18435 bytes  (640x64,  decoded 40960)
 *   game_FontPres1_61EE50: 21067 bytes  (640x58,  decoded 37120)
 *   game_FontPres2_6240A0: 23227 bytes  (640x480, decoded 307200)
 *   game_FontPres3_629B60: 12044 bytes  (360x66,  decoded 23760)
 *
 * Original .data symbols: game_FontPres0_61A648..game_FontPres3_629B60.
 */


unsigned char game_FontPres0_61A648[18435] = {
#include "game_FontPres0_61A648.inc"
};


unsigned char game_FontPres1_61EE50[21067] = {
#include "game_FontPres1_61EE50.inc"
};


unsigned char game_FontPres2_6240A0[23227] = {
#include "game_FontPres2_6240A0.inc"
};


unsigned char game_FontPres3_629B60[12044] = {
#include "game_FontPres3_629B60.inc"
};

