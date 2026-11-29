/**
 * @file soundBoxes.c
 * @brief l3d music-switch-box message handler + inner-AABB binder + mission-
 *        restart broadcast.
 *
 * Faithful port of SoundBoxes.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include "internal/soundBoxes_internal.h"

int __cdecl soundBoxes_HandleMessage_4AA290(struct message_object *self, uint16_t eventType, void *data)
{
    struct soundBoxes_def *def;
    struct soundBoxes_state *state;

    state = (struct soundBoxes_state *)self->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
            self->positionPtr = &state->pose.position;
            state->def = (struct soundBoxes_def *)data;
            /* minCorner is copied as raw dwords (integer mov). */
            memcpy(&state->pose.position, &((struct soundBoxes_def *)data)->box.minCorner, sizeof(math_vec3));
            state->currentlyInside = 0;
            state->coolDownTimer = 0.0f;
            state->inCoolDown = 0;
            state->_unk00 = 0;
            soundBoxes_BindInnerBox_4AA8E0(state);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[30], self);
            break;

        case MSG_EVENT_TICK:
            def = state->def;
            if (def->missionFlagIdx && mission_GameSystemFlags_70547F[def->missionFlagIdx] != def->missionFlagValue)
                return 1;
            if (def->missionCounterIdx && mission_Counters_70525C[def->missionCounterIdx] < def->missionCounterMin)
                return 1;
            if (soundBoxes_TickQueryAndSwitch_4AA410(state, *(float *)data) == 1)
            {
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            break;

        case MSG_EVENT_RESPAWN:
            state->currentlyInside = 0;
            state->coolDownTimer = 0.0f;
            state->inCoolDown = 0;
            break;

        default:
            break;
    }
    return 1;
}

