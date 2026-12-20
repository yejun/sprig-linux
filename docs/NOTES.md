# Notes

How Sprig Linux is set up for a small emulated PC, and what was found on the way. Times are from the Tab5 PC
(tiny386 on an ESP32-P4), where every emulated instruction is costly: the choices below mostly save guest
instructions, memory, or both.

## Kernel

`make ARCH=i386 tinyconfig` plus `tiny386.config` and `dma.config` (and `fb.config` for the graphics console):

- **Pentium-class CPU** (`M586TSC`): Linux 7.3 no longer supports the 486.
- **Loaded at 1 MB**: linuxstart jumps to 1 MB, so it gets the bzImage (in a raw vmlinux.bin of a 7.x kernel the
  entry point isn't at its start), and `PHYSICAL_START` is 1 MB (tinyconfig's 16 MB is past the end of a small
  guest).
- **32-bit time system calls** (`COMPAT_32BIT_TIME`): musl on i386 makes them; without them BusyBox's init loops on
  `sigtimedwait` and takes half the CPU.
- **100 Hz, no ticks when idle**: every timer interrupt is costly to emulate. The clock is the PIT: the kernel can't
  calibrate tiny386's TSC (the host's nanoseconds); making the TSC the clock made starting programs 50% slower
  (RDTSC is a slow instruction for the emulator).
- **16 MB of RAM** (`mem_size`; 18 MB until v1.8.1): on the Tab5 the emulator's cache of translated code takes what
  the guest leaves, and a boot runs three times more code than the cache held at 18 MB, so it was emptied and
  filled 13 times. Boots, medians on the Tab5 with 18 / 17 / 16 / 14 / 12 MB: 29.0 / 27.6 / 24.3 / 21.9 / 21.2 s;
  100 starts of `/bin/true` took over 6 s in 9 of 20 runs at 18 MB, 2 of 12 at 16 MB. Steady work is the same
  (gzip of BusyBox 15.7 s at every size). Linux has 6.5 MB available after boot instead of 8.3.
