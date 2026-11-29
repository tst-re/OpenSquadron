/**
 * @file game_state_block.c
 * @brief BSS storage for @ref game_State_658DF0 plus the cross-namespace
 *        globals consumed by the M12.5b script-builtin wrappers.
 *
 * The binary places these globals at fixed RVAs across @c .data /
 * @c .bss; the OpenSquadron port keeps each address suffix in the
 * symbol name but lets the linker pick a physical placement (the
 * link-by-name model means the original RVA is documentation, not
 * a runtime constraint).
 *
 * Initialisers preserved verbatim from the binary's @c .data section:
 *   - @c game_KeyboardActive_60DB24 = 1
 *   - @c game_FileQueueHead_60DB18 / Newest_60DB1C / Highest_60DB20 = -1
 *   - @c game_VDeviceDirty_60359C  = 1 (the first game_GetVDEVICE_4DBB95 call
 *                                   reads the registry value)
 *
 * Other globals default to zero (.bss) -- the C language guarantees
 * matches the binary's runtime initial state.
 *
 * Original source files: game.c (state struct + state-machine globals),
 *                        gfx.c (DisplayModeTable -- sentinel-terminated).
 */

#include "game/state.h"
#include "game/level_state.h"   /* game_level_state (game_LevelState_704220) */

/* Forward decl only -- game_GfxDeviceList_704CD8 is just a pointer, so the full
 * hal_device_list layout is not needed here (and hal/include is not on the
 * include path of the former swe.dll editor wrapper). Consumers include hal/types.h. */
struct hal_device_list;

/* ------------------------------------------------------------------ */
/*  game-engine state                                                  */
/* ------------------------------------------------------------------ */

struct game_state game_State_658DF0;

/* ------------------------------------------------------------------ */
/*  Pause + input state-machine                                        */
/* ------------------------------------------------------------------ */

int  game_PauseState_653004;
/* .data 1 (0x60DB24): the first WhichController call keeps the joystick
 * undecided until it moves. */
int  game_KeyboardActive_60DB24 = 1;

/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
struct game_prev_input_state game_PrevInputState_659650 = { 0 };

/* ------------------------------------------------------------------ */
/*  File-open queue (ViewForward/Backward/Goto + GetPrev/GetNext).     */
/* ------------------------------------------------------------------ */

/* .data -1 (0x60DB18..0x60DB20): the first push lands in slot 0. */
int  game_FileQueueHead_60DB18 = -1;
int  game_FileQueueNewest_60DB1C = -1;
int  game_FileQueueHighest_60DB20 = -1;
int  game_FileQueueFloor_65964C;
char game_FileQueueNames_658A50[10][64];
int  game_FileLoadBusy_658DA4;

/* ------------------------------------------------------------------ */
/*  UI / disk-swap                                                     */
/* ------------------------------------------------------------------ */

char  game_DiskSwapMessage_619860[200] = "Please Insert Disk %d.\nPress any key to continue, ESC to quit.";

/* ------------------------------------------------------------------ */
/*  Front-end finite-state-machine signals                             */
/* ------------------------------------------------------------------ */

short         game_NextState_605464 = 1;   /* binary .data init (game.c: __int16 = 1) */
unsigned char game_PauseMenuActive_70352A;
unsigned char game_MenuLeaveRequested_703529;
unsigned char game_QuitRequested_703564;
/* Menu entry-state selector switched on by FettMain_FruteLoop_4DC09A
 * (0x704944, .bss zero; the decompiler export's 0xFF is an uninitialised-byte
 * artefact). */
/* game_MenuEntryState_704944 is game_SessionState_704940.menuEntryState (below). */

/* ------------------------------------------------------------------ */
/*  Cheat tables                                                       */
/* ------------------------------------------------------------------ */

/* game_CheatFlags_704248 is game_LevelState_704220.cheatFlags (below). */
struct game_config_data game_ConfigData_7035E0;

/* game_LevelState_704220 (the 0x704220 block) is defined in the engine/state library (state.c). */

/** @brief Player session / profile block. Original: game_SessionState
 *  (0x704940, 0x28 B, .bss). The only storage for every 0x704940..0x704967
 *  name (game_PlayerLives_704940, game_MenuEntryState_704944,
 *  title_medalCounts_70494C, ...); those names are field aliases in
 *  game/level_state.h. */