char __cdecl soundBoxes_TickQueryAndSwitch_4AA410(struct soundBoxes_state *self, float dt)
{
    float innerFraction;
    float innerLeft;
    float innerBottom;
    songMgr_BoxConfig boxConfig;
    math_vec3 predictedTarget;
    math_pose *targetXform;
    math_vec3 *targetPos;
    char destroyBox;
    uint16_t targetId;
    struct soundBoxes_def *def;
    uint16_t targetIterState[4];
    math_pose *boxOrigin;
    float rightEdge;
    float topEdge;

    destroyBox = 0;
    if (self->inCoolDown)
    {
        self->coolDownTimer = self->coolDownTimer + dt;
        /* Unordered (NaN) keeps the box in cooldown. */
        if (!(self->coolDownTimer >= self->def->coolDownSeconds))
            return 0;
        self->coolDownTimer = 0.0f;
        self->inCoolDown = 0;
    }
    boxOrigin = &self->pose;
    /* rightEdge / topEdge: outer-box far edges first, overwritten with the inner-box edges below. */
    rightEdge = self->pose.position.x + self->def->box.size.x;
    topEdge = self->pose.position.z + self->def->box.size.z;
    targetId = message_FirstByCategory_46E464(message_GroupIds_7071A0[1], targetIterState);
    if (targetId != 0xFFFF)
    {
        targetXform = message_GetPositionById_46E438(targetId);
        targetPos = &targetXform->position;
        /* Predicted target position: dead stores, the tests below use the current position. */
        predictedTarget.x = targetXform->velocity.x * dt + targetXform->position.x;
        predictedTarget.y = targetXform->velocity.y * dt + targetXform->position.y;
        predictedTarget.z = targetXform->velocity.z * dt + targetXform->position.z;
        (void)predictedTarget;
        if (targetXform->position.x >= boxOrigin->position.x
            && !(targetPos->x > rightEdge)
            && targetPos->z >= boxOrigin->position.z
            && !(targetPos->z > topEdge))
        {
            if (self->hasInnerBox)
            {
                innerLeft = self->innerLeft;
                innerBottom = self->innerBottom;
                rightEdge = self->innerRight;
                topEdge = self->innerTop;
            }
            else
            {
                /* Synthetic inner box: x87 evaluation in extended precision, rounded once per store. */
                innerFraction = self->def->innerFraction;
                innerLeft = (float)(((double)self->def->box.size.x - (double)self->def->box.size.x * innerFraction) / 2.0
                                    + boxOrigin->position.x);
                /* Original quirk: innerBottom uses size.x (not size.z). */
                innerBottom = (float)(((double)self->def->box.size.x - (double)self->def->box.size.x * innerFraction) / 2.0
                                      + boxOrigin->position.z);
                rightEdge = (float)((double)self->def->box.size.x * innerFraction + boxOrigin->position.x);
                topEdge = (float)((double)self->def->box.size.z * innerFraction + boxOrigin->position.z);
            }
            if (targetPos->x >= innerLeft
                && !(targetPos->x > rightEdge)
                && targetPos->z >= innerBottom
                && !(targetPos->z > topEdge)
                && !self->currentlyInside)
            {
                self->currentlyInside = 1;
                def = self->def;
                boxConfig.songIdx = (uint16_t)def->songEnter;
                boxConfig.choice1SongIdx = (int16_t)def->songChoice1;
                boxConfig.advFollowupIdx = 1;
                boxConfig.fallbackSongIdx = (int16_t)def->songFallback;
                boxConfig.ccRampMs2 = (int16_t)(int32_t)(def->enterRampSec2 * 1000.0);
                boxConfig.ccRampMs1 = (int16_t)(int32_t)(def->enterRampSec1 * 1000.0);
                /* Float-second bit patterns, copied as dwords. */
                memcpy(&boxConfig.fadeOutSeconds, &def->fadeOutSeconds, sizeof(float));
                boxConfig.loopMaxBars = def->loopMaxBars;
                boxConfig.loopMaxRandRange = def->loopMaxRandRange;
                boxConfig.advTriggerNow = (char)def->advTriggerNow;
                boxConfig.advFlag3 = 0;
                boxConfig.advFlag1 = 0;
                boxConfig.enterFlag = 1;
                boxConfig.boxIndex = (int16_t)def->box.index;
                memcpy(&boxConfig.fadeInSeconds, &def->fadeInSeconds, sizeof(float));
                boxConfig.advKeyIdx = (char)def->advKeyIdx;
                boxConfig.advKeyState = (char)def->advKeyState;
                boxConfig.advCounterIdx = (char)def->advCounterIdx;
                boxConfig.advCounterTarget = def->advCounterTarget;
                boxConfig.loopFlag = 1;
                if (songMgr_HandleMusicSwitchBox_48A790(&boxConfig) == 1)
                    return 1;
            }
        }
        else if (self->currentlyInside == 1)
        {
            self->currentlyInside = 0;
            /* Cooldown armed only when coolDownSeconds is ordered and non-zero (NaN -> none). */
            if (self->def->coolDownSeconds < 0.0f || self->def->coolDownSeconds > 0.0f)
            {
                self->inCoolDown = 1;
                self->coolDownTimer = 0.0f;
            }
            def = self->def;
            boxConfig.songIdx = (uint16_t)def->songLeave;
            boxConfig.choice1SongIdx = (int16_t)def->songChoice1;
            boxConfig.advFollowupIdx = 1;
            boxConfig.fallbackSongIdx = (int16_t)def->songFallback;
            boxConfig.ccRampMs2 = (int16_t)(int32_t)(def->leaveRampSec2 * 1000.0);
            boxConfig.ccRampMs1 = (int16_t)(int32_t)(def->leaveRampSec1 * 1000.0);
            boxConfig.fadeOutSeconds = 0.0f;
            boxConfig.loopMaxBars = 1;
            boxConfig.loopMaxRandRange = 1;
            boxConfig.advTriggerNow = 0;
            boxConfig.advFlag3 = 0;
            boxConfig.advFlag1 = 0;
            boxConfig.enterFlag = 0;
            boxConfig.boxIndex = (int16_t)def->box.index;
            *(uint32_t *)&boxConfig.pad10[0] = 0x7FFFFFFFu;
            *(uint32_t *)&boxConfig.pad10[4] = 0x7FFFFFFFu;
            *(uint32_t *)&boxConfig.pad10[8] = 0x7FFFFFFFu;
            *(uint32_t *)&boxConfig.pad10[12] = 0x7FFFFFFFu;
            memcpy(&boxConfig.fadeInSeconds, &def->fadeInSeconds, sizeof(float));
            boxConfig.advKeyIdx = (char)def->advKeyIdx;
            boxConfig.advKeyState = (char)def->advKeyState;
            boxConfig.advCounterIdx = (char)def->advCounterIdx;
            boxConfig.advCounterTarget = def->advCounterTarget;
            boxConfig.loopFlag = 0;
            if (self->def->triggerCounter)
            {
                if (!--self->def->triggerCounter)
                {
                    destroyBox = 1;
                    boxConfig.advFlag1 = 1;
                }
            }
            if (songMgr_HandleMusicSwitchBox_48A790(&boxConfig) == 1)
                return 1;
        }
    }
    return destroyBox;
}

