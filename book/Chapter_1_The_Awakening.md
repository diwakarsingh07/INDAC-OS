# Chapter 1: The Awakening (Boot & Setup)

Welcome to the very first chapter of the Indac OS architecture. Every operating system in existence—whether it's Windows, Linux, or macOS—starts as a dead piece of silicon. The process of waking that silicon up and teaching it how to execute code is called "Booting".

In this chapter, we will go line-by-line through the very first files executed by our OS: `limine.cfg` and `main.c`. We will explore why we made these choices, what the alternatives were, and the brutal hardware bugs we faced right out of the gate.

---

## Part 1: The Bootloader (`limine.cfg`)

When you press the power button, your computer's motherboard (the BIOS/UEFI) wakes up. However, the motherboard doesn't know how to run an Operating System. It only knows how to run a "Bootloader".

We chose to use the **Limine Bootloader**. 
* **The Alternative:** We could have written our own custom bootloader in 16-bit real-mode Assembly, or used the legacy GRUB bootloader.
* **The Reason:** Writing a custom bootloader takes months, and you get stuck in 16-bit mode. GRUB is bloated. Limine is modern, incredibly fast, and drops us straight into 64-bit Long Mode with a fully initialized Graphics Framebuffer.

Here is the exact configuration file we wrote:

```ini
TIMEOUT=0
```
> **Line 1:** We set `TIMEOUT=0` so the bootloader doesn't wait for user input. It boots Indac OS instantly.

```ini
:Indac OS
    PROTOCOL=limine
```
> **Lines 3-4:** This defines our OS entry. We tell the bootloader to use the `limine` protocol, which is a modern standard for passing hardware information to the kernel.

```ini
    KERNEL_PATH=boot:///kernel/myos.bin
```
> **Line 5:** This tells the bootloader exactly where our compiled C kernel is located on the hard drive.

---

## Part 2: The Kernel Entry (`main.c`)

Once Limine loads `myos.bin` into physical RAM, it jumps to our C code. This is where `main.c` begins.

```c
#include <stdint.h>
#include <stddef.h>
```
> **Lines 1-2:** Because we are a "Bare Metal" OS, we **do not have the Standard C Library**. We cannot `#include <stdio.h>` or `<stdlib.h>`. We can only include freestanding headers that define basic integer types (like `uint32_t`).

```c
// Limine Requests
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST,
    .revision = 0
};
```
> **Lines 4-8:** This is a crucial piece of magic. By placing this struct in our kernel, we are secretly passing a message to the Limine Bootloader *before the kernel even runs*. We are asking Limine: *"Please set up the graphics card and give us a pointer to the screen pixels."* 
> 
> * **The Alternative:** Writing an NVIDIA or AMD graphics driver from scratch (tens of millions of lines of code). 
> * **The Reason:** We used this "Linear Framebuffer" request to bypass massive drivers and use CPU Software Rendering instead.

### The Entry Function
```c
void _start(void) {
    if (framebuffer_request.response == NULL || framebuffer_request.response->framebuffer_count < 1) {
        asm volatile("cli; hlt");
    }
```
> **Lines 10-13:** This is the literal start of our OS. The very first thing we do is check if Limine successfully gave us a screen to draw on. If it failed, we use inline Assembly `cli; hlt` (Clear Interrupts, Halt CPU) to freeze the computer forever.

```c
    terminal_init(framebuffer_request.response->framebuffers[0]);
    terminal_print("Booting Indac OS...\n");
```
> **Lines 15-16:** We initialize our custom text-rendering engine (which draws 8x8 pixels to the screen) and print our very first message!

### Hardware Initialization
```c
    gdt_init();
    idt_init();
```
> **Lines 18-19:** We initialize the Global Descriptor Table (GDT) to set up memory segmentation, and the Interrupt Descriptor Table (IDT) so the CPU knows what to do if a hardware device sends a signal (like a keyboard press) or if the code crashes (Page Fault).

```c
    pmm_init();
    vmm_init(hhdm_offset);
    heap_init();
```
> **Lines 21-23:** The Memory Management subsystem (covered in Chapter 3).

### The Great PS/2 Race Condition Bug
This next section of `main.c` was the source of one of the most frustrating bugs in the entire development of Indac OS. Modern motherboards (UEFI) disable legacy PS/2 keyboards and mice. We had to manually turn them back on.

**The Original (Buggy) Code:**
```c
    outb(0x64, 0x20);      // Read Config
    io_wait();             // Wait 1 microsecond
    uint8_t config = inb(0x60);
    config |= 3;           // Enable IRQs
    outb(0x64, 0x60);      // Write Config
    io_wait();
    outb(0x60, config);
```
> **The Problem:** We originally used `io_wait()`, which delays for about 1 microsecond. However, the hardware PS/2 controller takes up to **2 milliseconds** to respond! Because our C code was too fast, we were reading garbage data (`0xFF`), flipping bits, and writing that garbage right back into the motherboard. This permanently locked up the PS/2 controller on boot, killing the mouse and keyboard entirely!

**The Fixed Code:**
```c
    // Wait for input buffer to be clear
    while (inb(0x64) & 2);
    outb(0x64, 0x20);      
    
    // Wait for output buffer to be full before reading
    while ((inb(0x64) & 1) == 0);
    uint8_t config = inb(0x60);
    
    config |= 3; 
    
    while (inb(0x64) & 2);
    outb(0x64, 0x60);      
    
    while (inb(0x64) & 2);
    outb(0x60, config);
```
> **The Solution:** We replaced the arbitrary delays with **Hardware Polling**. We wrote `while` loops that constantly check the PS/2 Status Register (`0x64`) to see if the hardware is ready. This fixed the bug permanently.

### The Infinite Loop
```c
    asm volatile("sti");
    
    while (1) {
        if (vsync_tick) {
            vsync_tick = 0;
            // ... Draw Desktop or Lockscreen
            gui_swap_buffers();
        }
        asm volatile("hlt");
    }
}
```
> **Lines 314-343:** Finally, we enable hardware interrupts (`sti`). The OS enters an infinite `while(1)` loop. 
> Notice the `hlt` instruction at the end. This is critical. Without `hlt`, the OS would use 100% CPU power spinning in a circle. By using `hlt`, we tell the CPU to go to sleep. It uses 0% power until a hardware interrupt (like the 60Hz APIC VSync timer, or a keypress) wakes it up. It renders the frame, and goes right back to sleep!

---

**Next up in Chapter 2:** We will dive deep into the Heartbeat of the OS—how we built the APIC timers and routed hardware interrupts!
