.intel_syntax noprefix

.globl interrupt_enable
interrupt_enable:
	sti
	ret

.globl interrupt_disable
interrupt_disable:
	cli
	ret

.globl interrupt_exception_handler_wrapper
interrupt_exception_handler_wrapper:
	pushad

	xor eax, eax
	mov ax, ds
	push eax

	mov ax, 0x10
	mov ds, ax
	mov es, ax
	mov fs, ax
	mov gs, ax

	push esp
	cld
	call interrupt_exception_handler
	pop eax

	cmp byte ptr [SCHED_DO_RESCHED], 0
	je .no_resched

	# Only preempt hardware IRQs
	cmp dword ptr [esp + 36], 32
	jb .no_resched

	# Only preempt when returning to Ring 3
	test dword ptr [esp + 48], 3
	jz .no_resched

	# Only preempt if the interrupted code had interrupts enabled
	test dword ptr [esp + 52], 0x200
	jz .no_resched

	mov byte ptr [SCHED_DO_RESCHED], 0
	call schedule

.no_resched:
	pop eax
	mov ds, ax
	mov es, ax
	mov fs, ax
	mov gs, ax

	popad
	add esp, 8

	iret
