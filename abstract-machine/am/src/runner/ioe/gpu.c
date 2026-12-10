#include "ioe.h"
#include "platform.h"

#if CONFIG_HAS_DEVICE_VGA
static uintptr_t vga_address(uintptr_t offset) {
  return (uintptr_t)CONFIG_DEVICE_VGA_BASE + offset;
}

static uint32_t vga_control(void) {
  return inl(vga_address(CONFIG_DEVICE_VGA_CONTROL_OFFSET));
}
#endif

void __am_gpu_config(void *buf) {
  AM_GPU_CONFIG_T *cfg = buf;
  *cfg = (AM_GPU_CONFIG_T) {0};
#if CONFIG_HAS_DEVICE_VGA
  // 控制寄存器按高 16 位宽度、低 16 位高度编码。
  uint32_t control = vga_control();
  cfg->present = true;
  cfg->has_accel = false;
  cfg->width = (int)(control >> 16);
  cfg->height = (int)(control & 0xffffu);
  cfg->vmemsz = cfg->width * cfg->height * (int)sizeof(uint32_t);
#endif
}

void __am_gpu_status(void *buf) {
  AM_GPU_STATUS_T *status = buf;
  status->ready = CONFIG_HAS_DEVICE_VGA;
}

void __am_gpu_draw(volatile uint32_t *framebuffer, int width, int height,
                   const AM_GPU_FBDRAW_T *ctl) {
  if (framebuffer == NULL || ctl == NULL || ctl->pixels == NULL ||
      ctl->w <= 0 || ctl->h <= 0 || width <= 0 || height <= 0) {
    return;
  }

  int left = ctl->x < 0 ? 0 : ctl->x;
  int top = ctl->y < 0 ? 0 : ctl->y;
  int64_t right = (int64_t)ctl->x + ctl->w;
  int64_t bottom = (int64_t)ctl->y + ctl->h;
  if (right > width) right = width;
  if (bottom > height) bottom = height;
  if (left >= right || top >= bottom) return;

  // 每行计算一次起点，源缓冲仍按原矩形宽度寻址。
  int copy_width = (int)right - left;
  int src_x = left - ctl->x;
  int src_y = top - ctl->y;
  const uint32_t *pixels = ctl->pixels;
  for (int y = top; y < (int)bottom; ++y, ++src_y) {
    const uint32_t *src = pixels + (size_t)src_y * ctl->w + src_x;
    volatile uint32_t *dst = framebuffer + (size_t)y * width + left;
    for (int x = 0; x < copy_width; ++x) {
      dst[x] = src[x];
    }
  }
}

void __am_gpu_fbdraw(void *buf) {
#if CONFIG_HAS_DEVICE_VGA
  const AM_GPU_FBDRAW_T *ctl = buf;
  uintptr_t framebuffer = vga_address(CONFIG_DEVICE_VGA_FRAMEBUFFER_OFFSET);
  uint32_t control = vga_control();
  int width = (int)(control >> 16);
  int height = (int)(control & 0xffffu);
  __am_gpu_draw((volatile uint32_t *)framebuffer, width, height, ctl);
  if (ctl != NULL && ctl->sync) {
    outl(vga_address(CONFIG_DEVICE_VGA_SYNC_OFFSET), 1);
  }
#else
  (void)buf;
#endif
}
