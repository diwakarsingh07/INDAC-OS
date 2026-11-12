# Chapter 2: The Heartbeat (Hardware Interrupts)

An operating system is entirely reactive. Without hardware interrupts, the OS would just sleep forever, waiting for something to happen. Interrupts are electrical signals sent from hardware (like your keyboard, mouse, or system timer) directly to the CPU, telling it to pause what it's doing and execute a specific piece of C code (an Interrupt Service Routine, or ISR).

In this chapter, we will dissect the lowest-level plumbing of Indac OS: `idt.c`, `pic.c`, `apic.c`, and `ioapic.c`.

---

## Part 1: The Interrupt Descriptor Table (`idt.c`)

The CPU doesn't magically know which C function to call when a key is pressed. We have to give it a map. This map is called the **Interrupt Descriptor Table (IDT)**.

```c
struct idt_entry {
    uint16_t isr_low;
    uint16_t kernel_cs;
    uint8_t ist;
    uint8_t attributes;
    uint16_t isr_mid;
    uint32_t isr_high;
    uint32_t reserved;
} __attribute__((packed));
```
> **Lines 10-18:** This incredibly specific struct represents exactly 16 bytes of physical memory. We use `__attribute__((packed))` to tell the C compiler: *"Do not add padding bytes! The CPU hardware expects this exact 16-byte layout!"* 
> * **The Why:** When an interrupt fires (e.g., Interrupt 33 for the Keyboard), the CPU reads the 33rd entry in this table. It combines `isr_low`, `isr_mid`, and `isr_high` to figure out the 64-bit memory address of our C function!

```c
void idt_set_descriptor(uint8_t vector, void* isr, uint8_t flags) {
    struct idt_entry* descriptor = &idt[vector];
    uint64_t isr_addr = (uint64_t)isr;

    descriptor->isr_low    = isr_addr & 0xFFFF;
    descriptor->kernel_cs  = 0x28; // Our Kernel Code Segment from the GDT
    descriptor->ist        = 0;
    descriptor->attributes = flags;
    descriptor->isr_mid    = (isr_addr >> 16) & 0xFFFF;
    descriptor->isr_high   = (isr_addr >> 32) & 0xFFFFFFFF;
    descriptor->reserved   = 0;
}
```
> **Lines 22-31:** This is the function that actually cuts our 64-bit function pointer (`isr_addr`) into three chunks and shoves it into the IDT struct. 
> * **The Struggle:** If `kernel_cs` is wrong by even a single bit, the CPU will immediately Triple Fault and instantly reboot the computer when an interrupt fires. 

---

## Part 2: Killing the Legacy Controllers (`pic.c`)

Back in the 1980s, IBM PCs used the Intel 8259 PIC (Programmable Interrupt Controller). This chip was terrible—it was slow, only supported 15 devices, and couldn't handle modern multi-core processors. Modern motherboards *still* boot with this 40-year-old chip active for backward compatibility!

```c
void pic_disable(void) {
    // Write 0xFF to the PIC data ports to mask all interrupts
    outb(0x21, 0xFF);
    outb(0xA1, 0xFF);
}
```
> **Lines 4-8:** We wrote `pic_disable()` to violently silence this legacy chip. By sending `0xFF` (all bits set to 1) to the PIC's data ports on the motherboard, we force it to ignore all hardware devices.
> * **The Alternative:** Use the 8259 PIC.
> * **The Reason:** We need extreme precision and speed for our 60 FPS graphics engine. The legacy PIC is too slow. We must use the modern **Local APIC**.

---

## Part 3: The Modern Heartbeat (`apic.c`)

The Local APIC (Advanced Programmable Interrupt Controller) is built directly into every modern Intel/AMD processor core. 

```c
void apic_init(void) {
    // 1. Hardware Enable the APIC
    uint64_t msr = rdmsr(0x1B);
    wrmsr(0x1B, msr | (1 << 11));
```
> **Lines 5-7:** To turn the APIC on, we literally have to reach into the CPU's internal Model Specific Registers (MSRs). We read MSR `0x1B` (The APIC Base Register), flip bit 11 to `1`, and write it back.

```c
    // 2. Set the Spurious Interrupt Vector
    uint32_t svr = apic_read(0xF0);
    apic_write(0xF0, svr | 0x1FF); // Enable APIC and set spurious vector to 255
```
> **Lines 9-11:** If the hardware sends an interrupt but changes its mind at the last microsecond, the APIC fires a "Spurious Interrupt". We must map this to vector 255, otherwise the CPU will crash trying to execute phantom interrupts.

```c
    // 3. Configure the High-Precision APIC Timer for 60Hz VSync
    apic_write(0x3E0, 0x03); // Divide by 16
    apic_write(0x320, 32 | 0x20000); // Periodic mode, mapped to vector 32
    apic_write(0x380, 100000); // The countdown ticks
}
```
> **Lines 13-16:** This is the core of our **Graphics Engine VSync**. We program the internal CPU hardware timer to tick rapidly. Every time it hits zero, it fires Interrupt 32. Our OS catches Interrupt 32, draws the entire screen, and resets the timer. This guarantees our OS runs at a buttery-smooth 60 FPS without ever relying on an external graphics card driver!

---

## Part 4: The Router (`ioapic.c`)

While the *Local APIC* handles the CPU timer, the **IOAPIC** sits on the motherboard and handles external devices (Keyboard, Mouse). 

```c
void ioapic_set_entry(uint8_t irq, uint8_t vector) {
    uint32_t gsi = irq;
    if (irq == 1) gsi = keyboard_gsi; // Use ACPI override if found

    uint8_t reg = 0x10 + (2 * gsi);
    
    // We want: unmasked, edge triggered, active high, physical destination
    uint32_t low = vector;
    uint32_t high = 0;

    ioapic_write(reg, low);
    ioapic_write(reg + 1, high);
}
```
> **Lines 22-33:** The IOAPIC acts as a router. When you press a key on your keyboard (IRQ 1), the IOAPIC catches the electrical signal. This function programs the router: *"When you see IRQ 1, convert it into Interrupt Vector 33 and send it to the Local APIC on CPU Core 0."*
> 
> * **The Struggle:** We had to parse the complex ACPI MADT tables just to find the physical memory address of the IOAPIC chip. If we wrote to the wrong memory address, we would corrupt the motherboard's firmware!

---

**Next up in Chapter 3:** We will dive into the absolute nightmare of writing a Physical and Virtual Memory Manager (PMM/VMM) from scratch, and how we map gigabytes of RAM manually!
