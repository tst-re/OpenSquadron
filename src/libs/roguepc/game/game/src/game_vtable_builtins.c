/**
 * @file game_vtable_builtins.c
 * @brief FCode builtins that forward to the GAME service vtable
 *        (insane_Game_708638): saved games, high scores, StartGame,
 *        PauseGame, GetGameData and SetGameData.
 *
 * Object file 0x503610..0x5036EF.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\game.c
 */

#include "game/script_builtins.h"
#include "insane/services.h"    /* insane_Game_708638 */

int __cdecl game_GetSavedGames_503610(int scriptArg)
{
    return insane_Game_708638->GetSavedGames_4DCA6C(scriptArg);
}

int __cdecl game_SetSavedGame_503625(int scriptArg0, int scriptArg1, int scriptArg2)
{
    return insane_Game_708638->SetSavedGame_4DCA73(scriptArg0, scriptArg1, scriptArg2);
}

int __cdecl game_GetHighScores_503641(int scriptArg)
{
    return insane_Game_708638->GetHighScores_4DCA7A(scriptArg);
}

int __cdecl game_SetHighScore_503656(int scriptArg0, int scriptArg1, int scriptArg2, int scriptArg3)
{
    return insane_Game_708638->SetHighScore_4DCA81(scriptArg0, scriptArg1, scriptArg2, scriptArg3);
}

int __cdecl game_StartGame_503677(void)
{
    insane_Game_708638->StartGame_4DCA08();
    return 1;
}

int __cdecl game_PauseGame_503688(void)
{
    insane_Game_708638->TogglePause_4DCA3A();
    return 1;
}

int __cdecl game_GetGameData_50369A(enum game_config_category category, int index1, int index2,
                                    int index3, int *outValue)
{
    return insane_Game_708638->QueryConfig_4DCA88(category, index1, index2, index3, outValue);
}

int __cdecl game_SetGameData_5036BF(enum game_config_category category, int index1, int index2,
                                    int index3, void *value)
{
    return insane_Game_708638->SetConfig_4DCF42(category, index1, index2, index3, value);
}
