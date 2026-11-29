#include "virtio.h"
#include "scheduler.h"
// 寄存器r的物理地址
#define R(r) ((volatile uint32 *)(VIRTIO0 + (r)))

static struct disk
{
  char pages[2 * PGSIZE];    // 共享内存
  struct virtq_desc *desc;   // 描述符表
  struct virtq_avail *avail; // 可用环
  struct virtq_used *used;   // 已用环

  // 表项状态记录
  char free[NUM];  // 描述符是否空闲
  uint16 used_idx; // 已处理到的位置

  // 记录发起任务的buf
  struct
  {
    struct buf *b;
    char status;
  } info[NUM];

  // 请求头结构
  struct virtio_blk_req ops[NUM];
  // 自旋锁
  spinlock_t vdisk_lock;

} __attribute__((aligned(PGSIZE))) disk;

void virtio_disk_init(void)
{
  uint32 status = 0;

  init_lock(&disk.vdisk_lock);

  if (*R(VIRTIO_MMIO_MAGIC_VALUE) != 0x74726976 ||
      *R(VIRTIO_MMIO_VERSION) != 1 ||
      *R(VIRTIO_MMIO_DEVICE_ID) != 2 ||
      *R(VIRTIO_MMIO_VENDOR_ID) != 0x554d4551)
  {
    panic("could not find virtio disk");
  }
  // 状态握手
  status |= VIRTIO_CONFIG_S_ACKNOWLEDGE;
  *R(VIRTIO_MMIO_STATUS) = status;

  status |= VIRTIO_CONFIG_S_DRIVER;
  *R(VIRTIO_MMIO_STATUS) = status;

  // 特性协商
  uint64 features = *R(VIRTIO_MMIO_DEVICE_FEATURES);
  // 关闭不需要的特性
  features &= ~(1 << VIRTIO_BLK_F_RO);
  features &= ~(1 << VIRTIO_BLK_F_SCSI);
  features &= ~(1 << VIRTIO_BLK_F_CONFIG_WCE);
  features &= ~(1 << VIRTIO_BLK_F_MQ);
  features &= ~(1 << VIRTIO_F_ANY_LAYOUT);
  features &= ~(1 << VIRTIO_RING_F_EVENT_IDX);
  features &= ~(1 << VIRTIO_RING_F_INDIRECT_DESC);
  *R(VIRTIO_MMIO_DRIVER_FEATURES) = features;
  status |= VIRTIO_CONFIG_S_FEATURES_OK;
  *R(VIRTIO_MMIO_STATUS) = status;

  // 设备就绪
  status |= VIRTIO_CONFIG_S_DRIVER_OK;
  *R(VIRTIO_MMIO_STATUS) = status;

  *R(VIRTIO_MMIO_GUEST_PAGE_SIZE) = PGSIZE;

  // 初始化Queue0
  *R(VIRTIO_MMIO_QUEUE_SEL) = 0;
  uint32 max = *R(VIRTIO_MMIO_QUEUE_NUM_MAX);
  if (max == 0)
    panic("virtio disk has no queue 0");
  if (max < NUM)
    panic("virtio disk max queue too short");
  *R(VIRTIO_MMIO_QUEUE_NUM) = NUM;
  memset(disk.pages, 0, sizeof(disk.pages));
  *R(VIRTIO_MMIO_QUEUE_PFN) = ((uint64)disk.pages) >> PGSHIFT;

  // 计算起始位置
  disk.desc = (struct virtq_desc *)disk.pages;
  disk.avail = (struct virtq_avail *)(disk.pages + NUM * sizeof(struct virtq_desc));
  disk.used = (struct virtq_used *)(disk.pages + PGSIZE);

  // 初始化所有描述符为可用
  for (int i = 0; i < NUM; i++)
    disk.free[i] = 1;
}

// 初始化并返回一个描述符
static int alloc_desc()
{
  for (int i = 0; i < NUM; i++)
  {
    if (disk.free[i])
    {
      disk.free[i] = 0;
      return i;
    }
  }
  return -1;
}

// 释放一个描述符
static void free_desc(int i)
{
  if (i >= NUM)
    panic("free_desc 1");
  if (disk.free[i])
    panic("free_desc 2");
  disk.desc[i].addr = 0;
  disk.desc[i].len = 0;
  disk.desc[i].flags = 0;
  disk.desc[i].next = 0;
  disk.free[i] = 1;
  wakeup(&disk.free[0]);
}

