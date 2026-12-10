#include "local.h"

#include "utils/alloc.h"

#if CONFIG_HAS_DEVICE_VGA
#include <SDL.h>

enum {
  SCREEN_WIDTH = 640,
  SCREEN_HEIGHT = 480,
  BYTES_PER_PIXEL = sizeof(uint32_t),
  // 控制寄存器的高 16 位是宽度，低 16 位是高度。
  CONTROL_VALUE = (SCREEN_WIDTH << 16) | SCREEN_HEIGHT,
};

static void sdl_fail(const char *operation) {
  errx(EXIT_FAILURE, "riscv-nemu VGA: %s: %s", operation, SDL_GetError());
}

static bool present(Vga *vga) {
  const uint8_t *framebuffer =
      vga->bytes + CONFIG_DEVICE_VGA_FRAMEBUFFER_OFFSET;
  if (SDL_UpdateTexture(vga->texture, NULL, framebuffer,
                        SCREEN_WIDTH * BYTES_PER_PIXEL) != 0)
    return false;
  if (SDL_RenderClear(vga->renderer) != 0)
    return false;
  if (SDL_RenderCopy(vga->renderer, vga->texture, NULL, NULL) != 0)
    return false;
  SDL_RenderPresent(vga->renderer);
  return true;
}

static bool vga_read(void *opaque, uint32_t offset, unsigned len, word_t *data) {
  const Vga *vga = opaque;
  *data = 0;
  for (unsigned i = 0; i < len; ++i) {
    const uint32_t current = offset + i;
    uint8_t byte;
    if (mmio_register_byte(current, CONFIG_DEVICE_VGA_CONTROL_OFFSET)) {
      unsigned shift = (current - CONFIG_DEVICE_VGA_CONTROL_OFFSET) * 8;
      byte = (uint8_t)(CONTROL_VALUE >> shift);
    } else if (mmio_register_byte(current, CONFIG_DEVICE_VGA_SYNC_OFFSET)) {
      unsigned shift = (current - CONFIG_DEVICE_VGA_SYNC_OFFSET) * 8;
      byte = (uint8_t)((word_t)vga->sync_pending >> shift);
    } else {
      byte = vga->bytes[current];
    }
    *data |= (word_t)byte << (8 * i);
  }
  return true;
}

static void vga_write(void *opaque, uint32_t offset, unsigned len, word_t data) {
  Vga *vga = opaque;
  bool sync_touched = false;
  bool sync_nonzero = false;
  for (unsigned i = 0; i < len; ++i) {
    const uint32_t current = offset + i;
    const uint8_t byte = (uint8_t)(data >> (8 * i));
    if (mmio_register_byte(current, CONFIG_DEVICE_VGA_CONTROL_OFFSET))
      continue;
    if (mmio_register_byte(current, CONFIG_DEVICE_VGA_SYNC_OFFSET)) {
      sync_touched = true;
      sync_nonzero |= byte != 0;
    } else {
      vga->bytes[current] = byte;
    }
  }
  // 同步寄存器写非零值请求下次刷新，写零则撤销。
  if (sync_touched)
    vga->sync_pending = sync_nonzero;
}
#endif

void vga_init(Vga *vga, AddressSpace *space, DeviceMode mode) {
#if CONFIG_HAS_DEVICE_VGA
  if (mode == DEVICE_REPLAY) {
    mmio_map_replay(space, CONFIG_DEVICE_VGA_BASE, CONFIG_DEVICE_VGA_SIZE);
    return;
  }

  vga->bytes = alloc_zeroed(CONFIG_DEVICE_VGA_SIZE);
  mmio_map(space, CONFIG_DEVICE_VGA_BASE, CONFIG_DEVICE_VGA_SIZE,
           MEM_READ | MEM_WRITE, vga_read, vga_write, vga);

  if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0)
    sdl_fail("SDL_InitSubSystem");
  vga->window = SDL_CreateWindow("RISCV-NEMU VGA", SDL_WINDOWPOS_CENTERED,
                                SDL_WINDOWPOS_CENTERED, SCREEN_WIDTH,
                                SCREEN_HEIGHT, SDL_WINDOW_SHOWN);
  if (vga->window == NULL)
    sdl_fail("SDL_CreateWindow");

  // 软件渲染避免宿主缺少 GLX 时探测 OpenGL 导致的 X11 错误。
  vga->renderer = SDL_CreateRenderer(vga->window, -1, SDL_RENDERER_SOFTWARE);
  if (vga->renderer == NULL)
    sdl_fail("SDL_CreateRenderer");
  vga->texture =
      SDL_CreateTexture(vga->renderer, SDL_PIXELFORMAT_ARGB8888,
                        SDL_TEXTUREACCESS_STATIC, SCREEN_WIDTH, SCREEN_HEIGHT);
  if (vga->texture == NULL)
    sdl_fail("SDL_CreateTexture");
  if (SDL_SetRenderDrawColor(vga->renderer, 0, 0, 0, 0xff) != 0)
    sdl_fail("SDL_SetRenderDrawColor");
  if (!present(vga))
    sdl_fail("initial screen update");
#else
  (void)vga;
  (void)space;
  (void)mode;
#endif
}

void vga_destroy(Vga *vga) {
#if CONFIG_HAS_DEVICE_VGA
  SDL_DestroyTexture(vga->texture);
  SDL_DestroyRenderer(vga->renderer);
  SDL_DestroyWindow(vga->window);
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
  free(vga->bytes);
#else
  (void)vga;
#endif
}

void vga_update(Vga *vga) {
#if CONFIG_HAS_DEVICE_VGA
  if (vga->sync_pending) {
    if (!present(vga))
      fprintf(stderr, "riscv-nemu VGA: screen update failed: %s\n",
              SDL_GetError());
    vga->sync_pending = false;
  }
#else
  (void)vga;
#endif
}
