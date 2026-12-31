.intel_syntax noprefix

.globl sched_arch_switch_context_helper
sched_arch_switch_context_helper:
        mov eax, [esp + 4]
        mov edx, [esp + 8]

        test eax, eax
        jz .load_next

        mov [eax + 0],  ebx
        mov [eax + 4],  esi
        mov [eax + 8],  edi
        mov [eax + 12], ebp
        mov [eax + 16], esp
        mov dword ptr [eax + 20], offset .resume_here

.load_next:
        mov ebx, [edx + 0]
        mov esi, [edx + 4]
        mov edi, [edx + 8]
        mov ebp, [edx + 12]
        mov esp, [edx + 16]
        jmp [edx + 20]

.resume_here:
        ret

.globl sched_arch_entry_kernel
sched_arch_entry_kernel:
        call sched_get_current
        mov eax, [eax + 8]
        mov eax, [eax + 24]

        sti
        call eax

        push 0
        push 0
        call sched_remove_process
.kernel_hang:
        hlt
        jmp .kernel_hang

.globl sched_arch_entry_user
sched_arch_entry_user:
        call sched_get_current
        mov eax, [eax + 8]

        movzx ecx, word ptr [eax + 38]
        movzx edx, word ptr [eax + 36]
        mov ebx, [eax + 32]
        mov edi, [eax + 28]

        mov ds, cx
        mov es, cx
        mov fs, cx
        mov gs, cx

        push ecx
        push ebx
        pushfd
        or dword ptr [esp], 0x200
        push edx
        push edi
        iret