// 释放整条描述符链
static void free_chain(int i)
{
  while (1)
  {
    int flag = disk.desc[i].flags;
    int nxt = disk.desc[i].next;
    free_desc(i);
    if (flag & VRING_DESC_F_NEXT)
      i = nxt;
    else
      break;
  }
}

// 分配三个描述符
static int alloc3_desc(int *idx)
{
  for (int i = 0; i < 3; i++)
  {
    idx[i] = alloc_desc();
    if (idx[i] < 0)
    {
      for (int j = 0; j < i; j++)
        free_desc(idx[j]);
      return -1;
    }
  }
  return 0;
}

// 向virtio磁盘发起读或者写（write决定），并阻塞进程知道设备完成操作
void virtio_disk_rw(struct buf *b, int write)
{
  // 块号转扇区号
  uint64 sector = b->blockno * (BSIZE / 512);
  acquire_lock(&disk.vdisk_lock);

  // 分配三个描述符，如果描述符不够就sleep挂起，直到其他进程释完成io并放锁
  int idx[3];
  while (1)
  {
    if (alloc3_desc(idx) == 0)
    {
      break;
    }
    sleep(&disk.free[0], &disk.vdisk_lock);
  }

  // 构建描述符链
  struct virtio_blk_req *buf0 = &disk.ops[idx[0]];

  if (write)
    buf0->type = VIRTIO_BLK_T_OUT;
  else
    buf0->type = VIRTIO_BLK_T_IN;
  buf0->reserved = 0;
  buf0->sector = sector;
  // 第一个描述符：请求头
  disk.desc[idx[0]].addr = (uint64)buf0;
  disk.desc[idx[0]].len = sizeof(struct virtio_blk_req);
  disk.desc[idx[0]].flags = VRING_DESC_F_NEXT;
  disk.desc[idx[0]].next = idx[1];
  // 第二个描述符，数据区。指向b->data;
  disk.desc[idx[1]].addr = (uint64)b->data;
  disk.desc[idx[1]].len = BSIZE;
  if (write)
    disk.desc[idx[1]].flags = 0;
  else
    disk.desc[idx[1]].flags = VRING_DESC_F_WRITE;
  disk.desc[idx[1]].flags |= VRING_DESC_F_NEXT;
  disk.desc[idx[1]].next = idx[2];
  // 第三个描述符，状态恢复
  disk.info[idx[0]].status = 0xff;
  disk.desc[idx[2]].addr = (uint64)&disk.info[idx[0]].status;
  disk.desc[idx[2]].len = 1;
  disk.desc[idx[2]].flags = VRING_DESC_F_WRITE;
  disk.desc[idx[2]].next = 0;

  // 记录上下文
  b->disk = 1;
  disk.info[idx[0]].b = b;

  // 记录可用环
  disk.avail->ring[disk.avail->idx % NUM] = idx[0];
  __sync_synchronize();
  disk.avail->idx += 1;
  __sync_synchronize();
  // 通知设备等待，并等待完成
  *R(VIRTIO_MMIO_QUEUE_NOTIFY) = 0;
  while (b->disk == 1)
  {
    sleep(b, &disk.vdisk_lock);
  }
  // 清理记录
  disk.info[idx[0]].b = 0;
  free_chain(idx[0]);

  release_lock(&disk.vdisk_lock);
}

// virtio磁盘中断处理程序
void virtio_disk_intr()
{
  acquire_lock(&disk.vdisk_lock);
  // 确认中断
  *R(VIRTIO_MMIO_INTERRUPT_ACK) = *R(VIRTIO_MMIO_INTERRUPT_STATUS) & 0x3;
  __sync_synchronize();

  // 遍历已用环
  while (disk.used_idx != disk.used->idx)
  {
    __sync_synchronize();
    int id = disk.used->ring[disk.used_idx % NUM].id;
    if (disk.info[id].status != 0)
      panic("virtio_disk_intr status");
    struct buf *b = disk.info[id].b; // 找回请求上下文
    b->disk = 0;                     // 标记完成
    wakeup(b);
    disk.used_idx += 1;
  }
  release_lock(&disk.vdisk_lock);
}