struct game_session_state game_SessionState_704940;

/* ------------------------------------------------------------------ */
/*  Front-end / explanation line                                       */
/* ------------------------------------------------------------------ */

int           game_ExplanationLineEnabled_608D8C = 1;   /* .data init 1 */

/* ------------------------------------------------------------------ */
/*  VDEVICE (registry-cached video device name).                       */
/* ------------------------------------------------------------------ */

unsigned char game_VDeviceDirty_60359C = 1;   /* .data init 1: first GetVDEVICE reads the registry */
char          game_VDeviceName_652FB0[64];

/* ------------------------------------------------------------------ */
/*  Display-mode catalog                                               */
/* ------------------------------------------------------------------ */

int                     game_NumOfferedResModes_703DBC;
uint16_t                game_OfferedResModeMask_7035CC;
/* Candidate display-mode catalogue {width, height, modeIndex}, NUL-terminated
 * by a {0,0,0} row. Static .data in the binary (0x603520); the reimpl had
 * dropped the initializer, leaving it zeroed -- so GetResModeInfo had no rows
 * to walk and the config video tab listed no resolutions. Original values. */
struct gfx_display_mode gfx_DisplayModeTable_603520[10] = {
    {  320,  200, 0 }, {  320,  240, 1 }, {  320,  400, 2 }, {  512,  384, 3 },
    {  640,  400, 4 }, {  640,  480, 5 }, {  800,  600, 6 }, { 1024,  768, 7 },
    { 1280, 1024, 8 }, {    0,    0, 0 },
};

/** @brief Active enumerated gfx device list (NULL until device enumeration).
 *  WinMain points it at the DDraw-enumerated pool after the device enum; read
 *  by game_InitFettDefaults' video-mode probe + game_RunFrontend. Defined here
 *  (not game_frontend.c) so referencing it does not pull the title.lib-
 *  dependent frontend TU into the link. Original: 0x704CD8. */
struct hal_device_list *game_GfxDeviceList_704CD8;

/* ------------------------------------------------------------------ */
/*  Config explanation-line help table                                 */
/* ------------------------------------------------------------------ */

/** @brief Last object name shown on the explanation line (skip-if-unchanged
 *  cache for game_UpdateExplanationLine_4DD0D2). Original: 0x6530C0. */
char game_LastExplanationName_6530C0[100];

/* Object-name -> help-text table for the config explanation line, walked
 * by game_UpdateExplanationLine_4DD0D2 to map the hilited control to its
 * help string. Static .data in the binary (0x6056E8); NUL-terminated by
 * the {NULL,NULL} sentinel. Original values. */
