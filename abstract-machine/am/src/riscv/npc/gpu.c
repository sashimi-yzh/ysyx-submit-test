#include <am.h>
#include "../riscv.h"

#define VGACTL_ADDR 0x10000100
#define FB_ADDR     0xa1000000
#define SYNC_ADDR   (VGACTL_ADDR + 4)

#define SCREEN_W 400
#define SCREEN_H 300

void __am_gpu_init() {
}

void __am_gpu_config(AM_GPU_CONFIG_T *cfg) {
  uint32_t info = inl(VGACTL_ADDR);
  uint16_t w = (info >> 16) & 0xffff;
  uint16_t h = info & 0xffff;

  *cfg = (AM_GPU_CONFIG_T) {
    .present = true, 
    .has_accel = false,
    .width = w, 
    .height = h,
    .vmemsz = w * h * 4
  };
}

void __am_gpu_fbdraw(AM_GPU_FBDRAW_T *ctl) {
  if (ctl->pixels != NULL) {
    uint32_t *fb = (uint32_t *)(uintptr_t)FB_ADDR;
    uint32_t *pixels = (uint32_t *)ctl->pixels;
    AM_GPU_CONFIG_T cfg;
    ioe_read(AM_GPU_CONFIG, &cfg);
    int screen_w = cfg.width;
 
    for (int j = 0; j < ctl->h; j++) {
      for (int i = 0; i < ctl->w; i++) {
        int fb_idx = (ctl->y + j) * screen_w + (ctl->x + i);
        int p_idx = j * ctl->w + i;
        fb[fb_idx] = pixels[p_idx];
      }
    }
  }

  if (ctl->sync) {
    outl(SYNC_ADDR, 1);
  }
}

void __am_gpu_status(AM_GPU_STATUS_T *status) {
  status->ready = true;
}