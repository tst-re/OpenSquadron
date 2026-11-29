/**
 * @file aiSys_pool.c
 * @brief AiVars slab pool: level-start reset, teardown, craft attach / detach,
 *        slot allocation and release, and the end-of-path destroy helper.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\ai\ai_sys.c
 *
 * The pool hands out runs of 428-byte aiSys_AiVars blocks inside 1728-byte
 * slabs of four slots. Slabs with at least one free slot are on the partial
 * list, slabs without one on the full list; an emptied slab is freed. No AI
 * memory is cleared: slabs come from gsys_Malloc_5846F0 without zero-init and
 * a reused slot keeps the bytes of its previous occupant.
 */

#include "internal/aiSys_internal.h"

#include <stdbool.h>

/* ===================================================================== */
/*  Assertion strings                                                    */
/* ===================================================================== */

const char AI_SYS_C_5E8878[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_sys.c";
const char AI_VARS_NEQ_NULL_5E88A4[] = "AiVars != NULL";
const char AI_SYS_C_5E88B4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_sys.c";
const char AI_VARS_COMMON_TARGET_GROUP_NEQ_NODE_NIL_5E88E0[] = "AiVars->Common.Target.Group != NODE_NIL";
const char AI_SYS_C_5E8908[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_sys.c";
const char FREELIST_NEQ_NULL_5E8934[] = "FreeList != NULL";
const char AI_SYS_C_5E8948[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_sys.c";
const char NODE_NEQ_NULL_5E8974[] = "node != NULL";

/* ===================================================================== */
/*  Module globals                                                       */
/* ===================================================================== */

/** @brief Head of the list of slabs with at least one free slot. Original: aiSys_PartialSlabsHead_645A34 */
aiSys_AiVarsSlab *aiSys_PartialSlabsHead_645A34 = NULL;
/** @brief Head of the list of slabs without a free slot. Original: aiSys_FullSlabsHead_645A38 */
aiSys_AiVarsSlab *aiSys_FullSlabsHead_645A38 = NULL;

/* ===================================================================== */
/*  Functions (address order)                                            */
/* ===================================================================== */

void __cdecl aiSys_ResetSubsystems_40AB80(void)
{
    /* Heads cleared without freeing: the slabs were freed by
     * aiSys_FreeAllSlabs_40ABB2 at the previous mission shutdown. */
    aiSys_FullSlabsHead_645A38 = NULL;
    aiSys_PartialSlabsHead_645A34 = NULL;
    convoy_ResetTauntCooldown_498820();
    atpt_ResetModuleState_4906C0();
    worldDevastator_ResetLoadOnceLatch_4B8B60();
}

void __cdecl aiSys_FreeAllSlabs_40ABB2(void)
{
    aiSys_AiVarsSlab *slab;
    aiSys_AiVarsSlab *fullSlab;

    while (aiSys_PartialSlabsHead_645A34)
    {
        slab = aiSys_PartialSlabsHead_645A34;
        aiSys_PartialSlabsHead_645A34 = aiSys_PartialSlabsHead_645A34->next;
        gsys_free_584960(slab);
    }
    while (aiSys_FullSlabsHead_645A38)
    {
        fullSlab = aiSys_FullSlabsHead_645A38;
        aiSys_FullSlabsHead_645A38 = aiSys_FullSlabsHead_645A38->next;
        gsys_free_584960(fullSlab);
    }
}

char __cdecl aiSys_AttachToCraft_40AC10(
        aiSys_AiVars **outSlot,
        int extraBytes,
        struct message_object *craft,
        aiSys_attach_init_fn onInit,
        int *forcedOverrideArgs)
{
    aiSys_AiVars *aiVars;

    aiVars = aiSys_AllocAiVarsSlot_40ADBB(extraBytes + 428);
    if (!aiVars)
        _assert(AI_VARS_NEQ_NULL_5E88A4, AI_SYS_C_5E8878, 297);
    if (aiVars)
    {
        *outSlot = aiVars;
        aiVars->craftMsgId = craft->Id;
        aiVars->splineEndReached = 0;
        aiVars->scriptedReleaseFlag = 0;
        aiVars->destroyOnDeathFlag = 0;
        /* 1 is the Imperial side; 3 is what an all-zero faction field of
         * flagWord decodes to in ai_GetCraftFaction_4034BB. Reading 3 as the
         * player side is an inference. flagWord is not written here. */
        aiVars->faction = 3;
        if (forcedOverrideArgs)
        {
            aiVars->forcedOverrideFlag423 = 1;
            aiVars->lifeCounterDecPtr412 = (int *)forcedOverrideArgs[5];
            aiVars->lifeCounterIncPtr416 = (int *)forcedOverrideArgs[4];
        }
        else
        {
            /* lifeCounterDecPtr412 / lifeCounterIncPtr416 are not written on
             * this path: a reused slot keeps the previous values. */
            aiVars->forcedOverrideFlag423 = 0;
        }
        aiVars->movementState = AIMOVE_INACTIVE;
        aiVars->modeFlags272 = 0;
        aiVars->aimLockState.activeFlag = 0;
        aiVars->aimLockState.enabledFlag = 0;
        aiVars->aimLockState.currentTargetName = NULL;
        aiVars->aimLockState.targetPriorityA = 6;
        aiVars->aimLockState.targetPriorityB = 6;
        aiVars->aimLockState.targetGroup = message_AllocNode_46D35C(craft);
        if (aiVars->aimLockState.targetGroup == 0xFFFF)
            _assert(AI_VARS_COMMON_TARGET_GROUP_NEQ_NODE_NIL_5E88E0, AI_SYS_C_5E88B4, 335);
        aiVars->behaviorCallbackPrimary312.callback = NULL;
        aiVars->behaviorCallbackSecondary356.callback = NULL;
        craft->aiVars = aiVars;
        aiVars->typeState = &aiVars[1];
        if (onInit)
            onInit(craft, aiVars->typeState, forcedOverrideArgs);
        return 1;
    }
    return 0;
}

aiSys_AiVars *__cdecl aiSys_AllocAiVarsSlot_40ADBB(int requestedSize)
{
    int freeInRun;
    int initSlot;
    int slotsNeeded;
    int startSlot;
    int scanSlot;
    int newSlot;
    int runSlot;
    aiSys_AiVars *aiVars;
    aiSys_AiVarsSlab *slab;
    aiSys_AiVarsSlab *tailSlab;

    if (!aiSys_PartialSlabsHead_645A34)
    {
        /* gsys flag 1 = GlobalAlloc(0x30): no zero-init. */
        aiSys_PartialSlabsHead_645A34 = (aiSys_AiVarsSlab *)gsys_Malloc_5846F0(0x6C0u, 1);
        if (!aiSys_PartialSlabsHead_645A34)
            _assert(FREELIST_NEQ_NULL_5E8934, AI_SYS_C_5E8908, 53);
        if (!aiSys_PartialSlabsHead_645A34)
            return NULL;
        aiSys_PartialSlabsHead_645A34->prev = NULL;
        aiSys_PartialSlabsHead_645A34->next = NULL;
        aiSys_PartialSlabsHead_645A34->freeSlotCount = 4;
        for (initSlot = 0; initSlot < 4; ++initSlot)
            aiSys_PartialSlabsHead_645A34->slotFlags[initSlot] = 1;
    }
    /* Unsigned division: ceil(requestedSize / 428). */
    slotsNeeded = (int)(((unsigned int)requestedSize + 427u) / 428u);
    slab = aiSys_PartialSlabsHead_645A34;
    tailSlab = NULL;
    while (slab)
    {
        /* Signed compare of the zero-extended byte. */
        if ((int)slab->freeSlotCount >= slotsNeeded)
        {
            /* Original bug, kept: the bound j < 4 - slotsNeeded skips the last
             * start slot, so a 1-slot slab never uses slot 3 and never becomes
             * full, and a 4-slot request never reuses a slab. */
            for (startSlot = 0; startSlot < 4 - slotsNeeded; ++startSlot)
            {
                if (slab->slotFlags[startSlot])
                {
                    scanSlot = startSlot;
                    freeInRun = 0;
                    while (scanSlot < slotsNeeded + startSlot)
                    {
                        if (slab->slotFlags[scanSlot] == 1)
                            ++freeInRun;
                        ++scanSlot;
                    }
                    if (freeInRun == slotsNeeded)
                        goto run_found;
                }
            }
        }
        tailSlab = slab;
        slab = slab->next;
    }
    slab = (aiSys_AiVarsSlab *)gsys_Malloc_5846F0(0x6C0u, 1);
    if (!slab)
        _assert(NODE_NEQ_NULL_5E8974, AI_SYS_C_5E8948, 98);
    /* No NULL check follows the assert in the original. */
    slab->freeSlotCount = 4;
    for (newSlot = 0; newSlot < 4; ++newSlot)
        slab->slotFlags[newSlot] = 1;
    slab->next = NULL;
    slab->prev = tailSlab;
    /* tailSlab is non-NULL: the partial list is never empty here. */
    tailSlab->next = slab;
    startSlot = 0;
run_found:
    for (runSlot = startSlot; runSlot < slotsNeeded + startSlot; ++runSlot)
        slab->slotFlags[runSlot] = 0;
    slab->freeSlotCount = (uint8_t)(slab->freeSlotCount - (uint8_t)slotsNeeded);
    if (!slab->freeSlotCount)
    {
        if (slab->prev)
            slab->prev->next = slab->next;
        if (slab->next)
            slab->next->prev = slab->prev;
        if (slab == aiSys_PartialSlabsHead_645A34)
            aiSys_PartialSlabsHead_645A34 = aiSys_PartialSlabsHead_645A34->next;
        slab->prev = NULL;
        if (aiSys_FullSlabsHead_645A38)
        {
            slab->next = aiSys_FullSlabsHead_645A38;
            aiSys_FullSlabsHead_645A38->prev = slab;
        }
        else
        {
            slab->next = NULL;
        }
        aiSys_FullSlabsHead_645A38 = slab;
    }
    /* The slot bytes are not cleared. */
    aiVars = &slab->slots[startSlot];
    aiVars->slabBackPtr = slab;
    aiVars->slotCount = (uint8_t)slotsNeeded;
    aiVars->slotIndexInSlab = (uint8_t)startSlot;
    return aiVars;
}

void __cdecl aiSys_DetachAiVars_40B096(aiSys_AiVars **slotPtr)
{
    ai_TargetingClearLockState_40262E(*slotPtr);
    aiSys_FreeAiVarsSlot_40B0B9(*slotPtr);
}

void __cdecl aiSys_FreeAiVarsSlot_40B0B9(aiSys_AiVars *aiVars)
{
    aiSys_AiVarsSlab **slabList;
    bool wasFull;
    int slot;
    aiSys_AiVarsSlab *slab;

    slab = aiVars->slabBackPtr;
    if (aiVars->slotCount + aiVars->slabBackPtr->freeSlotCount == 4)
    {
        if (slab->freeSlotCount)
            slabList = &aiSys_PartialSlabsHead_645A34;
        else
            slabList = &aiSys_FullSlabsHead_645A38;
        if (slab->prev)
            slab->prev->next = slab->next;
        if (slab->next)
            slab->next->prev = slab->prev;
        if (slab == *slabList)
            *slabList = (*slabList)->next;
        gsys_free_584960(slab);
    }
    else
    {
        wasFull = slab->freeSlotCount == 0;
        for (slot = 0; slot < aiVars->slotCount; ++slot)
            slab->slotFlags[slot + aiVars->slotIndexInSlab] = 1;
        slab->freeSlotCount = (uint8_t)(slab->freeSlotCount + aiVars->slotCount);
        if (wasFull)
        {
            if (slab->prev)
                slab->prev->next = slab->next;
            if (slab->next)
                slab->next->prev = slab->prev;
            if (slab == aiSys_FullSlabsHead_645A38)
                aiSys_FullSlabsHead_645A38 = aiSys_FullSlabsHead_645A38->next;
            slab->prev = NULL;
            if (aiSys_PartialSlabsHead_645A34)
            {
                slab->next = aiSys_PartialSlabsHead_645A34;
                aiSys_PartialSlabsHead_645A34->prev = slab;
                aiSys_PartialSlabsHead_645A34 = slab;
            }
            else
            {
                aiSys_PartialSlabsHead_645A34 = slab;
                slab->next = NULL;
            }
        }
    }
}

void __cdecl aiSys_DestroyAiCraftAtPathEnd_40B24C(aiSys_AiVars *aiVars)
{
    if (aiVars->splineEndReached)
        message_DestroyObject_46E051(aiVars->craftMsgId);
}
