/**
 * @file swe_editor_input.c
 * @brief Per-frame mouse / keyboard handler for screen objects
 *        (sobj_EditorInput_4EDE73): screen-link activation, hover and
 *        selection, runtime clicks and editor editing.
 *
 * The binary passes the render context in EBX (__usercall); it is the
 * leading @c ebxCtx parameter here.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Object.c
 */

#include <stdint.h>     /* intptr_t */
#include <string.h>     /* strcmp, strlen */

#include "swe/sobj.h"
#include "dirtyrect/dirtyrect.h"
#include "insane/bitmap.h"      /* struct insane_bitmap */
#include "insane/services.h"    /* insane_Mouse / Keyboard / Video / Script */
#include "script/service.h"     /* struct insane_script_vtable */
#include "slnk/links.h"         /* slnk_HitTest_4F1FC1 */
#include "internal/sobj_internal.h"
#include "game/m12_5c_state.h"   /* swe_SoundStop_503469, swe_PlaySound_503547 */

#include "game/roguepc.h"   /* game_QueueFileOpen_4EBDCA (game.lib) */
/* game.lib: swe_SetCursorFrame_507178. */
#include "game/menu_app.h"
/* swe_PlaySound_503547 reads three arguments; this call site pushes five. */
typedef int (__cdecl *sobj_playSound5_fn)(int sound, int keygroup, int pan, int arg4, int arg5);

/* .rdata literals */
static char CODE_60E78C[]      = "~CODE";
static char LINK_60E794[]      = "~LINK";
static char LINK_CODE_60E79C[] = "Link Code";
static char TEXT_60E7A8[]      = "TEXT";
static char TEXT_60E7B0[]      = "TEXT";
static char TEXT_60E7B8[]      = "TEXT";
static char TEXT_60E7C0[]      = "TEXT";
static char TEXT_60E7C8[]      = "TEXT";

/* Idle-shortcut memory of the last full pass (initial position -1, -1). */
int sobj_LastClickX_60E300 = -1;
int sobj_LastClickY_60E304 = -1;
int sobj_LastClickTime_6599A0;

/* rogueKeyboard game codes of the modifier keys */
#define SOBJ_KEY_LSHIFT 356
#define SOBJ_KEY_RSHIFT 357
#define SOBJ_KEY_LALT   358
#define SOBJ_KEY_RALT   359

