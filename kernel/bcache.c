#include "bcache.h"

struct bcache_struct bcache;

void bcache_init(void)
{

    init_lock(&bcache.lk);
    for (int i = 0; i < NBUCKETS; i++)
    {
        init_lock(&bcache.buckets[i].lk);
        bcache.buckets[i].head.prev = &bcache.buckets[i].head;
        bcache.buckets[i].head.next = &bcache.buckets[i].head;
    }
    for (int i = 0; i < NBUF; i++)
    {
        struct buf *b = &bcache.buf[i];
        b->refcnt = 0;
        init_sleeplock(&b->lock);
        // 双向链表插头法
        b->next = bcache.buckets[0].head.next;
        b->prev = &bcache.buckets[0].head;
        bcache.buckets[0].head.next->prev = b;
        bcache.buckets[0].head.next = b;
    }
}

static struct buf *bget(uint32 dev, uint32 blockno)
{
    int h = HASH(blockno);
    acquire_lock(&bcache.buckets[h].lk);
    for (struct buf *b = bcache.buckets[h].head.next;
         b != &bcache.buckets[h].head; b = b->next)
    {
        if (b->dev == dev && b->blockno == blockno)
        {
            b->refcnt++;
            release_lock(&bcache.buckets[h].lk);
            return b;
        }
    }
    for (struct buf *b = bcache.buckets[h].head.prev;
         b != &bcache.buckets[h].head; b = b->prev)
    {
        if (b->refcnt == 0)
        {
            b->dev = dev;
            b->blockno = blockno;
            b->valid = 0;
            b->refcnt = 1;
            release_lock(&bcache.buckets[h].lk);
            return b;
        }
    }
    release_lock(&bcache.buckets[h].lk);
    for (int i = 0; i < NBUCKETS; i++)
    {
        if (i == h)
            continue;
        acquire_lock(&bcache.buckets[i].lk);
        for (struct buf *b = bcache.buckets[i].head.prev;
             b != &bcache.buckets[i].head; b = b->prev)
        {
            if (b->refcnt == 0)
            {
                b->next->prev = b->prev;
                b->prev->next = b->next;
                release_lock(&bcache.buckets[i].lk);
                acquire_lock(&bcache.buckets[h].lk);
                b->dev = dev;
                b->blockno = blockno;
                b->valid = 0;
                b->refcnt = 1;
                b->next = bcache.buckets[h].head.next;
                b->prev = &bcache.buckets[h].head;
                bcache.buckets[h].head.next->prev = b;
                bcache.buckets[h].head.next = b;
                release_lock(&bcache.buckets[h].lk);
                return b;
            }
        }
        release_lock(&bcache.buckets[i].lk);
    }
    panic("bget: no buffers");
    return 0;
}

// 读buf，最多一次性读7block
struct buf *bread(uint32 dev, uint32 blockno)
{
    struct buf *b = bget(dev, blockno);
    acquire_sleeplock(&b->lock);
    if (!b->valid)
    {
        virtio_disk_rw(b, 0);
        b->valid = 1;
    }
    return b;
}

// 写buf
void bwrite(struct buf *b)
{
    // 缓存一致性
    virtio_disk_rw(b, 1);
}

// 释放buf
void brelse(struct buf *b)
{
    int h = HASH(b->blockno);
    release_sleeplock(&b->lock);
    acquire_lock(&bcache.buckets[h].lk);
    b->refcnt--;
    if (b->refcnt == 0)
    {
        b->next->prev = b->prev;
        b->prev->next = b->next;
        b->next = bcache.buckets[h].head.next;
        b->prev = &bcache.buckets[h].head;
        bcache.buckets[h].head.next->prev = b;
        bcache.buckets[h].head.next = b;
    }
    release_lock(&bcache.buckets[h].lk);
}

void bpin(struct buf *b)
{
    int h = HASH(b->blockno);
    acquire_lock(&bcache.buckets[h].lk);
    b->refcnt++;
    release_lock(&bcache.buckets[h].lk);
}

void bunpin(struct buf *b)
{
    int h = HASH(b->blockno);
    acquire_lock(&bcache.buckets[h].lk);
    b->refcnt--;
    release_lock(&bcache.buckets[h].lk);
}