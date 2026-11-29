#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#define MAXOPBLOCKS 10            // 单次写入最大的block数
#define LOGSIZE (MAXOPBLOCKS * 3) // 磁盘日志区大小
#define NBUF (MAXOPBLOCKS * 3)    // 缓存大小
#define FSSIZE 1000               // img总数的blocks数
#define MAXPATH 128               // 文件路径名最长长度
#define BSIZE 1024                // 块大小 1024byte

#endif