//----- (004EDE73) --------------------------------------------------------
void __cdecl sobj_EditorInput_4EDE73(struct insane_bitmap *bitmap, int *renderPass,
                                     int mouseX, int mouseY, int mouseBtn, int prevMouseBtn,
                                     int currentTime, int showMenuBar, int *deselectEnabled)
{
    int                   justify;
    int                   deltaY;
    int                   deltaX;
    int                   altHeld;
    int                   shiftHeld;
    int                   key;
    int                   mirrorHandle;
    int                   nudgeHandle;
    int                   dragStartY;
    int                   dragStartX;
    int                   dragY;
    int                   dragX;
    int                   handleId;
    int                   codeHandle;
    char                 *linkTag;
    struct sobj_instance *instance;
    int                   hitFound;
    int                   selectionChanged;
    struct sobj_instance *slave;
    struct sobj_instance *iter;
    int                   isHit;

    slave = 0;
    /* only the idle shortcut keeps this seed; the hit-test pass resets it */
    hitFound = *deselectEnabled;
    selectionChanged = 0;
    instance = 0;
    linkTag = slnk_HitTest_4F1FC1(mouseX, mouseY, (int *)&instance);
    if (linkTag) {
        swe_SetCursorFrame_507178(1);
        /* links activate on the press edge, runtime only */
        if (mouseBtn && !prevMouseBtn && !showMenuBar) {
            if (instance && !strcmp(linkTag, CODE_60E78C)) {
                sobj_CurrentInstance_65998C = instance;
                if (instance->base.scriptHandle) {
                    insane_Script_70865C->Execute_510881(instance->base.scriptHandle, 0);
                    return;
                }
                game_QueueFileOpen_4EBDCA(instance->base.gotoBasePath, instance->base.gotoFileName, 0);
                return;
            }
            if (instance && !strcmp(linkTag, LINK_60E794)) {
                game_QueueFileOpen_4EBDCA(instance->base.gotoBasePath, instance->base.gotoFileName, 0);
                return;
            }
            codeHandle = insane_Script_70865C->LoadCode_50F421(linkTag, 0, LINK_CODE_60E79C,
                                                               (int)(strlen(linkTag) + 1), 1);
            if (codeHandle) {
                sobj_CurrentInstance_65998C = instance;
                insane_Script_70865C->Execute_510881(codeHandle, 0);
            }
        }
        return;
    }

    if (!(mouseX == sobj_LastClickX_60E300
       && mouseY == sobj_LastClickY_60E304
       && mouseBtn == prevMouseBtn
       && currentTime >= sobj_LastClickTime_6599A0
       && currentTime <= sobj_LastClickTime_6599A0 + 1000
       && sobj_InputStateValid_65999C)) {
        /* full pass: the hit cache is valid until a property change clears it */
        sobj_InputStateValid_65999C = 1;
        hitFound = 0;
        for (iter = (struct sobj_instance *)sobj_list_7085F0.first;
             iter != (struct sobj_instance *)&sobj_list_7085F0.last;
             iter = (struct sobj_instance *)iter->base.node.next) {
            instance = iter;
            /* editor mode: ignoreNoHit = expand = 1; HITPOLY selects the quad test */
            isHit = sobj_PointInObject_4F0251(iter, mouseX, mouseY, showMenuBar,
                                              iter->base.stateFlags & SOBJ_STATE_HITPOLY, showMenuBar);
            if ((instance->base.stateFlags & SOBJ_STATE_HIDDEN) == 0
             && (showMenuBar || (instance->base.stateFlags & SOBJ_STATE_INACTIVE) == 0)
             && isHit)
                break;
            /* runtime: instances before the hit one (except the slave) lose SELECTED */
            if (!showMenuBar && instance != slave && *deselectEnabled) {
                instance->base.stateFlags &= ~SOBJ_STATE_SELECTED;
                if (sobj_HiliteInstance_659990 == instance)
                    sobj_SetHilite_4ECA7C(0);
            }
        }
        if (iter != (struct sobj_instance *)&sobj_list_7085F0.last) {
            hitFound = 1;
            if (instance->base.cursorFrame && mouseBtn)
                swe_SetCursorFrame_507178(3);
            else
                swe_SetCursorFrame_507178(instance->base.cursorFrame);
            /* runtime: every frame over the object; editor: press edge only */
            if (!showMenuBar || (mouseBtn && !prevMouseBtn)) {
                if (showMenuBar
                 && (insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_LSHIFT)
                  || insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_RSHIFT)
                  || insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_LALT)
                  || insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_RALT))) {
                    /* editor multi-select: Shift+click adds, Alt+click removes */
                    if (insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_LSHIFT)
                     || insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_RSHIFT)) {
                        if ((instance->base.stateFlags & SOBJ_STATE_SELECTED) == 0)
                            selectionChanged = 1;
                        instance->base.stateFlags |= SOBJ_STATE_SELECTED;
                    } else {
                        if ((instance->base.stateFlags & SOBJ_STATE_SELECTED) != 0)
                            selectionChanged = 1;
                        instance->base.stateFlags &= ~SOBJ_STATE_SELECTED;
                        if (sobj_HiliteInstance_659990 == instance)
                            sobj_SetHilite_4ECA7C(0);
                    }
                } else {
                    if ((instance->base.stateFlags & SOBJ_STATE_SELECTED) == 0)
                        selectionChanged = 1;
                    /* slaveName names a second instance selected together with this one */
                    if (instance->base.slaveName[0])
                        slave = sobj_FindByName_4EF02A(instance->base.slaveName);
                    else
                        slave = 0;
                    sobj_DeselectOthers_4EF997(instance, slave, currentTime, showMenuBar);
                    if (selectionChanged && instance->base.rolloverSound) {
                        swe_SoundStop_503469(1000);
                        ((sobj_playSound5_fn)swe_PlaySound_503547)(instance->base.rolloverSound, 110, 0, 0, 1000);
                    }
                    if (showMenuBar) {
                        dirtyrect_AddRectMerge_50309C(&instance->base.rect);
                        sobj_EvaluateAll_4EED39(bitmap, renderPass, currentTime, showMenuBar);
                    }
                    instance->base.stateFlags |= SOBJ_STATE_SELECTED;
                    sobj_SetHilite_4ECA7C(instance);
                    if (slave) {
                        /* slave rollover sound only when the slave itself was not SELECTED */
                        if (selectionChanged && (slave->base.stateFlags & SOBJ_STATE_SELECTED) == 0
                         && slave->base.rolloverSound) {
                            swe_SoundStop_503469(1000);
                            ((sobj_playSound5_fn)swe_PlaySound_503547)(slave->base.rolloverSound, 110, 0, 0, 1000);
                        }
                        slave->base.stateFlags |= SOBJ_STATE_SELECTED;
                    }
                }
                if (showMenuBar)
                    instance->base.renderCache = 0;
            }
            if (!showMenuBar) {
                /* PRESSED mirrors the button */
                if (mouseBtn)
                    instance->base.stateFlags |= SOBJ_STATE_PRESSED;
                else
                    instance->base.stateFlags &= ~SOBJ_STATE_PRESSED;
                /* FIRE_ON_PRESS fires on the press edge, the others on the release edge */
                if (((instance->base.stateFlags & SOBJ_STATE_FIRE_ON_PRESS) != 0 && mouseBtn && !prevMouseBtn)
                 || ((instance->base.stateFlags & SOBJ_STATE_FIRE_ON_PRESS) == 0 && !mouseBtn && prevMouseBtn)) {
                    /* file open queued / script run: no click memory, no editor pass */
                    if (sobj_HandleClick_4ECCA3(instance, mouseX, mouseY, mouseBtn, prevMouseBtn, 0))
                        return;
                }
            }
        }
        sobj_LastClickTime_6599A0 = currentTime;
        sobj_LastClickX_60E300 = mouseX;
        sobj_LastClickY_60E304 = mouseY;
    }

    /* editor pass over every SELECTED, non-HIDDEN instance */
    if (showMenuBar && !selectionChanged) {
        for (iter = (struct sobj_instance *)sobj_list_7085F0.first;
             iter != (struct sobj_instance *)&sobj_list_7085F0.last;
             iter = (struct sobj_instance *)iter->base.node.next) {
            instance = iter;
            if ((iter->base.stateFlags & SOBJ_STATE_SELECTED) == 0
             || (instance->base.stateFlags & SOBJ_STATE_HIDDEN) != 0)
                continue;
            if (mouseBtn && !prevMouseBtn && (iter->base.stateFlags & SOBJ_STATE_HELD) == 0) {
                /* press edge on a non-HELD instance: drag a handle */
                handleId = sobj_GetDragHandle_4F00A7(instance, mouseX, mouseY);
                if (handleId) {
                    /* modal loop polling the mouse until release; it writes the
                     * mouseBtn argument, so later instances see mouseBtn == 0 */
                    insane_Mouse_708634->GetState_4E9E6F(&dragStartX, &dragStartY, &mouseBtn, 0);
                    sobj_ApplyTransformDelta_4EFA38(instance, handleId, dragStartX, dragStartY,
                                                    bitmap->width, bitmap->height, 1);
                    do {
                        insane_Mouse_708634->GetState_4E9E6F(&dragX, &dragY, &mouseBtn, 0);
                        dirtyrect_FlushAndDump_502F94();
                        sobj_Interpolate_4F03C8(instance, currentTime, 1, 1);
                        sobj_ApplyTransformDelta_4EFA38(instance, handleId, dragX, dragY,
                                                        bitmap->width, bitmap->height, 0);
                        sobj_Interpolate_4F03C8(instance, currentTime, 1, 1);
                        sobj_EvaluateAll_4EED39(bitmap, renderPass, currentTime, showMenuBar);
                        insane_Video_70861C->Blit_4E7BA9(bitmap, 0, 0, (struct rect_xywh *)renderPass);
                    } while (mouseBtn);
                    instance->base.vtable->Refresh(instance, 1);
                }
                continue;
            }
            /* keyboard editing; the same key applies to every selected instance */
            shiftHeld = insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_LSHIFT)
                     || insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_RSHIFT);
            altHeld = insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_LALT)
                   || insane_Keyboard_70864C->IsKeyDown_4E8DA6(SOBJ_KEY_RALT);
            deltaX = 0;
            deltaY = 0;
            /* Shift -> resize via RECT_BR, else move; Alt -> 10 px steps */
            nudgeHandle = shiftHeld ? SOBJ_HANDLE_RECT_BR : SOBJ_HANDLE_MOVE_RECT;
            mirrorHandle = -1;
            /* game key code: ASCII, 315..324 F1..F10, 340..349 Shift+F1..F10,
             * 328 / 331 / 333 / 336 Up / Left / Right / Down */
            key = swe_KeyboardRead_4EC10E();
            switch (key) {
            case '+':
            case '-':
            case '=':
                /* grow / shrink a TEXT object by 10 px on the side opposite its justification */
                if (!strcmp(TEXT_60E7C0, instance->base.vtable->Query(3))) {
                    sobj_GetProperty_4ED0A1(instance, 5, &justify, 0, 0, 0);
                    if (justify == 0) {
                        /* left: move the right edge */
                        nudgeHandle = SOBJ_HANDLE_RECT_BR;
                        deltaX = key != '-' ? 10 : -10;
                    } else if (justify == 1) {
                        /* center: RECT_BR is stored and immediately overwritten by
                         * RECT_BL; '+' moves the left edge inward (+10) */
                        nudgeHandle = SOBJ_HANDLE_RECT_BR;
                        nudgeHandle = SOBJ_HANDLE_RECT_BL;
                        deltaX = key != '-' ? 10 : -10;
                    } else if (justify == 2) {
                        /* right: move the left edge */
                        nudgeHandle = SOBJ_HANDLE_RECT_BL;
                        deltaX = key != '-' ? -10 : 10;
                    }
                }
                break;
            case '0':
                instance->base.activateSound = 0;
                break;
            case '1':
                instance->base.activateSound = 1;
                break;
            case '2':
                instance->base.activateSound = 2;
                break;
            case '3':
                instance->base.activateSound = 3;
                break;
            case '4':
                instance->base.activateSound = 4;
                break;
            case '5':
                instance->base.activateSound = 5;
                break;
            case '6':
                instance->base.activateSound = 6;
                break;
            case '7':
                instance->base.activateSound = 7;
                break;
            case '8':
                instance->base.activateSound = 8;
                break;
            case '9':
                instance->base.activateSound = 9;
                break;
            case 'C':
                if (!strcmp(TEXT_60E7B8, instance->base.vtable->Query(3)))
                    sobj_SetProperty_4ECD46(instance, 5, 1, 0, 0, 0);
                break;
            case 'H':
                instance->base.stateFlags ^= SOBJ_STATE_INACTIVE;
                instance->base.renderCache = 0;
                break;
            case 'L':
                if (!strcmp(TEXT_60E7A8, instance->base.vtable->Query(3)))
                    sobj_SetProperty_4ECD46(instance, 5, 0, 0, 0, 0);
                break;
            case 'R':
                if (!strcmp(TEXT_60E7B0, instance->base.vtable->Query(3)))
                    sobj_SetProperty_4ECD46(instance, 5, 2, 0, 0, 0);
                break;
            case 315:   /* F1..F3: hover cursor frame 0 / 1 / 3 */
                instance->base.cursorFrame = 0;
                break;
            case 316:
                instance->base.cursorFrame = 1;
                break;
            case 317:
                instance->base.cursorFrame = 3;
                break;
            case 328:   /* Up */
                deltaX = 0;
                deltaY = altHeld ? -10 : -1;
                break;
            case 331:   /* Left */
                deltaX = altHeld ? -10 : -1;
                deltaY = 0;
                break;
            case 333:   /* Right */
                deltaX = altHeld ? 10 : 1;
                deltaY = 0;
                break;
            case 336:   /* Down */
                deltaX = 0;
                deltaY = altHeld ? 10 : 1;
                break;
            case 340:
            case 341:
            case 342:
            case 343:
            case 344:
            case 345:
            case 349:
                /* Shift+F1..F6 -> property 6 = 1..6, Shift+F10 -> 0; Shift+F7..F9 not handled */
                if (!strcmp(TEXT_60E7C8, instance->base.vtable->Query(3)))
                    sobj_SetProperty_4ECD46(instance, 6, (key - 339) % 10, 0, 0, 0);
                break;
            default:
                break;
            }
            /* HELD instances are locked against nudges */
            if ((deltaX || deltaY) && (instance->base.stateFlags & SOBJ_STATE_HELD) == 0) {
                sobj_ApplyTransformDelta_4EFA38(instance, nudgeHandle, 0, 0, bitmap->width, bitmap->height, 1);
                dirtyrect_FlushAndDump_502F94();
                sobj_Interpolate_4F03C8(instance, currentTime, 1, 1);
                sobj_ApplyTransformDelta_4EFA38(instance, nudgeHandle, deltaX, deltaY,
                                                bitmap->width, bitmap->height, 0);
                /* dead: mirrorHandle is always -1 (and the call would pass nudgeHandle) */
                if (mirrorHandle >= 0)
                    sobj_ApplyTransformDelta_4EFA38(instance, nudgeHandle, -deltaX, deltaY,
                                                    bitmap->width, bitmap->height, 0);
                sobj_Interpolate_4F03C8(instance, currentTime, 1, 1);
                sobj_EvaluateAll_4EED39(bitmap, renderPass, currentTime, showMenuBar);
                insane_Video_70861C->Blit_4E7BA9(bitmap, 0, 0, (struct rect_xywh *)renderPass);
                instance->base.vtable->Refresh(instance, 1);
            }
        }
    }

    if (hitFound) {
        *deselectEnabled = 1;
    } else {
        swe_SetCursorFrame_507178(0);
        if (!showMenuBar) {
            sobj_SetHilite_4ECA7C(0);
            sobj_DeselectOthers_4EF997(0, 0, currentTime, showMenuBar);
        }
    }
}
