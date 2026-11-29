# HJMOS

北邮操作系统实践大作业，一个基于 RISC-V 架构的简单操作系统内核。

## 项目简介

HJMOS 是一个教学用的操作系统内核项目，旨在帮助理解操作系统核心原理。内核运行在 RISC-V 64 位架构上，使用 SV39 三级页表，支持多核（多 hart）调度，实现了进程管理、虚拟内存、文件系统、系统调用、设备驱动等基本功能。

## 功能特性

- **多核启动**：支持多 hart 并行初始化，SMP 架构
- **进程管理**：支持 fork/exec/exit/wait，进程创建、调度、上下文切换
- **虚拟内存**：SV39 三级页表，独立用户地址空间，内核直映射
- **动态内存**：sbrk 系统调用，支持用户态 malloc/free
- **文件系统**：三层索引 inode（直接块 + 一次间址 + 二次间址），支持目录与文件读写
- **调度器**：基于时间片的多进程轮转调度
- **系统调用**：exec、exit、fork、wait、sbrk、open、read、write、close、mkdir、unlink、chdir 等
- **设备驱动**：UART 串口驱动（中断模式）、Virtio-blk 磁盘驱动
- **中断处理**：PLIC 中断控制器，定时器中断，外部设备中断
- **同步原语**：自旋锁、睡眠锁
- **用户程序**：Shell、ls、cat、mkdir、rm、touch、vi 等，通过 Flash 镜像加载

## 编译运行

### 环境要求

- RISC-V 工具链：`riscv64-unknown-elf-gcc`
- QEMU：`qemu-system-riscv64`

### 编译与运行

```bash
make            # 全量编译 + 启动 QEMU
make qemu       # 同上
make run        # 直接启动 QEMU（不重新编译）
make kernel     # 只编译内核
make flash      # 只编译 flash.img
make fs         # 只编译 fs.img
make hjm        # 全量编译后清理中间文件（只保留 kernel/fs.img/flash.img）
make clean      # 清理所有构建产物
```

退出 QEMU：`Ctrl+A` 然后按 `X`

可配置 CPU 核心数（默认 4）：

```bash
make CPUS=2
```

## 文件系统

HJMOS 实现了一个基于 virtio-blk 磁盘的简易文件系统：

- **磁盘布局**：块0(保留) → 块1(超级块) → 日志区 → inode区 → 位图区 → 数据区
- **三层索引 inode**：12 个直接块 + 256 个一次间址块 + 65536 个二次间址块
- **文件系统镜像**：由 `tools/mkfs` 从 `txt/` 目录构建 `fs.img`
- **运行时修改持久化**：QEMU 使用 `cache=writethrough`，确保写操作立即持久化到磁盘镜像

### 文件系统命令

| 命令  | 功能                     |
| ----- | ------------------------ |
| ls    | 列出目录内容             |
| cat   | 显示文件内容             |
| mkdir | 创建目录                 |
| rm    | 删除文件                 |
| cd    | 切换目录                 |
| touch | 创建新的 .txt 文件       |
| vi    | 编辑 .txt 文件（简易vi） |

## 项目结构

```
.
├── kernel/              # 内核源码
│   ├── entry.S          # 启动入口，设置栈，调用 start
│   ├── start.c          # M 模式到 S 模式过渡
│   ├── main.c           # 内核主函数，初始化各子系统
│   ├── proc.c/h         # 进程管理
│   ├── scheduler.c/h    # 进程调度（轮转）
│   ├── vmem.c/h         # 内核虚拟内存
│   ├── kmem.c/h         # 物理内存页分配
│   ├── uservmem.c/h     # 用户进程地址空间管理
│   ├── trap.c/h         # 中断/异常处理
│   ├── trampoline.S     # 用户态-内核态切换页
│   ├── syscall.c/h      # 系统调用分发
│   ├── sysproc.c        # 进程相关系统调用实现
│   ├── sysfile.c        # 文件系统系统调用实现
│   ├── fs.c/h           # 文件系统核心（inode/bmap/balloc/dirlookup）
│   ├── file.c/h         # 文件描述符与打开文件表
│   ├── log.c/h          # 写前日志（暂未启用）
│   ├── bcache.c/h       # 磁盘块缓存
│   ├── fcntl.h          # 文件控制常量（O_RDONLY 等）
│   ├── block.h          # 块大小与文件系统参数
│   ├── uart.c/h         # UART 串口驱动
│   ├── virtio.c/h       # Virtio 块设备驱动
│   ├── plic.c/h         # PLIC 中断控制器
│   ├── flash.c/h        # Flash 程序存储
│   ├── exe.c/h          # ELF 加载与 exec 实现
│   ├── spinlock.c/h     # 自旋锁
│   ├── sleeplock.c/h    # 睡眠锁
│   ├── string.c/h       # 内核字符串操作
│   └── ...
├── user/                # 用户程序
│   ├── main.c           # init 进程，fork 后 exec shell
│   ├── shell.c          # 命令行 Shell（支持 cd、路径跟踪、help）
│   ├── ls.c             # 列目录
│   ├── cat.c            # 显示文件内容
│   ├── mkdir.c          # 创建目录
│   ├── rm.c             # 删除文件
│   ├── touch.c          # 创建 .txt 文件
│   ├── vi.c             # 简易 vi 文本编辑器
│   ├── sleep.c          | Sleep 测试程序
│   ├── usys.S           # 系统调用封装（ecall）
│   ├── userlib.h        # 系统调用声明
│   ├── userio.h         # I/O 辅助声明
│   └── ustring.h        # 用户态字符串操作
├── tools/
│   ├── mkflash.c        # Flash 镜像打包工具
│   └── mkfs.c           # 文件系统镜像构建工具
├── txt/                 # 示例文本文件（打包入 fs.img）
└── Makefile
```

