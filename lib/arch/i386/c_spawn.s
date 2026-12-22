.intel_syntax noprefix

.globl c_los_spawn
c_los_spawn:
    push ebp
    push ebx
    push esi
    push edi

    # esp + 0  = edi
    # esp + 4  = esi
    # esp + 8  = ebx
    # esp + 12 = ebp
    # esp + 16 = return address
    # esp + 20 = path
    # esp + 24 = argc
    # esp + 28 = argv
    # esp + 32 = handles
    # esp + 36 = stdio_red
    # esp + 40 = out_handle

    mov eax, 8
    mov ebx, [esp + 20]
    mov ecx, [esp + 24]
    mov edx, [esp + 28]
    mov esi, [esp + 32]
    mov edi, [esp + 36]
    mov ebp, [esp + 40]

    int 0x80

    mov ebp, [esp + 12]

    pop edi
    pop esi
    pop ebx
    add esp, 4 # Skip saved ebp

    ret