struct game_explanation_entry game_ExplanationTable_6056E8[] = {
    { "create_button", "/TXT_EXP_CREATE_BUTTON/Create a new player using the default settings." },
    { "rename_button", "/TXT_EXP_RENAME_BUTTON/Rename the selected player." },
    { "remove_button", "/TXT_EXP_REMOVE_BUTTON/Delete the selected player." },
    { "clone_button", "/TXT_EXP_CLONE_BUTTON/Create a copy of the selected player (including all settings) under a new name." },
    { "start_button", "/TXT_EXP_START_BUTTON/Start the game using the selected player." },
    { "settings_button", "/TXT_EXP_SETTINGS_BUTTON/Go to the game/hardware options menus." },
    { "roster_button", "/TXT_EXP_ROSTER_BUTTON/Return to Player Roster screen and accept all settings changes." },
    { "cancel_button", "/TXT_EXP_CANCEL_BUTTON/Cancel most recent changes made on this screen and restore its previous settings." },
    { "defaults_button", "/TXT_EXP_DEFAULTS_BUTTON/Restore these settings to their original, default configuration." },
    { "highscores_button", "/TXT_EXP_HISCORE_BUTTON/View the top Rogue Squadron players." },
    { "credits_button", "/TXT_EXP_CREDITS_BUTTON/View the game development team from a galaxy far, far away..." },
    { "bios_button", "/TXT_EXP_BIOS_BUTTON/View biographies of Rogue Squadron pilots." },
    { "quit_button", "/TXT_EXP_QUIT_BUTTON/Exit the game to the desktop." },
    { "general_button", "/TXT_EXP_GENERAL_BUTTON/Go here to adjust general game settings." },
    { "video_button", "/TXT_EXP_VIDEO_BUTTON/Go here to adjust video settings." },
    { "audio_button", "/TXT_EXP_AUDIO_BUTTON/Go here to adjust audio settings." },
    { "keyboard_button", "/TXT_EXP_KEYBOARD_BUTTON/Go here to adjust keyboard settings." },
    { "mouse_button", "/TXT_EXP_MOUSE_BUTTON/Go here to adjust mouse settings." },
    { "joystick_button", "/TXT_EXP_JOYSTICK_BUTTON/Go here to adjust joystick settings." },
    { "generalbox_3", "/TXT_EXP_GENERALBOX_3/When auto-roll is on, craft will automatically roll back to a neutral position." },
    { "generalbox_4", "/TXT_EXP_GENERALBOX_4/When auto-level is on, craft will automatically pitch back to a neutral position." },
    { "generalbox_5", "/TXT_EXP_GENERALBOX_5/Turn the targeting crosshairs on or off." },
    { "generalbox_6", "/TXT_EXP_GENERALBOX_6/Turn in-game subtitles on or off." },
    { "generalbox_7", "/TXT_EXP_GENERALBOX_7/Turn craft radar, weapon and damage displays on or off." },
    { "passcode_entry_box", "/TXT_EXP_PASSCODE_ENTRY/Click here to enter passcode." },
    { "passcode_1", "/TXT_EXP_PASSCODE_LIST/To remove a passcode: select it from the list, then press SHIFT-DELETE." },
    { "passcode_2", "/TXT_EXP_PASSCODE_LIST/To remove a passcode: select it from the list, then press SHIFT-DELETE." },
    { "passcode_3", "/TXT_EXP_PASSCODE_LIST/To remove a passcode: select it from the list, then press SHIFT-DELETE." },
    { "passcode_4", "/TXT_EXP_PASSCODE_LIST/To remove a passcode: select it from the list, then press SHIFT-DELETE." },
    { "passcode_select_box", "/TXT_EXP_PASSCODE_SELECT/Press SHIFT-DELETE to remove this passcode." },
    { "videobox_4", "/TXT_EXP_VIDEOBOX_4/Disabling may improve game-performance, but may cause minor graphics glitches." },
    { "gamma_less", "/TXT_EXP_ALL_SLIDERS_LESS/Move slider to the left." },
    { "gamma_more", "/TXT_EXP_ALL_SLIDERS_MORE/Move slider to the right." },
    { "gamma_dark", "/TXT_EXP_ALL_SLIDERS_DARK/To move with keyboard or joystick, 1st activate with ENTER or joystick-trigger." },
    { "resolution_1", "/TXT_EXP_RES_LIST/Changing your video-resolution may affect the game-performance." },
    { "resolution_2", "/TXT_EXP_RES_LIST/Changing your video-resolution may affect the game-performance." },
    { "resolution_3", "/TXT_EXP_RES_LIST/Changing your video-resolution may affect the game-performance." },
    { "resolution_4", "/TXT_EXP_RES_LIST/Changing your video-resolution may affect the game-performance." },
    { "resolution_hilite", "/TXT_EXP_RES_HILITE/This is the current video-resolution selected." },
    { "showcurrentdrivers", "/TXT_EXP_VIDEO_DEVICE/This is the video-card detected by the game." },
    { "audiobox_1", "/TXT_EXP_AUDIOBOX_1/Turning this on may decrease game-performance on some low-end configurations." },
    { "audiobox_2", "/TXT_EXP_AUDIOBOX_2/Turning this on will improve sound quality, but may decrease game-performance." },
    { "music_volume_less", "/TXT_EXP_ALL_SLIDERS_LESS/Move slider to the left." },
    { "music_volume_more", "/TXT_EXP_ALL_SLIDERS_MORE/Move slider to the right." },
    { "music_volume_off", "/TXT_EXP_MVOLUME_OFF/Turn off music." },
    { "music_volume_dark", "/TXT_EXP_ALL_SLIDERS_DARK/To move with keyboard or joystick, 1st activate with ENTER or joystick-trigger." },
    { "fx_volume_less", "/TXT_EXP_ALL_SLIDERS_LESS/Move slider to the left." },
    { "fx_volume_more", "/TXT_EXP_ALL_SLIDERS_MORE/Move slider to the right." },
    { "fx_volume_off", "/TXT_EXP_FXVOLUME_OFF/Turn off sound effects." },
    { "fx_volume_dark", "/TXT_EXP_ALL_SLIDERS_DARK/To move with keyboard or joystick, 1st activate with ENTER or joystick-trigger." },
    { "voice_volume_less", "/TXT_EXP_ALL_SLIDERS_LESS/Move slider to the left." },
    { "voice_volume_more", "/TXT_EXP_ALL_SLIDERS_MORE/Move slider to the right." },
    { "voice_volume_off", "/TXT_EXP_VVOLUME_OFF/Turn off voice." },
    { "voice_volume_dark", "/TXT_EXP_ALL_SLIDERS_DARK/To move with keyboard or joystick, 1st activate with ENTER or joystick-trigger." },
    { "goto_keyboard_1", "/TXT_EXP_GOTO_KEY_1/Show keyboard settings for general craft and camera controls." },
    { "goto_keyboard_2", "/TXT_EXP_GOTO_KEY_2/Show keyboard settings for craft's directional and firing controls." },
    { "goto_keyboard_3", "/TXT_EXP_GOTO_KEY_3/Show non-editable keyboard functions." },
    { "keybox_1", "/TXT_EXP_CRAFT_DOWN/Pitches the craft down." },
    { "keybox_2", "/TXT_EXP_CRAFT_DOWN/Pitches the craft down." },
    { "keybox_3", "/TXT_EXP_CRAFT_DOWN/Pitches the craft down." },
    { "keybox_4", "/TXT_EXP_CRAFT_LEFT/Turns the craft left." },
    { "keybox_5", "/TXT_EXP_CRAFT_LEFT/Turns the craft left." },
    { "keybox_6", "/TXT_EXP_CRAFT_LEFT/Turns the craft left." },
    { "keybox_7", "/TXT_EXP_CRAFT_UP/Pitches the craft up." },
    { "keybox_8", "/TXT_EXP_CRAFT_UP/Pitches the craft up." },
    { "keybox_9", "/TXT_EXP_CRAFT_UP/Pitches the craft up." },
    { "keybox_10", "/TXT_EXP_CRAFT_RIGHT/Turns the craft right." },
    { "keybox_11", "/TXT_EXP_CRAFT_RIGHT/Turns the craft right." },
    { "keybox_12", "/TXT_EXP_CRAFT_RIGHT/Turns the craft right." },
    { "keybox_13", "/TXT_EXP_WEAPON_PRIMARY/Fires your primary weapon." },
    { "keybox_14", "/TXT_EXP_WEAPON_PRIMARY/Fires your primary weapon." },
    { "keybox_15", "/TXT_EXP_WEAPON_PRIMARY/Fires your primary weapon." },
    { "keybox_16", "/TXT_EXP_WEAPON_SECONDARY/Fires your secondary weapon." },
    { "keybox_17", "/TXT_EXP_WEAPON_SECONDARY/Fires your secondary weapon." },
    { "keybox_18", "/TXT_EXP_WEAPON_SECONDARY/Fires your secondary weapon." },
    { "keybox_101", "/TXT_EXP_WEAPON_LINK/Switches primary weapon firing-rate and configuration (except on Speeder)." },
    { "keybox_102", "/TXT_EXP_THRUST/Increases craft speed." },
    { "keybox_103", "/TXT_EXP_BRAKE/Decreases craft speed." },
    { "keybox_104", "/TXT_EXP_BRAKE_LEFT/Decreases speed and left-turn radius (Speeder only)." },
    { "keybox_105", "/TXT_EXP_BRAKE_RIGHT/Decreases speed and right-turn radius (Speeder only)." },
    { "keybox_106", "/TXT_EXP_ROLL/While held down, allows left/right controls to roll craft instead of turning it." },
    { "keybox_107", "/TXT_EXP_SPECIAL_ACTION/Activates craft's special feature (X, V, and Y-wing only)." },
    { "keybox_108", "/TXT_EXP_CAMERA_CYCLE/Cycles to next camera view." },
    { "keybox_109", "/TXT_EXP_CAMERA_DROP/Drops a camera from your current location and switches to its viewpoint." },
    { "keybox_110", "/TXT_EXP_CAMERA_ROTATE/While held down, allows directional controls to move camera instead of craft." },
    { "keybox_111", "/TXT_EXP_CAMERA_FRONT/Switches camera to look toward the front of the craft." },
    { "keybox_112", "/TXT_EXP_CAMERA_BACK/Switches camera to look toward the back of the craft." },
    { "keybox_113", "/TXT_EXP_CAMERA_LEFT/Switches camera to look toward the left of the craft." },
    { "keybox_114", "/TXT_EXP_CAMERA_RIGHT/Switches camera to look toward the right of the craft." },
    { "keybox_201", "/TXT_EXP_PAUSEGAME/Pauses the mission and brings up the in-game pause-menu." },
    { "keybox_202", "/TXT_EXP_CAMERA_1/Switches to camera view 1." },
    { "keybox_203", "/TXT_EXP_CAMERA_2/Switches to camera view 2." },
    { "keybox_204", "/TXT_EXP_CAMERA_3/Switches to camera view 3." },
    { "keybox_205", "/TXT_EXP_CAMERA_4/Switches to camera view 4." },
    { "keybox_206", "/TXT_EXP_CAMERA_5/Switches to camera view 5." },
    { "keybox_207", "/TXT_EXP_CAMERA_6/Switches to camera view 6." },
    { "keybox_208", "/TXT_EXP_SNAPSHOT/Saves screen snapshot to the folder in which you installed Rogue Squadron." },
    { "keybox_209", "/TXT_EXP_TOGGLE_JOYSTICK/Toggles in-game joystick control on or off." },
    { "keybox_210", "/TXT_EXP_TOGGLE_MOUSE/Toggles in-game mouse control on or off." },
    { "keybox_211", "/TXT_EXP_TOGGLE_PIT_CAM/Switches between cockpit and exterior views." },
    { "keybox_212", "/TXT_EXP_PLACEHOLDER/Who loves ya baby?" },
    { "keybox_213", "/TXT_EXP_PLACEHOLDER/Who loves ya baby?" },
    { "keybox_214", "/TXT_EXP_PLACEHOLDER/Who loves ya baby?" },
    { "mousebox_1", "/TXT_EXP_WEAPON_PRIMARY/Fires your primary weapon." },
    { "mousebox_2", "/TXT_EXP_WEAPON_SECONDARY/Fires your secondary weapon." },
    { "mousebox_3", "/TXT_EXP_WEAPON_LINK/Switches primary weapon firing-rate and configuration (except on Speeder)." },
    { "mousebox_4", "/TXT_EXP_THRUST/Increases craft speed." },
    { "mousebox_5", "/TXT_EXP_BRAKE/Decreases craft speed." },
    { "mousebox_6", "/TXT_EXP_BRAKE_LEFT/Decreases speed and left-turn radius (Speeder only)." },
    { "mousebox_7", "/TXT_EXP_BRAKE_RIGHT/Decreases speed and right-turn radius (Speeder only)." },
    { "mousebox_8", "/TXT_EXP_ROLL/While held down, allows left/right controls to roll craft instead of turning it." },
    { "mousebox_9", "/TXT_EXP_CAMERA_CYCLE/Cycles to next camera view." },
    { "mousebox_10", "/TXT_EXP_CAMERA_DROP/Drops a camera from your current location and switches to its viewpoint." },
    { "mousebox_11", "/TXT_EXP_CAMERA_ROTATE/While held down, allows directional controls to move camera instead of craft." },
    { "mousebox_12", "/TXT_EXP_CAMERA_FRONT/Switches camera to look toward the front of the craft." },
    { "mousebox_13", "/TXT_EXP_CAMERA_BACK/Switches camera to look toward the back of the craft." },
    { "mousebox_14", "/TXT_EXP_CAMERA_LEFT/Switches camera to look toward the left of the craft." },
    { "mousebox_15", "/TXT_EXP_CAMERA_RIGHT/Switches camera to look toward the right of the craft." },
    { "mousebox_16", "/TXT_EXP_SPECIAL_ACTION/Activates craft's special feature (X, V, and Y-wing only)." },
    { "mousebox_17", "/TXT_EXP_MOUSE_AXIS_PITCH/The mouse axis used to control the craft's up/down movement." },
    { "mousebox_18", "/TXT_EXP_MOUSE_AXIS_TURN/The mouse axis used to control the craft's left/right movement." },
    { "mousebox_19", "/TXT_EXP_MOUSE_AXIS_THROTTLE/The mouse axis used to increase/decrease the craft's speed." },
    { "mousebox_20", "/TXT_EXP_MOUSEAXIS_CAMERA_PAN/The mouse axes used to control camera movement." },
    { "mousebox_24", "/TXT_EXP_MOUSE_FLIP_X/Reverses the direction of the mouse's X-axis." },
    { "mousebox_26", "/TXT_EXP_MOUSE_FLIP_Y/Reverses the direction of the mouse's Y-axis." },
    { "mousebox_27", "/TXT_EXP_MOUSE_FLIP_Z/Reverses the direction of the mouse's Z-axis." },
    { "sensitivity_less", "/TXT_EXP_ALL_SLIDERS_LESS/Move slider to the left." },
    { "sensitivity_more", "/TXT_EXP_ALL_SLIDERS_MORE/Move slider to the right." },
    { "sensitivity_dark", "/TXT_EXP_MOUSE_SENSITIVITY/Slider adjusts mouse sensitivity on all axes." },
    { "joybox_1", "/TXT_EXP_WEAPON_PRIMARY/Fires your primary weapon." },
    { "joybox_2", "/TXT_EXP_WEAPON_SECONDARY/Fires your secondary weapon." },
    { "joybox_3", "/TXT_EXP_WEAPON_LINK/Switches primary weapon firing-rate and configuration (except on Speeder)." },
    { "joybox_4", "/TXT_EXP_THRUST/Increases craft speed." },
    { "joybox_5", "/TXT_EXP_BRAKE/Decreases craft speed." },
    { "joybox_6", "/TXT_EXP_BRAKE_LEFT/Decreases speed and left-turn radius (Speeder only)." },
    { "joybox_7", "/TXT_EXP_BRAKE_RIGHT/Decreases speed and right-turn radius (Speeder only)." },
    { "joybox_8", "/TXT_EXP_ROLL/While held down, allows left/right controls to roll craft instead of turning it." },
    { "joybox_9", "/TXT_EXP_CAMERA_CYCLE/Cycles to next camera view." },
    { "joybox_10", "/TXT_EXP_CAMERA_DROP/Drops a camera from your current location and switches to its viewpoint." },
    { "joybox_11", "/TXT_EXP_CAMERA_ROTATE/While held down, allows directional controls to move camera instead of craft." },
    { "joybox_12", "/TXT_EXP_CAMERA_FRONT/Switches camera to look toward the front of the craft." },
    { "joybox_13", "/TXT_EXP_CAMERA_BACK/Switches camera to look toward the back of the craft." },
    { "joybox_14", "/TXT_EXP_CAMERA_LEFT/Switches camera to look toward the left of the craft." },
    { "joybox_15", "/TXT_EXP_CAMERA_RIGHT/Switches camera to look toward the right of the craft." },
    { "joybox_16", "/TXT_EXP_SPECIAL_ACTION/Activates craft's special feature (X, V, and Y-wing only)." },
    { "joybox_17", "/TXT_EXP_JOY_AXIS_PITCH/The joystick axis used to control the craft's up/down movement." },
    { "joybox_18", "/TXT_EXP_JOY_AXIS_TURN/The joystick axis used to control the craft's left/right movement." },
    { "joybox_19", "/TXT_EXP_JOY_AXIS_THROTTLE/The joystick axis used to increase/decrease the craft's speed." },
    { "joybox_20", "/TXT_EXP_JOY_AXIS_CAMERA_PAN/The joystick axes used to control camera movement." },
    { "joybox_21", "/TXT_EXP_JOY_FLIP_X/Reverses the direction of the joystick's X-axis." },
    { "joybox_22", "/TXT_EXP_JOY_FORCE_FEEDBACK/Turns joystick force-feedback on or off." },
    { "joybox_23", "/TXT_EXP_JOY_FLIP_Y/Reverses the direction of the joystick's Y-axis." },
    { "joybox_24", "/TXT_EXP_JOY_FLIP_Z/Reverses the direction of the joystick's Z-axis." },
    { NULL, NULL },
};

/* ------------------------------------------------------------------ */
/*  Anim-play sticky state                                             */
/* ------------------------------------------------------------------ */

int  game_AnimPosX_6A6AC0;
int  game_AnimPosY_6A6AC4;

/* ------------------------------------------------------------------ */
/*  String-literal globals (binary stores these as writable .data).    */
/* ------------------------------------------------------------------ */

char VDEVICE_605454[]              = "VDEVICE";
