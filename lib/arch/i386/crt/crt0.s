.intel_syntax noprefix

.globl _start
_start:
	call _init

	mov eax, [esp]
	mov ebx, [esp + 4]
	push ebx
	push eax
	call stdio_init
	add esp, 16

	mov eax, [esp]
	mov ebx, [esp + 4]
	push ebx
	push eax

	call main

	add esp, 8

	mov ebx, eax
	mov eax, 5
	int 0x80
