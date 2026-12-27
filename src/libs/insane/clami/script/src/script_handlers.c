/**
 * @file script_handlers.c
 * @brief The four Handle\* state-range handlers that the
 *        ExecuteStep dispatcher delegates to:
 *
 *   - script_HandleOperator (states 17-40 + 145-168 skip-mode mirrors)
 *     Operator-precedence climbing for if/while/for/do/return/...
 *
 *   - script_HandleAssignment (states 50-65)
 *     Assignment + array-init + string-init + #define expansion.
 *
 *   - script_HandleScope (states 1-4)
 *     Function-call frame setup (entry / param binding).
 *
 *   - script_HandleControlFlow (state 8 + 70-78)
 *     Expression evaluation + function-call argument collection.
 *
 * The cycle: HandleControlFlow case 'J'/'N' -> CallBuiltin ->
 * SpawnUserFunc -> Compile -> CompileStep -> ExecuteStep -> back here.
 *
 * Original source file: CODE.C
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lecshare/types.h"
#include "lecshare/log.h"
#include "script/types.h"
#include "script/service.h"
#include "symtable/service.h"

#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  HandleOperator -- states 17-40 + 145-168 (skip-mode mirrors).      */
/* ------------------------------------------------------------------ */

/** @brief Operator-precedence-climbing state machine. */
int __cdecl script_HandleOperator_513F69(struct script_thread *thread, int token,
                                          char *nameAddr, int nameLen)
{
    int v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, v18;
    int rc;

    (void)nameAddr;  /* passed by ExecuteStep, never read */
    (void)nameLen;

    switch (thread->frames[thread->frameStackPtr].state) {
        case 0x11:
            if (token != 1) return -222;
            if (thread->frames[0].result) {
                thread->frames[thread->frameStackPtr].state = 18;
                thread->frames[thread->frameStackPtr + 1].result &= 1u;
            } else {
                thread->frames[thread->frameStackPtr].state = 146;
                thread->frames[thread->frameStackPtr + 1].result =
                    (thread->frames[thread->frameStackPtr + 1].result & 1) | 2;
            }
            rc = script_EmitJump_519DC8(thread);

            if (rc)
            {
                return rc;
            }

            v18 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 5;
                thread->frames[thread->frameStackPtr + 1].result = v18 != 0;
                return 0;
            }
            return -203;

        case 0x12:
        case 0x92:
            script_PatchJump_519EF7(thread);
            ++thread->frames[thread->frameStackPtr].state;
            v17 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 7;
                thread->frames[thread->frameStackPtr + 1].result = v17 != 0;
                return 0;
            }
            return -203;

        case 0x13:
        case 0x93:
            if (token != 6) {
                --thread->frameStackPtr;
                return 0;
            }
            ++thread->frames[thread->frameStackPtr].state;
            v16 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 6;
                thread->frames[thread->frameStackPtr + 1].result = v16 != 0;
                return 0;
            }
            return -203;

        case 0x14:
        case 0x94:
            if (thread->frames[thread->frameStackPtr].state == 20) {
                thread->frames[thread->frameStackPtr + 1].result =
                    (thread->frames[thread->frameStackPtr + 1].result & 1) | 2;
            } else {
                thread->frames[thread->frameStackPtr + 1].result &= 1u;
            }
            ++thread->frames[thread->frameStackPtr].state;
            rc = script_EmitJump_519DC8(thread);

            if (rc)
            {
                return rc;
            }

            v15 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 5;
                thread->frames[thread->frameStackPtr + 1].result = v15 != 0;
                return 0;
            }
            return -203;

        case 0x15:
        case 0x95:
        case 0x97:
        case 0x9C:
            script_PatchJump_519EF7(thread);
            --thread->frameStackPtr;
            return 0;

        case 0x16:
            if (token != 1) return -222;
            if (thread->frames[0].result) {
                thread->frames[thread->frameStackPtr].state = 23;
                thread->frames[thread->frameStackPtr + 1].result &= 1u;
            } else {
                thread->frames[thread->frameStackPtr].state = 151;
                thread->frames[thread->frameStackPtr + 1].result =
                    (thread->frames[thread->frameStackPtr + 1].result & 1) | 2;
            }
            rc = script_EmitJump_519DC8(thread);

            if (rc)
            {
                return rc;
            }

            v14 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 5;
            thread->frames[thread->frameStackPtr + 1].result = v14 != 0;
            return 0;

        case 0x17:
            script_PatchJump_519EF7(thread);
            if (thread->frames[thread->frameStackPtr + 1].result) {
                --thread->frameStackPtr;
                return 0;
            }
            thread->ip = &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset];
            thread->frames[thread->frameStackPtr].state = 22;
            v13 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 8;
            thread->frames[thread->frameStackPtr + 1].result = v13 != 0;
            return 0;

        case 0x19:
            if (token == 2) goto LABEL_42;
            if (token != 3) return -228;
            ++thread->frames[thread->frameStackPtr].state;
            thread->frames[thread->frameStackPtr].nameOffset =
                (int)(thread->ip - thread->codeBase);
        LABEL_42:
            v12 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 8;
            thread->frames[thread->frameStackPtr + 1].result = v12 != 0;
            return 0;

        case 0x1A:
            if (token == 2) goto LABEL_52;
            if (token != 3) return -228;
            if (thread->frames[0].result) {
                thread->frames[thread->frameStackPtr].state = 27;
            } else {
                thread->frames[thread->frameStackPtr].state = 155;
            }
            thread->frames[thread->frameStackPtr].nameLength =
                (int)(thread->ip - thread->codeBase);
            thread->frames[thread->frameStackPtr + 1].result =
                (thread->frames[thread->frameStackPtr + 1].result & 1) | 2;
        LABEL_52:
            rc = script_EmitJump_519DC8(thread);

            if (rc)
            {
                return rc;
            }

            v11 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 8;
            thread->frames[thread->frameStackPtr + 1].result = v11 != 0;
            return 0;

        case 0x1B:
            thread->frames[thread->frameStackPtr + 1].result &= 1u;
            goto LABEL_56;

        case 0x1C:
            script_PatchJump_519EF7(thread);
            if (thread->frames[thread->frameStackPtr + 1].result) {
                --thread->frameStackPtr;
                return 0;
            }
            ++thread->frames[thread->frameStackPtr].state;
            thread->ip = &thread->codeBase[thread->frames[thread->frameStackPtr].nameLength];
            v9 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 8;
            thread->frames[thread->frameStackPtr + 1].result = v9 != 0;
            return 0;

        case 0x1D:
            thread->frames[thread->frameStackPtr].state = 26;
            thread->ip = &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset];
            v8 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 8;
            thread->frames[thread->frameStackPtr + 1].result = v8 != 0;
            return 0;

        case 0x23:
            ++thread->frames[thread->frameStackPtr].state;
            v7 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 6;
            thread->frames[thread->frameStackPtr + 1].result = v7 != 0;
            return 0;

        case 0x24:
            if (token != 2) return -220;
            ++thread->frames[thread->frameStackPtr].state;
            v6 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 8;
            thread->frames[thread->frameStackPtr + 1].result = v6 != 0;
            return 0;

        case 0x25:
            if (token != 1) return -222;
            if (!thread->frames[0].result || thread->frames[thread->frameStackPtr + 1].result) {
                ++thread->frames[thread->frameStackPtr].state;
                v4 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr >= 50) return -203;
                thread->frames[thread->frameStackPtr].state = 14;
                thread->frames[thread->frameStackPtr + 1].result = v4 != 0;
                thread->frames[thread->frameStackPtr].arrayIndex = 0;
            } else {
                thread->frames[thread->frameStackPtr].state = 35;
                thread->ip = &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset];
                v5 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr >= 50) return -203;
                thread->frames[thread->frameStackPtr].state = 5;
                thread->frames[thread->frameStackPtr + 1].result = v5 != 0;
            }
            return 0;

        case 0x26:
            if (token != 3) return -228;
            --thread->frameStackPtr;
            return 0;

        case 0x27:
            if (thread->frames[thread->frameStackPtr--].result) return 0;
            return -1;

        case 0x28:
            v3 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 5;
            thread->frames[thread->frameStackPtr + 1].result = v3 != 0;
            return 0;

        case 0x9B:
        LABEL_56:
            script_PatchJump_519EF7(thread);
            if (token == 2) goto LABEL_60;
            if (token != 1) return -222;
            ++thread->frames[thread->frameStackPtr].state;
        LABEL_60:
            rc = script_EmitJump_519DC8(thread);

            if (rc)
            {
                return rc;
            }

            v10 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = 5;
            thread->frames[thread->frameStackPtr + 1].result = v10 != 0;
            return 0;

        default:
            return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  HandleAssignment -- states 50-65 (= chars '2'..'A').               */