void __cdecl soundBoxes_BindInnerBox_4AA8E0(struct soundBoxes_state *self)
{
    uint16_t *lnkEntry;
    struct soundBoxes_def *def;
    struct l3d_box_record *innerBoxRecord;

    def = self->def;
    if (def->numLnkInnerBoxLinks)
    {
        if (def->numLnkInnerBoxLinks != 1)
            _assert(PARAM_NUM_LNK_INNERBOXLINKS_EQ_ONE_5FF0A8, SOUND_BOXES_C_5FF074, 272);
        /* The link array is addressed relative to &numLnkInnerBoxLinks (def+0xA4). */
        lnkEntry = (uint16_t *)((char *)&self->def->numLnkInnerBoxLinks + self->def->lnkArrayOffset);
        if (*lnkEntry != 6)
            _assert(LNK_CAT_EQ_L3D_CAT_TYPE_BOX_5FF100, SOUND_BOXES_C_5FF0CC, 274);
        innerBoxRecord = l3d_LevelData_704040->boxes[lnkEntry[1]];
        /* Inner edges are copied as raw dwords from the linked box record. */
        memcpy(&self->innerLeft, &innerBoxRecord->minCorner.x, sizeof(float));
        /* x87 fcomp + test ah,1: asserts when below or unordered. */
        if (!(self->innerLeft >= def->box.minCorner.x))
            _assert(SOUNDBOX_INNERLEFT_GTEQ_PARAM_POSITION_X_5FF154, SOUND_BOXES_C_5FF120, 277);
        memcpy(&self->innerBottom, &innerBoxRecord->minCorner.z, sizeof(float));
        if (!(self->innerBottom >= def->box.minCorner.z))
            _assert(SOUNDBOX_INNERBOTTOM_GTEQ_PARAM_POSITION_Z_5FF1B4, SOUND_BOXES_C_5FF180, 279);
        self->innerRight = self->innerLeft + innerBoxRecord->size.x;
        /* Sum held in x87 precision (not rounded to float) for the compare. */
        if (!((double)def->box.minCorner.x + (double)def->box.size.x >= (double)self->innerRight))
            _assert(SOUNDBOX_INNERRIGHT_LTEQ_PARAM_POSITION_X_PLUS_PARAM_SCALING_X_5FF214, SOUND_BOXES_C_5FF1E0, 281);
        self->innerTop = self->innerBottom + innerBoxRecord->size.z;
        if (!((double)def->box.minCorner.z + (double)def->box.size.z >= (double)self->innerTop))
            _assert(SOUNDBOX_INNERTOP_LTEQ_PARAM_POSITION_Z_PLUS_PARAM_SCALING_Z_5FF288, SOUND_BOXES_C_5FF254, 283);
        self->hasInnerBox = 1;
    }
    else
    {
        self->hasInnerBox = 0;
    }
}

void __cdecl soundBoxes_BroadcastReset_4AAA7E(void)
{
    message_PingTarget_46D80A(message_GroupIds_7071A0[30], MSG_EVENT_RESPAWN, NULL);
}