- **No old-style ptys** (`LEGACY_PTYS`): 512 devices made at boot took 10 s.
- **Compiled for speed** (`-O2`), not size: most of a program's start is kernel code. 60 starts of `/bin/true` took
  6.0 s instead of 8.1 s; the price is memory (the kernel's code 5.0 MB instead of 3.6). Measured again in v1.8.0:
  compiled for size the kernel takes 1.4 MB less memory and boots as fast, but 100 starts of `/bin/true` took
  10-16 s instead of ~4.8 s.
- **tinyconfig's leftovers off**: defaults tiny386 can't use (USB HID, wireless, touchpad protocols, EFI partitions,
  initrd and its decompressors, extra disk schedulers, some debugging interfaces; the list in `tiny386.config`). The
  graphics kernel takes 600 KB less memory (11.5 -> 11.8 MB free on the Tab5), its file 340 KB less; boots and
  program starts as fast. Still on because other options need them: perf events (x86), `DEBUG_KERNEL` (`EXPERT`).
- **ext4 with a journal**, for ext2 too: the emulated PC is often reset or switched off while it runs, and ext2
  without fsck got corrupted.
- The kernel command line has `pata_legacy.probe_mask=1`: looking for disks at the other five legacy ports took 3 s.
- **The disk by bus-master DMA** (`dma.config`: PCI, `ata_generic`): on a firmware whose emulated PIIX3 IDE
  controller has its bus master, a read or write moves its sectors to or from memory in one go, with one interrupt,
  instead of libata's PIO a sector at a time: on the Tab5, disk reads 3.7 -> ~4.1 MB/s and writes ~18% faster (the
  rest of a read is the kernel's own page-cache work). The firmware turns the controller on; on one that doesn't,
  `ata_generic` leaves it and `pata_legacy` takes the disk with PIO as before (the built-in command line has
  `ata_generic.all_generic_ide=1 pata_legacy.all=1`), so the kernel works with old and new firmware alike.
  `ata_piix` was tried first: it needs the PIIX's decode bits, which no BIOS sets here, and holds the ports even when
  it finds the channels disabled.

## Root file system

- BusyBox, static against musl, built with `zig cc -target x86-linux-musl -mcpu=pentium` (BusyBox's `tc` doesn't
  build with current kernel headers). Its applets are linked into `/bin` and `/sbin` at the first start.
- The swap file is filled (not zeros) and the file system has 4 KB blocks: mke2fs leaves zero blocks out of files,
  and the kernel refuses a swap file with holes.
- `rcS` uses shell built-ins where it can (starting a program costs the guest ~170 ms), doesn't wait for the DHCP
  address (9 s), prints a line per step, and sets the console to warnings only before the prompt.
- Services are off unless turned on: `sshd enable` puts a link to `/etc/init.d/sshd` in `/etc/rc.d`, which `rcS`
  starts at boot. The SSH server isn't needed by most sessions, and root has no password at first.
- tcc links programs statically by default: a tcc linked to musl's shared library crashed on every compile, and a
  static tcc can't load it (so no `tcc -run` with shared libraries).

## Console

- **Text** (`tiny386-linux.ini`): VGA text mode, the fastest.
- **Graphics** (`FB=1`, `tiny386-linux-fb.ini`): linuxstart sets VBE 800 x 600 with 256 colours (`vga=0x303`),
  maps the linear frame buffer and describes it to the kernel as a VESA frame buffer for vesafb; 100 x 37
  characters and the boot logo. It needs 1 MB of video memory (`vga_mem_size`). `quiet` would hide the logo.
- Scrolling pans instead of redrawing every character: fbcon's legacy acceleration code and vesafb moving the display
  start with the Bochs VBE interface's Y offset (`video=vesafb:ypan`, patches/0003). The kernel bug that stood in
  the way (`bit_putcs` drew nothing below `yres`; also seen in QEMU) is fixed in Linux since 7.3.4, so patches/0001
  is gone.
- patches/0004: vesafb has tiny386's 2D engine (where the emulator has one, port 0xf1e0) fill, copy and draw the
  console's glyphs instead of the kernel drawing them pixel by pixel; elsewhere nothing changes.
- patches/0008: for runs of ordinary 8x16 glyphs on the 8-bit console, fbcon gives the engine the screen's cells
  and the font and it draws the text itself (command 4; an engine without it refuses once and the kernel goes on
  as before; `vesafb.t386_text=0` turns it off). On the Tab5 a full page of text takes 28% less time and a
  scrolling colour listing 25% less; single characters written here and there take as long as before.
- The cursor doesn't blink (`rcS`): blinking runs kernel code 5 times a second, enough to push programs being started
  out of the emulator's translated code (starting several programs in turn took 60% longer).
- BusyBox's `top` redraws in place (busybox-patches/0001) instead of clearing the screen at each refresh.
- At the prompt `rcS` resets the scroll region: while the logo is up, the console keeps its rows out of scrolling.

## Shutdown

- `poweroff` writes "Shutdown" to Bochs' shutdown port (0x8900; patches/0007), as the BIOS's APM does under DOS: the
  kernel starts without BIOS calls, so it has no APM. tiny386 then turns the PC off.
- `rcK` (init's shutdown action) stops the enabled services, ends the programs, turns the swap file off, unmounts
  /dev/pts and /tmp and remounts the root file system read-only, so the next start needs no journal recovery.

## Network

eth0 is the PC's ISA NE2000 (0x300, IRQ 9), configured by DHCP in the background. On the Tab5 PC the guest gets
192.168.77.2 from the Tab5, reaches the internet through it, and the Tab5's ports 2222, 2323 and 8080 lead to the
guest's 22, 23 and 80. BusyBox's `wget` does https but doesn't check certificates.