/* ------------------------------------------------------------------ */

/** @brief Assignment / declaration state machine. */
int __cdecl script_HandleAssignment_5153C3(struct script_thread *thread,
                                            int token, char *nameAddr, int nameLen)
{
    int    result;
    short  flags;
    short  v6;
    char  *v7;
    int    arrayIndex;
    int    v9;
    int    v10;
    int    runtimeScope;
    int    v12;
    int    v13;
    int    v14;
    int    v15;
    int    entryParentScope;
    int    entryScopeIndex;
    int    v18;
    int    v19;
    size_t v20 = 0;
    int    v21;
    int    v22;
    int    v23;
    int    v24;
    int    v25;
    int    v26;
    int    v27;
    int    v28;
    int    v29;
    int    v30;
    int    v31;
    int    v32;
    char  *v33;
    int    v34;
    int    v35;
    int    v36;
    int    v37;
    int    v38;
    int    v39;
    int    v40;
    int    v41;
    int    v42;
    int    v43;
    void **v44;
    void  *v45;
    int    v46;
    int    v47;
    char  *Destination;
    int    parentScope;

    switch (thread->frames[thread->frameStackPtr].state) {
        case '2':
            if (token < 13 || token > 26) return -226;
            thread->frames[thread->frameStackPtr].varType = (short)token;
            thread->frames[thread->frameStackPtr].state   = 51;
            v46 = thread->frames[thread->frameStackPtr + 1].result;
            v47 = 12;
            if (++thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = (short)v47;
                thread->frames[thread->frameStackPtr + 1].result = v46 != 0;
                return 0;
            }
            return -203;

        case '3':
            switch (token) {
                case 1:
                case 2:
                case 5:
                    if (thread->frames[thread->frameStackPtr + 1].result) goto LABEL_26;
                    if ((thread->frames[thread->frameStackPtr].flags & 2) != 0) {
                        v18 = 0;
                    } else {
                        if ((thread->frames[thread->frameStackPtr].flags & 1) != 0) {
                            entryScopeIndex = thread->entryScopeIndex;
                        } else {
                            if (thread->isRoot && thread->frameStackPtr == 1) {
                                entryParentScope = thread->entryParentScope;
                            } else {
                                entryParentScope = thread->runtimeScope;
                            }
                            entryScopeIndex = entryParentScope;
                        }
                        v18 = entryScopeIndex;
                    }
                    parentScope = v18;
                    v44 = script_SymtablePtr_6B4970->VarFetchN_51294D(
                        v18, nameAddr, 0, 0, (size_t)nameLen);
                    v45 = script_SymtablePtr_6B4970->VarAllocN_5125EB(
                        v18,
                        nameAddr,
                        thread->frames[thread->frameStackPtr].varType - 13,
                        1,
                        (size_t)nameLen);
                    if (v45) {
                        if (v45 == (void *)v44 && parentScope != thread->runtimeScope) {
                            flags = thread->frames[thread->frameStackPtr].flags;
                            flags = (short)((unsigned char)(flags | 4)
                                             | (flags & ~0xFF));
                            thread->frames[thread->frameStackPtr].flags = flags;
                        }
                    LABEL_26:
                        switch (token) {
                            case 1:
                                --thread->frameStackPtr;
                                return 0;
                            case 2:
                                thread->frames[thread->frameStackPtr].state = 63;
                                thread->frames[thread->frameStackPtr].nameOffset =
                                    (int)(nameAddr - thread->codeBase);
                                thread->frames[thread->frameStackPtr].nameLength = nameLen;
                                v40 = thread->frames[thread->frameStackPtr + 1].result;
                                v41 = 8;
                                if (++thread->frameStackPtr < 50) {
                                    thread->frames[thread->frameStackPtr].state = (short)v41;
                                    thread->frames[thread->frameStackPtr + 1].result = v40 != 0;
                                    return 0;
                                }
                                result = -203;
                                break;
                            case 5:
                                v42 = thread->frames[thread->frameStackPtr + 1].result;
                                v43 = 12;
                                if (++thread->frameStackPtr < 50) {
                                    thread->frames[thread->frameStackPtr].state = (short)v43;
                                    thread->frames[thread->frameStackPtr + 1].result = v42 != 0;
                                    return 0;
                                }
                                result = -203;
                                break;
                            default:
                                return 0;
                        }
                    } else {
                        result = -200;
                    }
                    break;

                case 3:
                    thread->frames[thread->frameStackPtr].state = 61;
                    thread->frames[thread->frameStackPtr].nameOffset =
                        (int)(nameAddr - thread->codeBase);
                    thread->frames[thread->frameStackPtr].nameLength = nameLen;
                    v38 = thread->frames[thread->frameStackPtr + 1].result;
                    v39 = 8;
                    if (++thread->frameStackPtr < 50) {
                        thread->frames[thread->frameStackPtr].state = (short)v39;
                        thread->frames[thread->frameStackPtr + 1].result = v38 != 0;
                        return 0;
                    }
                    return -203;

                case 4:
                    thread->frames[thread->frameStackPtr].state = 52;
                    thread->frames[thread->frameStackPtr].nameOffset =
                        (int)(nameAddr - thread->codeBase);
                    thread->frames[thread->frameStackPtr].nameLength = nameLen;
                    v36 = thread->frames[thread->frameStackPtr + 1].result;
                    v37 = 15;
                    if (++thread->frameStackPtr < 50) {
                        thread->frames[thread->frameStackPtr].state = (short)v37;
                        thread->frames[thread->frameStackPtr + 1].result = v36 != 0;
                        return 0;
                    }
                    return -203;

                default:
                    return -228;
            }
            return result;

        case '4':
            if (token
                || ((thread->frames[thread->frameStackPtr].flags & 2) == 0
                        ? ((thread->frames[thread->frameStackPtr].flags & 1) == 0
                              ? (v14 = thread->entryParentScope)
                              : (v14 = thread->entryScopeIndex),
                           v15 = v14)
                        : (v15 = 0),
                    parentScope = v15,
                    script_CreateProc_51027D(
                        v15,
                        thread->entryScopeIndex,
                        thread->selfId,
                        &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset],
                        thread->frames[thread->frameStackPtr].nameLength,
                        nameAddr,
                        &nameAddr[nameLen])))
            {
                --thread->frameStackPtr;
                return 0;
            }
            return -200;

        case '=':
            if (token != 4) return -224;
            if (thread->frames[thread->frameStackPtr + 1].result) goto LABEL_88;
            if ((thread->frames[thread->frameStackPtr].flags & 2) != 0) {
                v13 = 0;
            } else {
                if ((thread->frames[thread->frameStackPtr].flags & 1) != 0) {
                    v12 = thread->entryScopeIndex;
                } else {
                    if (thread->isRoot && thread->frameStackPtr == 1) {
                        runtimeScope = thread->entryParentScope;
                    } else {
                        runtimeScope = thread->runtimeScope;
                    }
                    v12 = runtimeScope;
                }
                v13 = v12;
            }
            parentScope = v13;
            v33 = (char *)script_SymtablePtr_6B4970->VarFetchN_51294D(
                v13,
                &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset],
                0,
                0,
                (size_t)thread->frames[thread->frameStackPtr].nameLength);
            if (thread->frames[0].result <= 1) {
                v10 = 2;
            } else {
                v10 = thread->frames[0].result;
            }
            Destination = (char *)script_SymtablePtr_6B4970->VarAllocN_5125EB(
                parentScope,
                &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset],
                thread->frames[thread->frameStackPtr].varType - 13,
                v10,
                (size_t)thread->frames[thread->frameStackPtr].nameLength);
            if (!Destination) return -200;
            if (Destination == v33 && parentScope != thread->runtimeScope) {
                v6 = thread->frames[thread->frameStackPtr].flags;
                v6 = (short)((unsigned char)(v6 | 4) | (v6 & ~0xFF));
                thread->frames[thread->frameStackPtr].flags = v6;
            }
        LABEL_88:
            thread->frames[thread->frameStackPtr].state = 62;
            v31 = thread->frames[thread->frameStackPtr + 1].result;
            v32 = 13;
            if (++thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = (short)v32;
                thread->frames[thread->frameStackPtr + 1].result = v31 != 0;
                return 0;
            }
            return -203;

        case '>':
            switch (token) {
                case 1:
                    --thread->frameStackPtr;
                    return 0;
                case 2:
                    thread->frames[thread->frameStackPtr].state = 51;
                    v29 = thread->frames[thread->frameStackPtr + 1].result;
                    v30 = 12;
                    if (++thread->frameStackPtr >= 50) return -203;
                    thread->frames[thread->frameStackPtr].state = (short)v30;
                    thread->frames[thread->frameStackPtr + 1].result = v29 != 0;
                    return 0;
                case 3:
                    thread->frames[thread->frameStackPtr].state = 64;
                    thread->frames[thread->frameStackPtr].arrayIndex = 0;
                    v27 = thread->frames[thread->frameStackPtr + 1].result;
                    v28 = 8;
                    if (++thread->frameStackPtr >= 50) return -203;
                    thread->frames[thread->frameStackPtr].state = (short)v28;
                    thread->frames[thread->frameStackPtr + 1].result = v27 != 0;
                    return 0;
                case 4:
                    thread->frames[thread->frameStackPtr].state = 65;
                    thread->frames[thread->frameStackPtr].arrayIndex = 0;
                    v25 = thread->frames[thread->frameStackPtr + 1].result;
                    v26 = 8;
                    if (++thread->frameStackPtr >= 50) return -203;
                    thread->frames[thread->frameStackPtr].state = (short)v26;
                    thread->frames[thread->frameStackPtr + 1].result = v25 != 0;
                    break;
                default:
                    return -228;
            }
            return 0;

        case '?':
            if (thread->frames[thread->frameStackPtr + 1].result
                || (thread->frames[thread->frameStackPtr].flags & 4) != 0)
            {
                goto LABEL_59;
            }
            Destination = (char *)script_SymtablePtr_6B4970->VarFetchN_51294D(
                thread->runtimeScope,
                &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset],
                0,
                0,
                (size_t)thread->frames[thread->frameStackPtr].nameLength);
            if (!Destination) return -218;
            if (script_SymtablePtr_6B4970->VarSetVal_512BBF(
                    Destination, 0, thread->frames[0].result))
            {
                return -2;
            }
        LABEL_59:
            if (token != 2) {
                if (token == 3 || token == 8) {
                    --thread->frameStackPtr;
                    return 0;
                }
                return -228;
            }
            thread->frames[thread->frameStackPtr].state = 51;
            v34 = thread->frames[thread->frameStackPtr + 1].result;
            v35 = 12;
            if (++thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = (short)v35;
            thread->frames[thread->frameStackPtr + 1].result = v34 != 0;
            return 0;

        case '@':
            if (thread->frames[thread->frameStackPtr + 1].result
                || (thread->frames[thread->frameStackPtr].flags & 4) != 0)
            {
                goto LABEL_109;
            }
            Destination = (char *)script_SymtablePtr_6B4970->VarFetchN_51294D(
                thread->runtimeScope,
                &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset],
                0,
                0,
                (size_t)thread->frames[thread->frameStackPtr].nameLength);
            if (!Destination) return -218;
            v9 = thread->frames[0].result;
            arrayIndex = thread->frames[thread->frameStackPtr].arrayIndex;
            v7 = Destination;
            ++thread->frames[thread->frameStackPtr].arrayIndex;
            if (script_SymtablePtr_6B4970->VarSetVal_512BBF(
                    v7, arrayIndex, v9))
            {
                return -2;
            }
        LABEL_109:
            switch (token) {
                case 2:
                    v23 = thread->frames[thread->frameStackPtr + 1].result;
                    v24 = 8;
                    if (++thread->frameStackPtr >= 50) return -203;
                    thread->frames[thread->frameStackPtr].state = (short)v24;
                    thread->frames[thread->frameStackPtr + 1].result = v23 != 0;
                    break;
                case 6:
                    --thread->frameStackPtr;
                    break;
                case 7:
                    thread->frames[thread->frameStackPtr].state = 51;
                    v21 = thread->frames[thread->frameStackPtr + 1].result;
                    v22 = 12;
                    if (++thread->frameStackPtr >= 50) return -203;
                    thread->frames[thread->frameStackPtr].state = (short)v22;
                    thread->frames[thread->frameStackPtr + 1].result = v21 != 0;
                    break;
                default:
                    return -223;
            }
            return 0;

        case 'A':
            if (thread->frames[thread->frameStackPtr + 1].result
                || (thread->frames[thread->frameStackPtr].flags & 4) != 0)
            {
                goto LABEL_127;
            }
            Destination = (char *)script_SymtablePtr_6B4970->VarFetchN_51294D(
                thread->runtimeScope,
                &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset],
                0,
                (int *)&v20,
                (size_t)thread->frames[thread->frameStackPtr].nameLength);
            if (!Destination) return -218;
            if (strlen((const char *)(intptr_t)thread->frames[0].result) + 1 > v20) {
                return -235;
            }
            strcpy(Destination, (const char *)(intptr_t)thread->frames[0].result);
        LABEL_127:
            if (token == 2) {
                thread->frames[thread->frameStackPtr].state = 51;
                v19 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr >= 50) return -203;
                thread->frames[thread->frameStackPtr].state = 12;
                thread->frames[thread->frameStackPtr + 1].result = v19 != 0;
            } else {
                if (token != 3) return -228;
                --thread->frameStackPtr;
            }
            return 0;

        default:
            return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  HandleScope -- states 1-4 (function-call frame setup).             */
