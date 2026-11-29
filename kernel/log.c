// 日志层实现
// 仿照 xv6 的写前日志（write-ahead log），保证文件系统写操作原子性

#include "log.h"
#include "bcache.h"
#include "fs.h"
#include "proc.h"
#include "myprintf.h"

struct log log;

static void recover_from_log(void);
static void commit(void);
static void install_trans(void);

// 从磁盘读取超级块并初始化日志
void log_init(int dev)
{
    if (sizeof(struct logheader) > BSIZE)
        panic("log_init: logheader too big");

    // 读取超级块获取日志区位置
    struct buf *bp = bread(dev, 1);
    struct superblock sb;
    memmove(&sb, bp->data, sizeof(sb));
    brelse(bp);

    init_lock(&log.lk);
    log.start = sb.logstart;
    log.size = sb.nlog;
    log.dev = dev;
    log.outstanding = 0;
    log.committing = 0;
    log.lh.n = 0;

    recover_from_log();
}

// 从日志恢复：重放已提交但未安装的写操作
static void recover_from_log(void)
{
    // 读取日志头
    struct buf *bp = bread(log.dev, log.start);
    struct logheader *lh = (struct logheader *)bp->data;
    log.lh.n = lh->n;
    for (int i = 0; i < log.lh.n; i++)
    {
        log.lh.block[i] = lh->block[i];
    }
    brelse(bp);

    if (log.lh.n > 0)
    {
        install_trans(); // 安装日志中的块到最终位置
    }

    // 清除日志头
    log.lh.n = 0;
    bp = bread(log.dev, log.start);
    memset(bp->data, 0, BSIZE);
    bwrite(bp);
    brelse(bp);
}

// 将日志中的块安装到它们的最终位置
static void install_trans(void)
{
    for (int i = 0; i < log.lh.n; i++)
    {
        // 读取日志块
        struct buf *lbuf = bread(log.dev, log.start + i + 1);
        // 读取目标块
        struct buf *dbuf = bread(log.dev, log.lh.block[i]);
        // 复制数据
        memmove(dbuf->data, lbuf->data, BSIZE);
        bwrite(dbuf); // 写到最终位置
        brelse(lbuf);
        brelse(dbuf);
    }
}

// 事务开始：在 FS 系统调用开始时调用
void begin_op(void)
{
    acquire_lock(&log.lk);
    while (1)
    {
        if (log.committing)
        {
            sleep(&log, &log.lk);
        }
        else if (log.lh.n + (log.outstanding + 1) * MAXOPBLOCKS > LOGSIZE)
        {
            // 剩余空间不足以容纳本次操作可能写入的最大块数
            sleep(&log, &log.lk);
        }
        else
        {
            log.outstanding++;
            release_lock(&log.lk);
            break;
        }
    }
}

// 事务结束：在 FS 系统调用结束时调用
void end_op(void)
{
    int do_commit = 0;

    acquire_lock(&log.lk);
    log.outstanding--;
    if (log.committing)
        panic("end_op: log.committing");
    if (log.outstanding == 0)
    {
        do_commit = 1;
        log.committing = 1;
    }
    else
    {
        // 唤醒可能在等待日志空间的进程
        wakeup(&log);
    }
    release_lock(&log.lk);

    if (do_commit)
    {
        commit();
        acquire_lock(&log.lk);
        log.committing = 0;
        wakeup(&log);
        release_lock(&log.lk);
    }
}

// 记录一个块的写入到日志
// 调用者必须已经持有该 buf 的睡眠锁
void log_write(struct buf *b)
{
    acquire_lock(&log.lk);

    if (log.lh.n >= LOGSIZE || log.lh.n >= log.size - 1)
        panic("log_write: too big");
    if (log.outstanding < 1)
        panic("log_write: outside of transaction");

    // 检查该块是否已在日志中（去重）
    for (int i = 0; i < log.lh.n; i++)
    {
        if (log.lh.block[i] == b->blockno)
        {
            // 已存在，无需重复添加，但 bpin 防止驱逐
            bpin(b);
            release_lock(&log.lk);
            return;
        }
    }

    // 添加到日志
    log.lh.block[log.lh.n] = b->blockno;
    log.lh.n++;
    bpin(b);

    // 将数据写入日志区
    struct buf *lbuf = bread(log.dev, log.start + log.lh.n);
    memmove(lbuf->data, b->data, BSIZE);
    bwrite(lbuf);
    brelse(lbuf);

    release_lock(&log.lk);
}

// 提交：写日志头 → 安装块 → 清除日志头
static void commit(void)
{
    if (log.lh.n > 0)
    {
        // 写日志头（标记这些块为已提交）
        struct buf *bp = bread(log.dev, log.start);
        struct logheader *lh = (struct logheader *)bp->data;
        lh->n = log.lh.n;
        for (int i = 0; i < log.lh.n; i++)
            lh->block[i] = log.lh.block[i];
        bwrite(bp);
        brelse(bp);

        // 安装日志块到最终位置
        install_trans();

        // 清除日志头
        log.lh.n = 0;
        bp = bread(log.dev, log.start);
        memset(bp->data, 0, BSIZE);
        bwrite(bp);
        brelse(bp);
    }
}
