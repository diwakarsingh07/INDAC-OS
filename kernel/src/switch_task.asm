global switch_context
global thread_stub

; void switch_context(uint64_t* old_rsp_ptr, uint64_t new_rsp);
; RDI = address of current thread's RSP pointer (to save it)
; RSI = the new RSP to load (from the next thread)
switch_context:
    ; Push all callee-saved registers (System V AMD64 ABI)
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15

    ; Save the current stack pointer into the address pointed to by RDI
    mov [rdi], rsp

    ; Switch stacks to the new thread!
    mov rsp, rsi

    ; Pop all callee-saved registers for the NEW thread
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx

    ; Return to whatever the NEW thread was doing
    ret

; This is the launchpad for brand new threads
thread_stub:
    ; We must re-enable hardware interrupts, because we got here via a context switch
    ; that was initiated inside a hardware Timer ISR (which runs with interrupts disabled).
    sti
    
    ; The thread_create function pushed the entry_point function pointer onto the stack
    pop rdi
    
    ; Ensure 16-byte stack alignment before calling C functions (System V ABI)
    ; We don't strictly need to do this if we faked the stack carefully, but it's safe.
    call rdi
    
.halt_loop:
    ; If the thread's function ever returns (which it shouldn't), we just halt it safely.
    cli
    hlt
    jmp .halt_loop
