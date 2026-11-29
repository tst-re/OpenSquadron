/**
 * @file technologyItem.c
 * @brief Message dispatcher for the "technology item" pickup object.
 *
 * Faithful 1:1 port of TechnologyItem.c
 * (D:\Scoundrel\Code\RoguePC\src\Objects\TechnologyItem.c).
 */

#include "internal/worldMisc_internal.h"

int __cdecl technologyItem_HandleMessage_4ADF40(struct message_object *msg, uint16_t eventType, void *data)
{
    uint16_t v3, v4, flagWord;
    uint32_t v6, v7, v8, v9, v10, v11;
    float v13, v14, X, Xa, X_4, X_4a;
    struct hob_node *tnode_KryptonNode;
    math_matrix4x3 *partMatrix;
    float wobbleY, riseY, totalYOffset, dx, dyToCraft, dz, dt;
    math_vec3 *craftPos;
    float maxAxisScale;
    struct technologyItem_state *self;

    self = (struct technologyItem_state *)msg->vars;
    switch (eventType) {
    case MSG_EVENT_INIT:
        msg->flagWord |= 0x110u;
        msg->positionPtr = &self->pose.position;
        math_SetRotationAxesFromAngles_46F626((math_pose *)&self->pose,
                                              ((float *)data)[7], ((float *)data)[8], ((float *)data)[9]);
        self->pose.position.x = ((float *)data)[4];
        self->pose.position.y = ((float *)data)[5];
        self->pose.position.z = ((float *)data)[6];
        self->pose.velocity.z = 0.0f;
        self->pose.velocity.y = 0.0f;
        self->pose.velocity.x = 0.0f;
        self->outOfCameraTicks = 0;
        self->def = (struct technologyItem_def *)data;
        self->inst = object_LookupAndAllocInstance_4706D7(R_POW_5FF6EC);
        if (!self->inst) {
            _assert(ITEM_INST_NEQ_NULL_5FF72C, TECHNOLOGY_ITEM_C_5FF6F4, 114);
        }
        self->scale = 1.0f * ((float *)data)[10];
        self->riseEnvelopeAmplitude = ((float *)data)[28] * 0.25f;
        self->riseEnvelopePhase = 0.0f;
        self->riseEnvelopeRate = ((float *)data)[29];
        self->riseEnvelopeOutput = 0.0f;
        self->bobPhase = 0.0f;
        self->bobRate = 0.0f;
        self->spinYawDegrees = 0.0f;
        self->wobblePhase = 0.0f;
        self->collected = 0;
        math_BuildMatrix4x3FromPose_46F260(&self->inst->part0.matrix, &self->pose, self->scale);
        msg->target = self->inst;
        if (self->def->header.scaleXYZ.x >= self->def->header.scaleXYZ.y) {
            if (self->def->header.scaleXYZ.x >= self->def->header.scaleXYZ.z) {
                maxAxisScale = self->def->header.scaleXYZ.x;
            } else {
                flagWord = self->inst->header.flagWord;
                HIBYTE(flagWord) |= 8u;
                self->inst->header.flagWord = flagWord;
                maxAxisScale = self->def->header.scaleXYZ.z;
            }
        } else if (self->def->header.scaleXYZ.z >= self->def->header.scaleXYZ.y) {
            v4 = self->inst->header.flagWord;
            HIBYTE(v4) |= 8u;
            self->inst->header.flagWord = v4;
            maxAxisScale = self->def->header.scaleXYZ.z;
        } else {
            v3 = self->inst->header.flagWord;
            HIBYTE(v3) |= 4u;
            self->inst->header.flagWord = v3;
            maxAxisScale = self->def->header.scaleXYZ.y;
        }
        self->scaledBoundRadius = self->inst->header.modelData->boundingRadius * maxAxisScale;
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], msg);
        self->tnode_Krypton = object_FindPartByName_471C50(&self->inst->header, ROT_A_5FF740, &self->tnode_KryptonNode);
        if (!self->tnode_Krypton) {
            _assert(ITEM_TNODE_KRYPTON_NEQ_NULL_5FF780, TECHNOLOGY_ITEM_C_5FF748, 139);
        }
        return 1;

    case MSG_EVENT_DESTROY:
        self->def->header.spawnedMsgId = (uint16_t)-1;
        if (!self->collected) {
            l3d_InsertObjectIntoGrid_4CA9D0(self->def, &self->def->header.spawnPosition);
        }
        object_DisposeInstance_4710E0(&self->inst->header);
        return 1;

    case MSG_EVENT_TICK:
        dt = *(float *)data;
        if (self->collected) {
            self->scale = self->scale - self->fadeDelta;
            if (!(self->scale > 0.0f)) {          /* <= 0 or NaN */
                goto destroy_self;
            }
        } else {
            riseY = 0.0f;
            if (self->riseEnvelopeAmplitude < 0.0f || self->riseEnvelopeAmplitude > 0.0f) { /* skipped on 0 or NaN */
                self->riseEnvelopePhase = dt * self->riseEnvelopeRate + self->riseEnvelopePhase;
                if (self->riseEnvelopePhase > 1.0f) {
                    self->riseEnvelopePhase = 1.0f;
                    self->bobRate = self->def->bobRate;
                }
                self->riseEnvelopeOutput = (float)((1.0 - cos((double)self->riseEnvelopePhase * (double)3.1415927f / 2.0))
                                                    * self->riseEnvelopeAmplitude);
                riseY = riseY + self->riseEnvelopeOutput;
            }
            self->bobPhase = dt * self->bobRate + self->bobPhase;
            if (self->bobPhase > 1.0f) {
                self->bobPhase = self->bobPhase - 2.0f;
            }
            totalYOffset = (float)(sin((double)self->bobPhase * (double)3.1415927f)
                                   * (double)(self->def->bobAmplitudeMax * 0.25f) + riseY);
            self->pose.position.y = self->def->header.spawnPosition.y - totalYOffset;
            craftPos = world_GetCraftPositionVec_4D9D30(0);
            dx = craftPos->x - self->pose.position.x;
            dyToCraft = craftPos->y - self->pose.position.y;
            dz = craftPos->z - self->pose.position.z;
            if (self->scaledBoundRadius * self->scaledBoundRadius >= dx * dx + dyToCraft * dyToCraft + dz * dz) {
                ++mission_RunStats_7041D0.bonusesCollected;
                snd_PlayOneShot3D_58A6E3(NULL, &self->pose.position, &self->pose.velocity, 18.0f, 0.5f, 0, 24, 0x50u, 0x14u);
                switch (self->def->itemKind) {
                case TECHNOLOGY_ITEM_KIND_0:
                    v6 = loadsave_Flags_70423C[0];
                    BYTE1(v6) = BYTE1(loadsave_Flags_70423C[0]) | 4;
                    loadsave_Flags_70423C[0] = v6;
                    break;
                case TECHNOLOGY_ITEM_KIND_1:
                    v7 = loadsave_Flags_70423C[0];
                    BYTE1(v7) = BYTE1(loadsave_Flags_70423C[0]) | 0x10;
                    loadsave_Flags_70423C[0] = v7;
                    break;
                case TECHNOLOGY_ITEM_KIND_2:
                    v8 = loadsave_Flags_70423C[0];
                    BYTE1(v8) = BYTE1(loadsave_Flags_70423C[0]) | 0x40;
                    loadsave_Flags_70423C[0] = v8;
                    break;
                case TECHNOLOGY_ITEM_KIND_3:
                    v9 = loadsave_Flags_70423C[0];
                    BYTE1(v9) = BYTE1(loadsave_Flags_70423C[0]) | 0x80;
                    loadsave_Flags_70423C[0] = v9;
                    break;
                case TECHNOLOGY_ITEM_KIND_4:
                    loadsave_Flags_70423C[0] |= 0x20000u;
                    break;
                case TECHNOLOGY_ITEM_KIND_5:
                    v10 = loadsave_Flags_70423C[0];
                    BYTE1(v10) = BYTE1(loadsave_Flags_70423C[0]) | 8;
                    loadsave_Flags_70423C[0] = v10;
                    break;
                case TECHNOLOGY_ITEM_KIND_6:
                    v11 = loadsave_Flags_70423C[0];
                    BYTE1(v11) = BYTE1(loadsave_Flags_70423C[0]) | 0x20;
                    loadsave_Flags_70423C[0] = v11;
                    break;
                case TECHNOLOGY_ITEM_KIND_7:
                    loadsave_Flags_70423C[0] |= 0x10000u;
                    break;
                default:
                    break;
                }
                self->collected = 1;
                self->fadeDelta = self->scale / 2.0f;
                worldObjects_ApplyGameEvent_4C1717(
                    self->def->flagId,
                    self->def->flagValue,
                    self->def->counterAId,
                    self->def->counterADelta,
                    0,
                    0);
            }
        }
        self->spinYawDegrees = 90.0f * dt + self->spinYawDegrees;
        self->spinYawDegrees = (float)fmod(self->spinYawDegrees, 360.0);
        self->wobblePhase = self->wobblePhase + dt;
        if (self->wobblePhase >= 1.0f) {
            self->wobblePhase = 0.0f;
        }
        if (!l3d_IsActiveCameraInRangeOf_4CC03B(&self->pose.position)) {
            if (++self->outOfCameraTicks <= 20) {
                return 1;
            }
destroy_self:
            message_DestroyObject_46E051(msg->Id);
            return 1;
        }
        self->outOfCameraTicks = 0;
        return 1;

    case MSG_EVENT_RENDER:
        partMatrix = &self->tnode_Krypton->matrix;
        tnode_KryptonNode = self->tnode_KryptonNode;
        math_SetIdentity_568550(partMatrix);
        if ((tnode_KryptonNode->flags & 1) != 0) {
            X_4 = -tnode_KryptonNode->translate.z;
            X = -tnode_KryptonNode->translate.y;
            v13 = -tnode_KryptonNode->translate.x;
            math_TranslateMatrix_568580(partMatrix, v13, X, X_4);
        }
        if ((tnode_KryptonNode->flags & 2) != 0) {
            math_ScaleMatrix_5685F0(partMatrix, tnode_KryptonNode->scale.x, tnode_KryptonNode->scale.y, tnode_KryptonNode->scale.z);
        }
        if ((tnode_KryptonNode->flags & 4) != 0) {
            math_RotateMatrixByQuat_5690D0(partMatrix, &tnode_KryptonNode->quat);
        }
        math_RotateMatrixY_568790(partMatrix, self->spinYawDegrees);
        wobbleY = (float)(sin((double)self->wobblePhase * 2.0 * (double)3.1415927f) * 0.5);
        math_TranslateMatrix_568580(partMatrix, 0.0f, wobbleY, 0.0f);
        if ((tnode_KryptonNode->flags & 8) != 0 && (tnode_KryptonNode->flags & 1) != 0) {
            X_4a = tnode_KryptonNode->altTranslate.z + tnode_KryptonNode->translate.z;
            Xa = tnode_KryptonNode->altTranslate.y + tnode_KryptonNode->translate.y;
            v14 = tnode_KryptonNode->altTranslate.x + tnode_KryptonNode->translate.x;
            math_TranslateMatrix_568580(partMatrix, v14, Xa, X_4a);
        } else if ((tnode_KryptonNode->flags & 8) == 0 || (tnode_KryptonNode->flags & 1) != 0) {
            if ((tnode_KryptonNode->flags & 1) != 0) {
                math_TranslateMatrix_568580(partMatrix, tnode_KryptonNode->translate.x, tnode_KryptonNode->translate.y, tnode_KryptonNode->translate.z);
            }
        } else {
            math_TranslateMatrix_568580(partMatrix, tnode_KryptonNode->altTranslate.x, tnode_KryptonNode->altTranslate.y, tnode_KryptonNode->altTranslate.z);
        }
        math_BuildMatrix4x3FromPose_46F260(&self->inst->part0.matrix, &self->pose, self->scale);
        object_QueueIfVisible_4715B2(*(void **)data, &self->inst->header, &self->pose.position, self->scaledBoundRadius);
        return 1;

    default:
        return 1;
    }
}
