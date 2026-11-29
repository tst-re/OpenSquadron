/**
 * @file memset.c
 * @brief Insane block-fill routine (memset_lib_550B60 and its chunked worker).
 *
 * Both functions are x86 assembly in the original and are transcribed
 * instruction for instruction (naked functions with inline asm), because the
 * worker takes an extra register argument (EAX) that C cannot express and the
 * wrapper returns that EAX.
 *
 * Original source file: not known.
 */

#include "memset/memset.h"

/* memset_lib_550B60: EAX = size, then call the worker with (dst, value, size). */
__declspec(naked)
int __cdecl memset_lib_550B60(char *dst, char value, int size)
{
    (void)dst; (void)value; (void)size;
    __asm {
        push ebp
        mov  ebp, esp
        mov  eax, [ebp + 16]        ; size -> EAX (the value returned)
        push eax                    ; size
        mov  cl, [ebp + 12]
        push ecx                    ; value
        mov  edx, [ebp + 8]
        push edx                    ; dst
        call memset_lib_chunked_550CE0
        add  esp, 12
        pop  ebp
        ret
    }
}

/* memset_lib_chunked_550CE0: EAX is preserved (pushad / popad). */
__declspec(naked)
void __cdecl memset_lib_chunked_550CE0(char *dst, char value, int size)
{
    (void)dst; (void)value; (void)size;
    __asm {
        push ebp
        mov  ebp, esp
        push ebx
        push esi
        push edi
        pushad
        mov  edi, [ebp + 8]         ; dst
        mov  al, [ebp + 12]         ; value
        mov  ecx, [ebp + 16]        ; size
        mov  ah, al                 ; replicate value into all four bytes of EAX
        shl  eax, 8
        mov  al, ah
        shl  eax, 8
        mov  al, ah
        cmp  ecx, 20000
        jl   tail
    block:                          ; blocks of 5000 dwords while more than 20000 bytes remain
        push ecx
        mov  ecx, 5000
        rep  stosd
        pop  ecx
        sub  ecx, 20000
        cmp  ecx, 20000
        jg   block
    tail:
        test ecx, 3
        jz   dwords
        push ecx
        and  ecx, 3                 ; size & 3 bytes first
        rep  stosb
        pop  ecx
    dwords:
        shr  ecx, 2                 ; then size >> 2 dwords
        rep  stosd
        popad
        pop  edi
        pop  esi
        pop  ebx
        pop  ebp
        ret
    }
}
