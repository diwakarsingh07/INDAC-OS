<div align="center">
  <img src="logo.png" alt="Indac OS Logo" width="400">
  <h1>🚀 Indac OS</h1>
  <p><b>A modern, 64-bit Bare-Metal Operating System built completely from scratch in C & Assembly.</b></p>
</div>

---

## 🌟 About The Project
**Indac OS** is an independent operating system that does not rely on Linux, Windows, or any existing kernels. It talks directly to the hardware! Featuring a custom software-rendering graphics engine, hardware interrupt routing (IOAPIC), and a beautifully designed glassmorphism GUI, Indac OS pushes the boundaries of what a solo-developed hobby OS can look like.

## 🎯 Goal & Mission
My mission with Indac OS is to prove that modern, premium aesthetics don't require massive graphic drivers or heavy existing architectures. The goal is to build an ecosystem that looks like 2026, but runs entirely on raw, bare-metal C code. 
I want to inspire other students and developers to look under the hood of their computers and understand how operating systems truly work at the lowest hardware level.

## 🧗‍♂️ The Challenges I Faced
Building an OS from scratch is not for the faint of heart. Some of the most brutal challenges I conquered include:
- **The PS/2 Race Condition:** A massive hardware bug where the OS was reading configuration bytes faster than the motherboard's PS/2 controller could write them, permanently locking up the mouse and keyboard!
- **Memory Management (Paging):** Wrestling with the PML4 translation tables to map physical RAM to virtual memory without causing immediate CPU Triple Faults.
- **Floating Point Math in the Kernel:** Realizing that the OS kernel doesn't have floating-point units (SSE/AVX) enabled by default, forcing me to rewrite entire graphics algorithms (like drop shadows and gradients) using insanely fast integer math!

## 🔮 Will this OS Survive?
Many hobby operating systems die after a few weeks. **Indac OS will survive.** 
It has already survived the hardest parts of OS development (Interrupts, Memory Management, and Hardware Drivers). Because the foundation is built on solid, modern principles (like APIC timers and double-buffered VSync), the OS is incredibly stable. As long as there is hardware to run it on, Indac OS will keep evolving!

## 🤝 How to Help
If you love low-level programming or UI/UX design, I would love your help!
- **Code:** Fork the repo and help me write drivers (we need an AHCI SATA driver!).
- **Design:** Help design more beautiful glassmorphism apps for our custom Window Manager.
- **Test:** Run the OS in QEMU or on real hardware and submit bug reports!

---

## 👦 About Me
Hey! I am Diwakar of **17 years**when building this OS, I am reading in **Class 11 student** building this entire operating system from my room in **Gaya, Bihar (India)** 🇮🇳. 
While most people my age are playing video games, scrolling reels, enjoying, texting, I decided I want to make a **independent** system for my **country**, for a worst geopolitical condition whenever it happens, And for this I start building this Indac OS, to make my **country INDIA** geo-tech independent and ready for worst condition. I am deeply passionate about low-level computer science, C programming, python, ai, electric mechanics, and nature's law (not made by humans) and pushing my own hardware i.e. my **Brain** beyond it's limit.

If you like what I'm building, please give this repository a ⭐!
If intrested contact me on my gmail : techpyaihhub@gmail.com[email_address]
or on whatsapp with username : @imdiwakarsharma[whatsapp]

## TRYING TO IMPROVE MY README WRITING SKILL!!.
------------X--------------X---------------X--------------X-------------