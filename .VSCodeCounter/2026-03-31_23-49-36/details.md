# Details

Date : 2026-03-31 23:49:36

Directory d:\\mit os\\clone\\hjmos\\kernel

Total : 53 files,  2915 codes, 196 comments, 394 blanks, all 3505 lines

[Summary](results.md) / Details / [Diff Summary](diff.md) / [Diff Details](diff-details.md)

## Files
| filename | language | code | comment | blank | total |
| :--- | :--- | ---: | ---: | ---: | ---: |
| [kernel/bcache.c](/kernel/bcache.c) | C | 126 | 5 | 8 | 139 |
| [kernel/bcache.h](/kernel/bcache.h) | C++ | 27 | 0 | 4 | 31 |
| [kernel/block.h](/kernel/block.h) | C++ | 9 | 0 | 2 | 11 |
| [kernel/context.c](/kernel/context.c) | C | 1 | 0 | 1 | 2 |
| [kernel/context.h](/kernel/context.h) | C++ | 22 | 0 | 2 | 24 |
| [kernel/cpu.c](/kernel/cpu.c) | C | 20 | 0 | 4 | 24 |
| [kernel/cpu.h](/kernel/cpu.h) | C++ | 16 | 0 | 5 | 21 |
| [kernel/elf.h](/kernel/elf.h) | C++ | 37 | 4 | 5 | 46 |
| [kernel/entry.S](/kernel/entry.S) | GAS/AT&T x86/x64 | 18 | 0 | 4 | 22 |
| [kernel/exe.c](/kernel/exe.c) | C | 130 | 7 | 12 | 149 |
| [kernel/exe.h](/kernel/exe.h) | C++ | 13 | 0 | 2 | 15 |
| [kernel/flash.c](/kernel/flash.c) | C | 41 | 3 | 6 | 50 |
| [kernel/flash.h](/kernel/flash.h) | C++ | 28 | 2 | 7 | 37 |
| [kernel/inode.c](/kernel/inode.c) | C | 81 | 3 | 7 | 91 |
| [kernel/inode.h](/kernel/inode.h) | C++ | 29 | 2 | 4 | 35 |
| [kernel/kernel.ld](/kernel/kernel.ld) | LinkerScript | 31 | 0 | 7 | 38 |
| [kernel/kernelvec.S](/kernel/kernelvec.S) | GAS/AT&T x86/x64 | 95 | 0 | 8 | 103 |
| [kernel/kmem.c](/kernel/kmem.c) | C | 44 | 7 | 5 | 56 |
| [kernel/kmem.h](/kernel/kmem.h) | C++ | 12 | 0 | 3 | 15 |
| [kernel/main.c](/kernel/main.c) | C | 79 | 1 | 3 | 83 |
| [kernel/myprintf.c](/kernel/myprintf.c) | C | 276 | 5 | 32 | 313 |
| [kernel/myprintf.h](/kernel/myprintf.h) | C++ | 10 | 0 | 2 | 12 |
| [kernel/plic.c](/kernel/plic.c) | C | 23 | 6 | 7 | 36 |
| [kernel/plic.h](/kernel/plic.h) | C++ | 25 | 4 | 7 | 36 |
| [kernel/proc.c](/kernel/proc.c) | C | 104 | 5 | 8 | 117 |
| [kernel/proc.h](/kernel/proc.h) | C++ | 78 | 3 | 8 | 89 |
| [kernel/riscv.h](/kernel/riscv.h) | C++ | 275 | 34 | 56 | 365 |
| [kernel/scheduler.c](/kernel/scheduler.c) | C | 68 | 4 | 5 | 77 |
| [kernel/scheduler.h](/kernel/scheduler.h) | C++ | 9 | 0 | 2 | 11 |
| [kernel/sleeplock.c](/kernel/sleeplock.c) | C | 22 | 2 | 2 | 26 |
| [kernel/sleeplock.h](/kernel/sleeplock.h) | C++ | 13 | 0 | 3 | 16 |
| [kernel/spinlock.c](/kernel/spinlock.c) | C | 20 | 3 | 4 | 27 |
| [kernel/spinlock.h](/kernel/spinlock.h) | C++ | 13 | 0 | 4 | 17 |
| [kernel/start.c](/kernel/start.c) | C | 23 | 8 | 6 | 37 |
| [kernel/string.c](/kernel/string.c) | C | 64 | 10 | 10 | 84 |
| [kernel/string.h](/kernel/string.h) | C++ | 8 | 0 | 2 | 10 |
| [kernel/swtch.S](/kernel/swtch.S) | GAS/AT&T x86/x64 | 32 | 0 | 7 | 39 |
| [kernel/syscall.c](/kernel/syscall.c) | C | 79 | 0 | 4 | 83 |
| [kernel/syscall.h](/kernel/syscall.h) | C++ | 13 | 0 | 3 | 16 |
| [kernel/syscall\_num.h](/kernel/syscall_num.h) | C++ | 3 | 0 | 0 | 3 |
| [kernel/sysproc.c](/kernel/sysproc.c) | C | 64 | 0 | 6 | 70 |
| [kernel/timer.c](/kernel/timer.c) | C | 19 | 3 | 6 | 28 |
| [kernel/timer.h](/kernel/timer.h) | C++ | 5 | 0 | 3 | 8 |
| [kernel/trampoline.S](/kernel/trampoline.S) | GAS/AT&T x86/x64 | 92 | 0 | 11 | 103 |
| [kernel/trap.c](/kernel/trap.c) | C | 105 | 6 | 8 | 119 |
| [kernel/trap.h](/kernel/trap.h) | C++ | 11 | 0 | 0 | 11 |
| [kernel/types.h](/kernel/types.h) | C++ | 11 | 0 | 2 | 13 |
| [kernel/uart.c](/kernel/uart.c) | C | 36 | 13 | 5 | 54 |
| [kernel/uart.h](/kernel/uart.h) | C++ | 27 | 0 | 8 | 35 |
| [kernel/virtio.c](/kernel/virtio.c) | C | 185 | 30 | 29 | 244 |
| [kernel/virtio.h](/kernel/virtio.h) | C++ | 90 | 10 | 15 | 115 |
| [kernel/vmem.c](/kernel/vmem.c) | C | 226 | 15 | 27 | 268 |
| [kernel/vmem.h](/kernel/vmem.h) | C++ | 27 | 1 | 3 | 31 |

[Summary](results.md) / Details / [Diff Summary](diff.md) / [Diff Details](diff-details.md)