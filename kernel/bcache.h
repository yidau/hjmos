#ifndef BCACHE_H
#define BCACHE_H

#include "types.h"
#include "riscv.h"
#include "virtio.h"
#include "spinlock.h"
#include "scheduler.h"
#include "myprintf.h"

#define NBUCKETS 7
#define HASH(blockno) (blockno % NBUCKETS)

struct bcache_struct
{
    spinlock_t lk;
    struct buf buf[NBUF];
    struct
    {
        spinlock_t lk;
        struct buf head;
    } buckets[NBUCKETS];
};

extern struct bcache_struct bcache;

void bcache_init(void);
struct buf *bread(uint32 dev, uint32 blockno);
void bwrite(struct buf *b);
void brelse(struct buf *b);
void bpin(struct buf *b);
void bunpin(struct buf *b);
#endif