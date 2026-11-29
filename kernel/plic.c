#include "plic.h"

void plicinit(void)
{
  // 设置 UART0 的中断优先级为 1（
  *(uint32 *)(PLIC + UART0_IRQ * 4) = 1;

  // 设置 VIRTIO0（磁盘）的中断优先级为 1
  *(uint32 *)(PLIC + VIRTIO0_IRQ * 4) = 1;

  // 设置 VIRTIO1（网卡）的中断优先级为 1
  *(uint32 *)(PLIC + VIRTIO1_IRQ * 4) = 1;
}
void plicinithart(void)
{
  int hart = r_tp();

  // 启用当前 Hart 在 S-mode（内核模式）下的特定中断位
  *(uint32 *)PLIC_SENABLE(hart) = (1 << UART0_IRQ) | (1 << VIRTIO0_IRQ) | (1 << VIRTIO1_IRQ);

  // 设置当前 Hart 的中断门槛（Threshold）为 0
  *(uint32 *)PLIC_SPRIORITY(hart) = 0;
}

// 查询中断 1代表virtio 10代表串口 0表示没有中断
int plic_claim(void)
{
  int hart = r_tp();
  int irq = *(uint32 *)PLIC_SCLAIM(hart);
  return irq;
}

// 处理完设备逻辑，告诉PLIC处理完成
void plic_complete(int irq)
{
  int hart = r_tp();
  *(uint32 *)PLIC_SCLAIM(hart) = irq;
}