## 系统架构

### 启动流程

1. **entry.S** — QEMU 加载内核至 `0x80000000`，`_entry` 为每个 hart 分配栈后调用 `start()`
2. **start.c** — 配置 M 模式寄存器，将中断/异常委托给 S 模式，通过 `mret` 跳转至 `main()`
3. **main.c** — hart 0 初始化所有子系统（UART、内存、页表、进程、设备驱动、文件系统），其余 hart 等待后初始化本地状态，最终所有 hart 进入 `scheduler()`

### 内存布局

| 区域         | 地址                                            |
| ------------ | ----------------------------------------------- |
| 内核基址     | `0x80000000` (KERNBASE)                         |
| 物理内存上限 | `0x88000000` (128MB, PHYSTOP)                   |
| Trampoline   | `MAXVA - PGSIZE`（用户/内核共享的 trap 切换页） |
| Trapframe    | `TRAMPOLINE - PGSIZE`（进程 trap 帧）           |
| Buffer       | `TRAMPOLINE - 2*PGSIZE`（进程用户缓冲区）       |
| 进程内核栈   | `TRAMPOLINE - ((p)+1)*2*PGSIZE - PGSIZE`        |

### 进程管理

- 轮转调度（Round-Robin），每个 CPU 独立运行调度器
- 进程状态：UNUSED → USED → RUNNABLE → RUNNING → SLEEPING → ZOMBIE
- 每个进程拥有独立的用户页表、内核栈、trapframe、打开文件表和上下文
- 上下文切换通过 `swtch()` 汇编函数保存/恢复寄存器
- fork 时复制地址空间和文件描述符表

### 系统调用

| 编号 | 名称   | 功能               |
| ---- | ------ | ------------------ |
| 1    | exec   | 执行新程序         |
| 2    | exit   | 退出进程           |
| 3    | fork   | 创建子进程         |
| 4    | wait   | 等待子进程退出     |
| 5    | uart   | UART 读写          |
| 6    | sleep  | 休眠指定时间       |
| 7    | net    | 网络收发（未完成） |
| 8    | open   | 打开文件           |
| 9    | read   | 读取文件           |
| 10   | write  | 写入文件           |
| 11   | close  | 关闭文件           |
| 12   | fstat  | 获取文件状态       |
| 13   | mkdir  | 创建目录           |
| 14   | unlink | 删除文件           |
| 15   | chdir  | 切换目录           |
| 16   | dup    | 复制文件描述符     |
| 17   | sbrk   | 调整进程地址空间   |
| 30   | debug  | 调试输出           |

用户程序通过 `ecall` 指令触发系统调用，调用号存入 `a7` 寄存器，参数存入 `a0`-`a5`，返回值写入 `a0`。

### 用户程序加载

用户程序编译为独立 ELF 二进制（链接地址 0，入口 `main`），由 `tools/mkflash` 打包为 `flash.img`。内核通过 QEMU pflash 设备（物理地址 `0x22000000`）读取 Flash 镜像，`exec()` 按名称查找并加载 ELF 至进程地址空间。

### 添加用户程序

1. 在 `user/` 下创建 `foo.c`，实现 `int main()` 函数
2. 在 Makefile 的 `UPROGS` 中添加 `$U/_foo`
3. 重新 `make qemu` 即可

## 参考与致谢

本项目参考了 xv6-riscv 的设计思想，在此基础上进行了简化与重构。
