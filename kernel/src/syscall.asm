global syscall_entry
extern syscall_handler
extern syscall_kernel_stack

section .text
align 16
syscall_entry:
    ; When 'syscall' is executed:
    ; RCX = User's RIP (return address)
    ; R11 = User's RFLAGS
    ; The CPU switched to Kernel CS/SS, BUT RSP is still the User's stack pointer!
    
    ; 1. Swap GS (if we used GS for per-cpu data, but we don't, so we skip it)
    
    ; 2. Save the User RSP securely
    ; Since we can't push to the User stack (it might be invalid), we must load the Kernel Stack.
    ; But we need a scratch register to do that. We can temporarily swap RSP with our global variable!
    
    ; Wait, we can't easily swap without a scratch register.
    ; AMD64 gives us `swapgs`, but we haven't set up the GS base MSR.
    ; Instead, since we are single-core, we can just save RSP to a fixed memory address!
    
    ; Let's just save the user RSP to a known global variable 'syscall_user_stack'.
    mov [rel syscall_user_stack], rsp
    
    ; 3. Load the Kernel Stack
    mov rsp, [rel syscall_kernel_stack]
    
    ; 4. Save User state (System V ABI arguments: RDI, RSI, RDX, R10, R8, R9)
    ; Syscall instruction destroys RCX (holds RIP) and R11 (holds RFLAGS).
    ; The syscall number is passed in RAX.
    ; We need to push the caller-saved registers in case the C handler clobbers them.
    push rcx ; Save return RIP
    push r11 ; Save RFLAGS
    
    ; 5. Call the C Handler
    ; RAX contains the syscall number. We will pass it as the first argument (RDI).
    ; System V C ABI arguments: RDI, RSI, RDX, RCX, R8, R9.
    ; Note: The syscall ABI passes 4th arg in R10, but C ABI expects it in RCX.
    
    push rdi ; Save actual RDI (arg1)
    push rsi ; Save actual RSI (arg2)
    push rdx ; Save actual RDX (arg3)
    push r10 ; Save actual R10 (arg4)
    push r8  ; Save actual R8 (arg5)
    push r9  ; Save actual R9 (arg6)
    
    ; Shuffle arguments for the C function
    mov r9, r8      ; arg6
    mov r8, r10     ; arg5
    mov rcx, rdx    ; arg4
    mov rdx, rsi    ; arg3
    mov rsi, rdi    ; arg2
    mov rdi, rax    ; arg1 (syscall number)
    
    call syscall_handler
    
    ; 6. Restore User state
    pop r9
    pop r8
    pop r10
    pop rdx
    pop rsi
    pop rdi
    
    pop r11 ; Restore RFLAGS
    pop rcx ; Restore return RIP
    
    ; 7. Restore User RSP
    mov rsp, [rel syscall_user_stack]
    
    ; 8. Return to User Space!
    ; 'sysretq' performs the hardware transition back to Ring 3.
    sysretq

global jump_to_ring3
jump_to_ring3:
    ; Save current kernel stack for future syscalls!
    ; (Since this function never returns, we can just use its stack frame as the syscall base)
    mov [rel syscall_kernel_stack], rsp

    ; This function drops privileges and jumps to Ring 3 using iretq!
    ; Arguments: RDI = User RIP (Entry Point), RSI = User RSP (Stack)
    
    ; We must push a fake interrupt frame onto the stack, then execute iretq.
    ; iretq expects: SS, RSP, RFLAGS, CS, RIP
    
    ; SS: User Data Segment (Offset 0x18). We must OR it with 3 (RPL=3) -> 0x1B
    push 0x1B
    
    ; RSP: User Stack Pointer
    push rsi
    
    ; RFLAGS: Enable Interrupts (IF=1) -> 0x202
    push 0x202
    
    ; CS: User Code Segment (Offset 0x20). We must OR it with 3 (RPL=3) -> 0x23
    push 0x23
    
    ; RIP: User Entry Point
    push rdi
    
    ; Clear general purpose registers to prevent data leaks to User Space
    xor rax, rax
    xor rbx, rbx
    xor rcx, rcx
    xor rdx, rdx
    xor r8, r8
    xor r9, r9
    xor r10, r10
    xor r11, r11
    xor r12, r12
    xor r13, r13
    xor r14, r14
    xor r15, r15
    xor rbp, rbp
    
    iretq

section .data
syscall_user_stack: dq 0

global raw_exception_stub
raw_exception_stub:
    cli
    ; We are in the exception handler. Just halt the CPU to freeze the VM.
    ; If the VM freezes instead of Triple Faulting, we successfully caught it!
.spin:
    hlt
    jmp .spin
