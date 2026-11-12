#pragma once
#include <stdint.h>

struct interrupt_frame {
    uint64_t ip;
    uint64_t cs;
    uint64_t flags;
    uint64_t sp;
    uint64_t ss;
};

__attribute__((interrupt)) void keyboard_isr(struct interrupt_frame *frame);
__attribute__((interrupt)) void mouse_isr(struct interrupt_frame *frame);
__attribute__((interrupt)) void timer_isr(struct interrupt_frame *frame);
