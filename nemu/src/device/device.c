#include "local.h"

#include <stdlib.h>
#include <time.h>

#if CONFIG_HAS_DEVICE_PS2 || CONFIG_HAS_DEVICE_VGA
#include <SDL.h>
#endif

void init_device(Devices *devices, AddressSpace *space, Logger *logger,
                 DeviceMode mode) {
  devices->mode = mode;
  clint_init(&devices->clint, space);
  uart_init(&devices->uart, space, logger, mode);
  spi_init(&devices->spi, space, mode);
  gpio_init(&devices->gpio, space, mode);
  ps2_init(&devices->ps2, space, mode);
  vga_init(&devices->vga, space, mode);
}

void device_destroy(Devices *devices) {
  if (devices->mode != DEVICE_FUNCTIONAL)
    return;
  vga_destroy(&devices->vga);
  ps2_destroy();
  free(devices->gpio);
  free(devices->spi);
}

bool device_update(Devices *devices) {
  if (devices->mode != DEVICE_FUNCTIONAL)
    return false;
#if CONFIG_HAS_DEVICE_CLINT
  // mtime 按退休指令推进，独立于宿主界面刷新。
  ++devices->clint.mtime;
#endif
#if CONFIG_HAS_DEVICE_PS2 || CONFIG_HAS_DEVICE_VGA
  // 图形和输入共用约 60 Hz 的宿主刷新节拍。
  const uint64_t period_ns = (1000000 / 60) * UINT64_C(1000);
  struct timespec now;
  if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
    return false;
  uint64_t now_ns = (uint64_t)now.tv_sec * UINT64_C(1000000000) + now.tv_nsec;
  if (now_ns - devices->last_update_ns < period_ns)
    return false;
  devices->last_update_ns = now_ns;

  vga_update(&devices->vga);
  bool quit_requested = false;
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
    case SDL_QUIT:
      quit_requested = true;
      break;
    case SDL_WINDOWEVENT:
      if (event.window.event == SDL_WINDOWEVENT_CLOSE)
        quit_requested = true;
      break;
    case SDL_KEYDOWN:
    case SDL_KEYUP:
      ps2_enqueue_key(&devices->ps2, (uint32_t)event.key.keysym.scancode,
                      event.type == SDL_KEYDOWN);
      break;
    default:
      break;
    }
  }
  return quit_requested;
#else
  return false;
#endif
}
