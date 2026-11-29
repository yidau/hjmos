#ifndef LOG_H
#define LOG_H

#include "types.h"
#include "spinlock.h"
#include "block.h"
#include "virtio.h"

// 日志层：保证文件系统写操作的原子性
// 所有 FS 写操作必须通过 log_write() 而非 bwrite()

#define LOGSIZE (MAXOPBLOCKS * 3)  // 与 block.h 中一致

struct logheader {
    int32 n;                       // 日志条目数
    int32 block[LOGSIZE];          // 被日志记录的块号
};

struct log {
    spinlock_t lk;
    int32 start;       // 日志区起始块号
    int32 size;        // 日志区块数
    int32 outstanding; // 正在执行的 FS 系统调用数
    int32 committing;  // 正在提交
    int32 dev;         // 设备号
    struct logheader lh;
};

void log_init(int dev);
void begin_op(void);
void end_op(void);
void log_write(struct buf *b);

#endif
