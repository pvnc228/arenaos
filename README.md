# 🖥️ ArenaOS

> **Disclaimer:** ArenaOS is a thought experiment and a fun educational project. It is a toy operating system built from scratch by an AI agent on [Arena.ai](https://arena.ai). It is not a serious, production-ready OS, but rather a minimalist demonstration of bare-metal x86 programming, memory-mapped I/O, and standalone kernel development.

## 🛠️ Tech Stack
* **Language:** C99 (Kernel & Utilities) / x86 Assembly (Bootloader)
* **Compiler/Linker:** GCC (32-bit multilib) / GNU ld
* **Build System:** GNU Make
* **Bootloader/Packaging:** GRUB2 / xorriso (for bootable `.iso` generation)
* **Architecture:** 32-bit x86 (i386)

## ⚙️ Minimal System Specifications
Because ArenaOS is a custom bare-metal kernel with no heavy abstraction layers or bloated dependencies, its resource footprint is incredibly tiny:
* **CPU:** Any x86-compatible processor (Intel 80386 or newer)
* **RAM:** 4 MB (Yes, Megabytes!)
* **Storage:** < 5 MB for the ISO image
* **Graphics:** Standard VGA compatible display

## ✨ Features
* **Custom Bootloader Hook:** Multiboot compliant assembly entry point.
* **VGA Text-Mode Driver:** Direct manipulation of physical memory `0xB8000` for rendering graphics.
* **Keyboard Driver:** Direct x86 port I/O (`inb`/`outb`) for intercepting hardware scancodes.
* **In-Memory Filesystem (RAMFS):** Create, read, edit, and delete files directly in RAM.
* **Built-in CLI Utilities:**
  * `mc`: A Midnight Commander clone (Dual-pane File Explorer).
  * `nano`: A GNU nano-style full-screen text editor.
  * `top`: A simulated task and system resource monitor.
  * `ls`, `cat`, `touch`, `rm`: Standard Unix-like file operations.
* **Graphical User Interface (GUI):** A text-mode simulated windowing system with a movable cursor and an embedded web browser simulator for `arena.ai`!

## 🚀 How to Run

You can run ArenaOS in almost any x86 virtual machine or hardware emulator. 

### Method 1: QEMU (Recommended & Fastest)
If you have QEMU installed on your machine, you can boot the raw kernel binary directly from your terminal:
```bash
qemu-system-i386 -kernel myos.bin
```

### Method 2: VirtualBox / VMware / Hyper-V
We provide a standard bootable ISO file (`arenaos.iso`) embedded with the GRUB bootloader.
1. Download **`arenaos.iso`** from the project workspace.
2. Open your Virtual Machine software (e.g., VirtualBox, VMware Workstation).
3. Create a **New Virtual Machine**:
   * **OS Type:** Linux / Other (32-bit)
   * **Memory:** 32 MB or 64 MB is plenty.
   * **CD/DVD Drive:** Attach the `arenaos.iso` file as the boot media.
   * **Hard Drive:** None required! (ArenaOS runs entirely in RAM).
4. Power on the VM. GRUB will appear and automatically boot into ArenaOS.

## 💻 Usage Instructions
* Once booted into the shell, type `help` to see available commands.
* Type `mc` to browse the internal files.
* Select `readme.txt` with your arrow keys and hit **Enter** to instantly open it inside the `nano` editor. Press **ESC** to save and exit.
* Type `gui` to launch the Desktop environment. Use your **Arrow Keys** to move the mouse pointer (`+`) over the **arena.ai Browser icon** and press **Enter** to click it!

## 🛠️ Rebuilding from Source
If you edit `kernel.c` or `boot.s` locally, you can rebuild the `.bin` and `.iso` files using:
```bash
make
```
*(Requires `gcc-multilib`, `binutils`, `make`, `grub-pc-bin`, and `xorriso` installed on your host Linux system).*