/* ------------------------------------------------------------------ */

/** @brief Binds caller's args[] to local variables in the callee scope. */
int __cdecl script_HandleScope_51663C(struct script_thread *thread,
                                       int token, char *nameAddr, int nameLen)
{
    int result;
    int v5;
    int v6;
    int v7;
    int v8;
    void *v9;

    switch (thread->frames[thread->frameStackPtr].state) {
        case 1:
            thread->frames[thread->frameStackPtr].state = 2;
            v8 = thread->frames[++thread->frameStackPtr].result;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = 14;
                thread->frames[thread->frameStackPtr + 1].result = v8 != 0;
                thread->frames[thread->frameStackPtr].arrayIndex = 0;
                goto LABEL_37;
            }
            result = -203;
            break;

        case 2:
            if (token == 1) {
                if (thread->frames[thread->frameStackPtr + 1].result
                    || !thread->ctrl[thread->frameStackPtr].argCount)
                {
                    thread->frames[thread->frameStackPtr].state = 0;
                    goto LABEL_37;
                }
                result = -229;
            } else {
                thread->frames[thread->frameStackPtr].state = 3;
                v7 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = 6;
                    thread->frames[thread->frameStackPtr + 1].result = v7 != 0;
                    goto LABEL_37;
                }
                result = -203;
            }
            break;

        case 3:
            if (token >= 13 && token <= 26) {
                thread->frames[thread->frameStackPtr].varType = (short)token;
                thread->frames[thread->frameStackPtr].state   = 4;
                v6 = thread->frames[++thread->frameStackPtr].result;
                if (thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = 12;
                    thread->frames[thread->frameStackPtr + 1].result = v6 != 0;
                    goto LABEL_37;
                }
                result = -203;
            } else {
                result = -226;
            }
            break;

        case 4:
            if (token < 5 || token > 6) {
                result = -222;
            } else {
                if (thread->frames[thread->frameStackPtr + 1].result) goto LABEL_28;
                if (thread->ctrl[thread->frameStackPtr].argReadIdx
                    >= thread->ctrl[thread->frameStackPtr].argCount)
                {
                    return -229;
                }
                v9 = script_SymtablePtr_6B4970->VarAllocN_5125EB(
                    thread->runtimeScope,
                    nameAddr,
                    thread->frames[thread->frameStackPtr].varType - 13,
                    1,
                    (size_t)nameLen);
                if (!v9) return -200;
                if (!script_SymtablePtr_6B4970->VarSetVal_512BBF(
                        v9,
                        0,
                        thread->ctrl[thread->frameStackPtr].args[
                            thread->ctrl[thread->frameStackPtr].argReadIdx]))
                {
                LABEL_28:
                    ++thread->ctrl[thread->frameStackPtr].argReadIdx;
                    if (token == 6) {
                        if (thread->frames[thread->frameStackPtr + 1].result
                            || thread->ctrl[thread->frameStackPtr].argReadIdx
                                == thread->ctrl[thread->frameStackPtr].argCount)
                        {
                            thread->frames[thread->frameStackPtr].state = 0;
                            goto LABEL_37;
                        }
                        result = -229;
                    } else {
                        thread->frames[thread->frameStackPtr].state = 3;
                        v5 = thread->frames[++thread->frameStackPtr].result;
                        if (thread->frameStackPtr < 50) {
                            thread->frames[thread->frameStackPtr].state = 6;
                            thread->frames[thread->frameStackPtr + 1].result = v5 != 0;
                            goto LABEL_37;
                        }
                        result = -203;
                    }
                } else {
                    result = -2;
                }
            }
            break;

        default:
        LABEL_37:
            result = 0;
            break;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  HandleControlFlow -- states 8 + 70-78 (= chars 'F'..'N').          */
