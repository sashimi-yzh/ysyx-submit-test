#ifndef NEMU_DEVICE_DEVICE_H
#define NEMU_DEVICE_DEVICE_H

#include "common.h"
#include "utils/log.h"

struct AddressSpace;

// 回放模式只维护设备地址图，功能模式执行设备读写和宿主交互。
typedef enum {
  DEVICE_REPLAY,
  DEVICE_FUNCTIONAL,
} DeviceMode;

typedef struct {
  uint64_t mtime;
} Clint;

typedef struct {
  Logger *logger; // 借用同一模型的日志
  int received;   // 待取的接收字节，-1 表示空
  uint8_t dll, dlm, ier, fcr, lcr, mcr, msr, scr;
} Uart16550;

enum { PS2_FIFO_CAPACITY = 16 };

// 待读取的 PS/2 扫描码按到达顺序排队。
typedef struct {
  uint8_t fifo[PS2_FIFO_CAPACITY];
  size_t read_position;
  size_t write_position;
  size_t count;
} Ps2;

typedef struct {
  uint8_t *bytes;
  struct SDL_Window *window;
  struct SDL_Renderer *renderer;
  struct SDL_Texture *texture;
  bool sync_pending; // 下次设备更新时提交帧缓冲
} Vga;

// 每个模型分别持有设备状态和宿主刷新时间。
typedef struct {
  DeviceMode mode;
  Clint clint;
  Uart16550 uart;
  uint8_t *spi;
  uint8_t *gpio;
  Ps2 ps2;
  Vga vga;
  uint64_t last_update_ns;
} Devices;

// 按平台地址图注册设备，功能模式同时初始化宿主资源。
void init_device(Devices *devices, struct AddressSpace *space, Logger *logger,
                 DeviceMode mode);
void device_destroy(Devices *devices);

// 在指令退休后推进设备。返回 true 表示宿主请求退出。
bool device_update(Devices *devices);

#endif
