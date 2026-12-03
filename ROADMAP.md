# Roadmap

## VFS and ramfs

- VFS nodes with `open`/`read`/`write`/`readdir`, mount points
- ramfs on the heap as the first filesystem
- `ls`, `cat`, `write`, `mkdir` in the shell
- an initrd loaded by GRUB as a multiboot2 module

With that the initrd can carry real user binaries, and Sparks can finally run
programs that aren't compiled into it.

## User space, round two

- an ELF loader to replace the flat binaries in programs.S
- user programs in C with a tiny libc (syscall wrappers, printf)
- `read` from the keyboard, `sleep`, `spawn`/`wait`
- NX on user data, SMEP and SMAP

## Later

- ATA/AHCI and an on-disk filesystem
- APIC, then SMP
- per-window dirty rectangles in the wm
- apps in ring 3 talking to the wm through syscalls