/* ------------------------------------------------------------------ */

/** @brief Expression evaluation + function-call argument collection. */
int __cdecl script_HandleControlFlow_516B91(struct script_thread *thread)
{
    int    result;
    short  flags;
    short  v3;
    short  v4;
    int    v6;
    int    v7;
    int    v8;
    int    v9;
    short  v10;
    int    v11;
    int    v12;
    int    v13 = 0;
    int    v14 = 0;
    int    v15;
    int    v16;
    int    v17;
    int    v18;
    int    v19;
    int    v20;
    int    v21;
    int    v22;
    int    v23;
    int    scopeCounter;
    int    v25;
    int    v26;
    int    v27;
    int    v28;
    int    v29;
    int    v30;
    int    v31;
    int    v32;
    int    v33;
    int    v34;
    int    v35;
    void **v36;
    int    outPtr = 0;
    struct script_ctrl_frame *cf = &thread->ctrl[thread->frameStackPtr];

    switch (thread->frames[thread->frameStackPtr].state) {
        case 'F':
            if (thread->lastToken) {
                thread->frames[0].result = 1;
                --thread->frameStackPtr;
                return thread->lastToken;
            }
            thread->frames[thread->frameStackPtr].state = 71;
            v31 = thread->frames[thread->frameStackPtr + 1].result;
            v32 = 9;
            if (++thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = (short)v32;
                thread->frames[thread->frameStackPtr + 1].result = v31 != 0;
                return 0;
            }
            return -203;

        case 'G':
            switch (thread->lastToken) {
                case 1:
                case 0xD:
                case 0xE:
                    switch (thread->lastToken) {
                        case 0xE:
                            flags = thread->frames[thread->frameStackPtr].flags;
                            flags = (short)((unsigned char)(flags | 8) | (flags & ~0xFF));
                            thread->frames[thread->frameStackPtr].flags = flags;
                            break;
                        case 0xD:
                            v3 = thread->frames[thread->frameStackPtr].flags;
                            v3 = (short)((unsigned char)(v3 | 0x10) | (v3 & ~0xFF));
                            thread->frames[thread->frameStackPtr].flags = v3;
                            break;
                        case 1:
                            ++thread->ctrl[thread->frameStackPtr].scopeCounter;
                            break;
                    }
                    v29 = thread->frames[thread->frameStackPtr + 1].result;
                    v30 = 9;
                    if (++thread->frameStackPtr >= 50) return -203;
                    thread->frames[thread->frameStackPtr].state = (short)v30;
                    thread->frames[thread->frameStackPtr + 1].result = v29 != 0;
                    return 0;

                case 2:
                case 3:
                    if (!thread) return -216;
                    thread->frames[thread->frameStackPtr].varType    = thread->lastToken;
                    thread->frames[thread->frameStackPtr].nameOffset = thread->tokenData1;
                    thread->frames[thread->frameStackPtr].nameLength = thread->tokenData2;
                    thread->frames[thread->frameStackPtr].state      = 73;
                    v25 = thread->frames[thread->frameStackPtr + 1].result;
                    v26 = 14;
                    if (++thread->frameStackPtr >= 50) return -203;
                    thread->frames[thread->frameStackPtr].state = (short)v26;
                    thread->frames[thread->frameStackPtr + 1].result = v25 != 0;
                    thread->frames[thread->frameStackPtr].arrayIndex = 0;
                    return 0;

                case 4:
                    outPtr = thread->tokenData1;
                    goto LABEL_40;

                case 5:
                    cf = &thread->ctrl[thread->frameStackPtr];
                    cf->operands[cf->operandPtr].nameOffset = thread->tokenData1;
                    cf->operands[cf->operandPtr].nameLength = thread->tokenData2;
                    cf->operands[cf->operandPtr].arrayIndex = -1;
                    v35 = script_ResolveVar_518BCB(
                        thread,
                        &thread->codeBase[thread->tokenData1],
                        thread->tokenData2,
                        0,
                        0,
                        &outPtr);
                    if (!v35) goto LABEL_40;
                    return v35;

                case 6:
                    thread->frames[thread->frameStackPtr].nameOffset = thread->tokenData1;
                    thread->frames[thread->frameStackPtr].nameLength = thread->tokenData2;
                    thread->frames[thread->frameStackPtr].state      = 72;
                    v27 = thread->frames[thread->frameStackPtr + 1].result;
                    v28 = 8;
                    if (++thread->frameStackPtr >= 50) return -203;
                    thread->frames[thread->frameStackPtr].state = (short)v28;
                    thread->frames[thread->frameStackPtr + 1].result = v27 != 0;
                    return 0;

                case 7:
                    if (thread->frames[thread->frameStackPtr + 1].result) goto LABEL_40;
                    v35 = script_InternString_518207(
                        thread,
                        &thread->codeBase[thread->tokenData1],
                        thread->tokenData2,
                        &outPtr);
                    if (!v35) goto LABEL_40;
                    return v35;

                case 8:
                    outPtr = (int)(intptr_t)&thread->codeBase[thread->tokenData1];
                    goto LABEL_40;

                case 9:
                case 0xA:
                    goto LABEL_22;

                case 0xB:
                case 0xC:
                    v4 = thread->frames[thread->frameStackPtr].flags;
                    v4 = (short)((unsigned char)(v4 | 1) | (v4 & ~0xFF));
                    thread->frames[thread->frameStackPtr].flags = v4;
                LABEL_22:
                    outPtr = 0;
                    goto LABEL_40;

                default:
                    return -205;
            }

        case 'H':
            if (thread->lastToken != 4) return -224;
            cf = &thread->ctrl[thread->frameStackPtr];
            cf->operands[cf->operandPtr].nameOffset =
                thread->frames[thread->frameStackPtr].nameOffset;
            cf->operands[cf->operandPtr].nameLength =
                thread->frames[thread->frameStackPtr].nameLength;
            cf->operands[cf->operandPtr].arrayIndex = thread->frames[0].result;
            if (cf->operands[cf->operandPtr].arrayIndex < 0) return -235;
            v35 = script_ResolveVar_518BCB(
                thread,
                &thread->codeBase[thread->frames[thread->frameStackPtr].nameOffset],
                thread->frames[thread->frameStackPtr].nameLength,
                thread->frames[0].result,
                1,
                &outPtr);
            if (v35) return v35;
        LABEL_40:
            cf = &thread->ctrl[thread->frameStackPtr];
            cf->operands[cf->operandPtr].scopeMarker = cf->scopeCounter;
            cf->operands[cf->operandPtr++].resolvedValue = outPtr;
            if (cf->operandPtr >= 15) return -206;
            cf->operands[cf->operandPtr].nameOffset = -1;
            scopeCounter = cf->scopeCounter;
            thread->frames[thread->frameStackPtr].state = 76;
            v22 = thread->frames[thread->frameStackPtr + 1].result;
            v23 = 14;
            if (++thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = (short)v23;
            thread->frames[thread->frameStackPtr + 1].result = v22 != 0;
            thread->frames[thread->frameStackPtr].arrayIndex = (short)scopeCounter;
            return 0;

        case 'I':
            cf = &thread->ctrl[thread->frameStackPtr];
            cf->argCount = 0;
            thread->frames[thread->frameStackPtr].nameOffset = thread->tokenData1;
            thread->frames[thread->frameStackPtr].nameLength = thread->tokenData2;
            if (thread->lastToken) goto LABEL_67;
            thread->frames[thread->frameStackPtr].state = 74;
            v20 = thread->frames[thread->frameStackPtr + 1].result;
            v21 = 8;
            if (++thread->frameStackPtr >= 50) return -203;
            thread->frames[thread->frameStackPtr].state = (short)v21;
            thread->frames[thread->frameStackPtr + 1].result = v20 != 0;
            return 0;

        case 'J':
            if (thread->lastToken != 2 && thread->lastToken != 1) return -222;
            cf = &thread->ctrl[thread->frameStackPtr];
            if (cf->argCount >= 16) return -229;
            cf->args[cf->argCount++] = thread->frames[0].result;
            if (thread->lastToken == 2) {
                v18 = thread->frames[thread->frameStackPtr + 1].result;
                v19 = 8;
                if (++thread->frameStackPtr < 50) {
                    thread->frames[thread->frameStackPtr].state = (short)v19;
                    thread->frames[thread->frameStackPtr + 1].result = v18 != 0;
                    return 0;
                }
                return -203;
            } else if (thread->lastToken == 1) {
            LABEL_67:
                thread->useParentScope = 0;
                v35 = script_CallBuiltin_518651(
                    thread,
                    thread->frames[thread->frameStackPtr].nameOffset,
                    thread->frames[thread->frameStackPtr].nameLength,
                    &outPtr);
                if (v35) {
                    return v35;
                }
                thread->frames[thread->frameStackPtr].state =
                    thread->useParentScope != 0 ? 78 : 75;
                return 0;
            } else {
                return -222;
            }

        case 'K':
            outPtr = thread->frames[0].result;
            goto LABEL_40;

        case 'L':
            if (thread->lastToken) {
                v35 = script_ReduceStack_518E5D(thread, 29);
                if (v35) return v35;
                cf = &thread->ctrl[thread->frameStackPtr];
                if (thread->frames[thread->frameStackPtr + 1].result) {
                    v7 = 0;
                } else {
                    /* &frames[17*fp+49].arrayIndex + 5*operandPtr (DWORD step)
                     * resolves to operands[operandPtr-1].resolvedValue --
                     * the result slot occupied by ReduceStack's reduction. */
                    v7 = (cf->operandPtr >= 1)
                            ? cf->operands[cf->operandPtr - 1].resolvedValue
                            : 0;
                }
                thread->frames[0].result = v7;
                --thread->frameStackPtr;
                return thread->lastToken;
            }
            thread->frames[thread->frameStackPtr].state = 77;
            v16 = thread->frames[thread->frameStackPtr + 1].result;
            v17 = ((thread->frames[thread->frameStackPtr++].flags & 1) != 0) + 10;
            if (thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = (short)v17;
                thread->frames[thread->frameStackPtr + 1].result = v16 != 0;
                return 0;
            }
            return -203;

        case 'M':
            cf = &thread->ctrl[thread->frameStackPtr];
            if (thread->lastToken != 28 && thread->lastToken != 27) {
                if (thread->lastToken == 26 && !cf->scopeCounter--) {
                    return -209;
                }
                goto LABEL_107;
            }
            if (thread->frames[thread->frameStackPtr + 1].result) goto LABEL_107;
            /* operands[operandPtr-1] -- the LHS of the unary post-op. */
            if (cf->operandPtr < 1
                || cf->operands[cf->operandPtr - 1].nameOffset < 0)
            {
                return -230;
            }
            v36 = script_SymtablePtr_6B4970->VarFetchN_51294D(
                thread->runtimeScope,
                &thread->codeBase[cf->operands[cf->operandPtr - 1].nameOffset],
                &v13,
                &v14,
                (size_t)cf->operands[cf->operandPtr - 1].nameLength);
            if (!v36) goto LABEL_107;
            v12 = (cf->operands[cf->operandPtr - 1].arrayIndex >= 0);
            v15 = (v14 > 1);
            if (cf->operands[cf->operandPtr - 1].arrayIndex >= 0) {
                v6 = cf->operands[cf->operandPtr - 1].arrayIndex;
            } else {
                v6 = 0;
            }
            v11 = (thread->lastToken != 28) ? 1 : -1;
            if (v15 && !v12) return -237;
            if (v15 || !v12) {
                outPtr = script_SymtablePtr_6B4970->VarGetVal_512A8A(
                    v36, v6);
                script_SymtablePtr_6B4970->VarSetVal_512BBF(
                    v36, v6, v11 + outPtr);
            LABEL_107:
                if (thread->lastToken != 28 && thread->lastToken != 27) {
                    v35 = script_ReduceStack_518E5D(thread, thread->lastToken);
                    if (v35) return v35;
                }
                cf = &thread->ctrl[thread->frameStackPtr];
                if (thread->lastToken == 26
                    || thread->lastToken == 28
                    || thread->lastToken == 27)
                {
                    v10 = cf->scopeCounter;
                    thread->frames[thread->frameStackPtr].state = 76;
                    v9 = thread->frames[++thread->frameStackPtr].result;
                    if (thread->frameStackPtr < 50) {
                        thread->frames[thread->frameStackPtr].state = 14;
                        thread->frames[thread->frameStackPtr + 1].result = v9 != 0;
                        thread->frames[thread->frameStackPtr].arrayIndex = v10;
                        return 0;
                    }
                    return -203;
                } else {
                    cf->operators[cf->operatorPtr++] = (short)thread->lastToken;
                    if (cf->operatorPtr < 15) {
                        thread->frames[thread->frameStackPtr].state = 71;
                        v8 = thread->frames[++thread->frameStackPtr].result;
                        if (thread->frameStackPtr < 50) {
                            thread->frames[thread->frameStackPtr].state = 9;
                            thread->frames[thread->frameStackPtr + 1].result = v8 != 0;
                            return 0;
                        }
                        return -203;
                    } else {
                        return -208;
                    }
                }
            }
            switch (v13) {
                case 10:
                    *((unsigned char *)*v36 + v6) =
                        (unsigned char)(*((char *)*v36 + v6) + v11);
                    goto LABEL_107;
                case 11:
                    *((short *)*v36 + v6) = (short)(*((short *)*v36 + v6) + v11);
                    goto LABEL_107;
                case 12:
                case 13:
                    *((int *)*v36 + v6) = *((int *)*v36 + v6) + v11;
                    goto LABEL_107;
                default:
                    result = -237;
                    break;
            }
            return result;

        case 'N':
            goto LABEL_67;

        default:
            cf = &thread->ctrl[thread->frameStackPtr];
            cf->operandPtr     = 0;
            cf->operatorPtr    = 0;
            cf->scopeCounter   = 0;
            cf->operands[0].nameOffset = -1;
            thread->frames[thread->frameStackPtr].flags = 0;
            thread->frames[thread->frameStackPtr].state = 70;
            v33 = thread->frames[thread->frameStackPtr + 1].result;
            v34 = 14;
            if (++thread->frameStackPtr < 50) {
                thread->frames[thread->frameStackPtr].state = (short)v34;
                thread->frames[thread->frameStackPtr + 1].result = v33 != 0;
                thread->frames[thread->frameStackPtr].arrayIndex = 0;
                return 0;
            }
            return -203;
    }
}
