#include <am.h>

#define VGA_FB_ADDR 0x21000000u
#define VGA_WIDTH   640
#define VGA_HEIGHT  480

void __am_gpu_config(AM_GPU_CONFIG_T *cfg) {
  *cfg = (AM_GPU_CONFIG_T) {
    .present = true,
    .has_accel = false,
    .width = VGA_WIDTH,
    .height = VGA_HEIGHT,
    .vmemsz = VGA_WIDTH * VGA_HEIGHT * 4,
  };
}

void __am_gpu_fbdraw(AM_GPU_FBDRAW_T *ctl) {
  if (ctl->pixels != NULL && ctl->w > 0 && ctl->h > 0) {
    volatile uint32_t *framebuffer = (volatile uint32_t *)VGA_FB_ADDR;
    const uint32_t *pixels = (const uint32_t *)ctl->pixels;

    for (int y = 0; y < ctl->h; y++) {
      for (int x = 0; x < ctl->w; x++) {
        int dst = (ctl->y + y) * VGA_WIDTH + ctl->x + x;
        int src = y * ctl->w + x;
        framebuffer[dst] = pixels[src];
      }
    }
  }
}

void __am_gpu_status(AM_GPU_STATUS_T *status) {
  status->ready = true;
}
