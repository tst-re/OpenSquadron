/**
 * @file memcpy.c
 * @brief Insane block-copy routine (memcpy_lib_5506D0 and its worker).
 *
 * Both functions are x86 assembly in the original and are transcribed
 * instruction for instruction (naked functions with inline asm), so that the
 * register behaviour (all registers restored, EAX = size on return from the
 * wrapper) is the original's.
 *
 * Original source file: not known.
 */

#include "memcpy/memcpy.h"

/* memcpy_lib_5506D0: forwards (dst, src, size) to the worker; EAX = size on return. */
__declspec(naked)
void __cdecl memcpy_lib_5506D0(char *dst, char *src, unsigned int size)
{
    (void)dst; (void)src; (void)size;
    __asm {
        push ebp
        mov  ebp, esp
        mov  eax, [ebp + 16]        ; size
        push eax
        mov  ecx, [ebp + 12]        ; src
        push ecx
        mov  edx, [ebp + 8]         ; dst
        push edx
        call memcpy_lib_aligned_550CB0
        add  esp, 12
        pop  ebp
        ret
    }
}

/* memcpy_lib_aligned_550CB0: size & 3 bytes first, then size >> 2 dwords. */
__declspec(naked)
void __cdecl memcpy_lib_aligned_550CB0(char *dst, char *src, unsigned int size)
{
    (void)dst; (void)src; (void)size;
    __asm {
        push ebp
        mov  ebp, esp
        push ebx
        push esi
        push edi
        pushad
        mov  edi, [ebp + 8]         ; dst
        mov  esi, [ebp + 12]        ; src
        mov  ecx, [ebp + 16]        ; size
        and  ecx, 3
        rep  movsb
        mov  ecx, [ebp + 16]
        shr  ecx, 2
        rep  movsd
        popad
        pop  edi
        pop  esi
        pop  ebx
        pop  ebp
        ret
    }
}
