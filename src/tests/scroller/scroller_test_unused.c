/**
 * @file scroller_test_unused.c
 * @brief Functions and data that the other parts of scroller.c need to link. No test calls them.
 *
 * The functions are declared here without the headers of the engine: only their names and the size of their arguments
 * count for the linker.
 */

#include <stdint.h>
#include <stdlib.h>

/* Ends the program when a test reaches one of them after all. */
#define UNUSED_CDECL(name)  \
    void __cdecl name(void) \
    {                       \
        abort();            \
    }

/* The arguments as one block of 4-byte values: the decorated name holds their size. */
#define UNUSED_FASTCALL(name, count)                        \
    struct name##_arguments                                 \
    {                                                       \
        int values[count];                                  \
    };                                                      \
    void __fastcall name(struct name##_arguments arguments) \
    {                                                       \
        (void)arguments;                                    \
        abort();                                            \
    }

int game_ThreadIndex_704FF0;
uint8_t game_LevelState_704220[0x40];

UNUSED_CDECL(audio_GetSongData_45D6C0)
UNUSED_CDECL(audio_LoadSong_45D4B4)
UNUSED_CDECL(audio_SetInstrument_45D488)
UNUSED_CDECL(craftFx_AllocState_4155AD)
UNUSED_CDECL(fonts_LoadDefinition_432E5A)
UNUSED_CDECL(l3d_HashTableLookup_4CBA60)
UNUSED_CDECL(l3d_LoadLevelData_4CAB56)
UNUSED_CDECL(l3d_QueryBoxDimensions_4CBB36)
UNUSED_CDECL(layers_CreatePool_43A5B0)
UNUSED_CDECL(layers_Insert_43A665)
UNUSED_CDECL(mathUtility_ComputeSplineOrientationNoBank_43D5F5)
UNUSED_CDECL(object_ApplyColorTint_4729D4)
UNUSED_CDECL(object_DisposeInstance_4710E0)
UNUSED_CDECL(object_LoadModel_46FA6C)
UNUSED_CDECL(object_LookupAndAllocInstance_4706D7)
UNUSED_CDECL(object_SetFlags_471D89)
UNUSED_CDECL(selectCraft_ExtractModelKey_441360)
UNUSED_CDECL(snd_LecShareTick_593BAB)

UNUSED_FASTCALL(hal_SetDitherMode_56E9C0, 1)
UNUSED_FASTCALL(hal_SetFogColor_56EA30, 3)
UNUSED_FASTCALL(hal_SetFogEnabled_56EA60, 1)
UNUSED_FASTCALL(hal_UncacheObject_56E970, 1)
UNUSED_FASTCALL(snd_AddListener_58B021, 10)
UNUSED_FASTCALL(snd_Cleanup_593B8D, 1)
UNUSED_FASTCALL(snd_PlayOneShot3D_58A6E3, 9)
UNUSED_FASTCALL(snd_SendCommand_5933DA, 3)
UNUSED_FASTCALL(snd_StartLoopSource3D_58AD55, 10)
UNUSED_FASTCALL(snd_StartSongPageLocked_597258, 4)
UNUSED_FASTCALL(snd_Update3DSource_58A620, 4)
UNUSED_FASTCALL(snd_UpdateListener_58AEB7, 6)
