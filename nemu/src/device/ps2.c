#include "local.h"

#include <err.h>
#include <stdlib.h>

#if CONFIG_HAS_DEVICE_PS2
#include <SDL.h>

typedef struct {
  uint8_t code;
  bool extended;
} Set2Code;

// SDL 键位映射到访客读取的 PS/2 第二套扫描码。
static const Set2Code set2_codes[SDL_NUM_SCANCODES] = {
    [SDL_SCANCODE_ESCAPE] = {.code = 0x76},
    [SDL_SCANCODE_F1] = {.code = 0x05},
    [SDL_SCANCODE_F2] = {.code = 0x06},
    [SDL_SCANCODE_F3] = {.code = 0x04},
    [SDL_SCANCODE_F4] = {.code = 0x0c},
    [SDL_SCANCODE_F5] = {.code = 0x03},
    [SDL_SCANCODE_F6] = {.code = 0x0b},
    [SDL_SCANCODE_F7] = {.code = 0x83},
    [SDL_SCANCODE_F8] = {.code = 0x0a},
    [SDL_SCANCODE_F9] = {.code = 0x01},
    [SDL_SCANCODE_F10] = {.code = 0x09},
    [SDL_SCANCODE_F11] = {.code = 0x78},
    [SDL_SCANCODE_F12] = {.code = 0x07},
    [SDL_SCANCODE_GRAVE] = {.code = 0x0e},
    [SDL_SCANCODE_1] = {.code = 0x16},
    [SDL_SCANCODE_2] = {.code = 0x1e},
    [SDL_SCANCODE_3] = {.code = 0x26},
    [SDL_SCANCODE_4] = {.code = 0x25},
    [SDL_SCANCODE_5] = {.code = 0x2e},
    [SDL_SCANCODE_6] = {.code = 0x36},
    [SDL_SCANCODE_7] = {.code = 0x3d},
    [SDL_SCANCODE_8] = {.code = 0x3e},
    [SDL_SCANCODE_9] = {.code = 0x46},
    [SDL_SCANCODE_0] = {.code = 0x45},
    [SDL_SCANCODE_MINUS] = {.code = 0x4e},
    [SDL_SCANCODE_EQUALS] = {.code = 0x55},
    [SDL_SCANCODE_BACKSPACE] = {.code = 0x66},
    [SDL_SCANCODE_TAB] = {.code = 0x0d},
    [SDL_SCANCODE_Q] = {.code = 0x15},
    [SDL_SCANCODE_W] = {.code = 0x1d},
    [SDL_SCANCODE_E] = {.code = 0x24},
    [SDL_SCANCODE_R] = {.code = 0x2d},
    [SDL_SCANCODE_T] = {.code = 0x2c},
    [SDL_SCANCODE_Y] = {.code = 0x35},
    [SDL_SCANCODE_U] = {.code = 0x3c},
    [SDL_SCANCODE_I] = {.code = 0x43},
    [SDL_SCANCODE_O] = {.code = 0x44},
    [SDL_SCANCODE_P] = {.code = 0x4d},
    [SDL_SCANCODE_LEFTBRACKET] = {.code = 0x54},
    [SDL_SCANCODE_RIGHTBRACKET] = {.code = 0x5b},
    [SDL_SCANCODE_BACKSLASH] = {.code = 0x5d},
    [SDL_SCANCODE_CAPSLOCK] = {.code = 0x58},
    [SDL_SCANCODE_A] = {.code = 0x1c},
    [SDL_SCANCODE_S] = {.code = 0x1b},
    [SDL_SCANCODE_D] = {.code = 0x23},
    [SDL_SCANCODE_F] = {.code = 0x2b},
    [SDL_SCANCODE_G] = {.code = 0x34},
    [SDL_SCANCODE_H] = {.code = 0x33},
    [SDL_SCANCODE_J] = {.code = 0x3b},
    [SDL_SCANCODE_K] = {.code = 0x42},
    [SDL_SCANCODE_L] = {.code = 0x4b},
    [SDL_SCANCODE_SEMICOLON] = {.code = 0x4c},
    [SDL_SCANCODE_APOSTROPHE] = {.code = 0x52},
    [SDL_SCANCODE_RETURN] = {.code = 0x5a},
    [SDL_SCANCODE_LSHIFT] = {.code = 0x12},
    [SDL_SCANCODE_Z] = {.code = 0x1a},
    [SDL_SCANCODE_X] = {.code = 0x22},
    [SDL_SCANCODE_C] = {.code = 0x21},
    [SDL_SCANCODE_V] = {.code = 0x2a},
    [SDL_SCANCODE_B] = {.code = 0x32},
    [SDL_SCANCODE_N] = {.code = 0x31},
    [SDL_SCANCODE_M] = {.code = 0x3a},
    [SDL_SCANCODE_COMMA] = {.code = 0x41},
    [SDL_SCANCODE_PERIOD] = {.code = 0x49},
    [SDL_SCANCODE_SLASH] = {.code = 0x4a},
    [SDL_SCANCODE_RSHIFT] = {.code = 0x59},
    [SDL_SCANCODE_LCTRL] = {.code = 0x14},
    [SDL_SCANCODE_APPLICATION] = {.code = 0x2f, .extended = true},
    [SDL_SCANCODE_LALT] = {.code = 0x11},
    [SDL_SCANCODE_SPACE] = {.code = 0x29},
    [SDL_SCANCODE_RALT] = {.code = 0x11, .extended = true},
    [SDL_SCANCODE_RCTRL] = {.code = 0x14, .extended = true},
    [SDL_SCANCODE_UP] = {.code = 0x75, .extended = true},
    [SDL_SCANCODE_DOWN] = {.code = 0x72, .extended = true},
    [SDL_SCANCODE_LEFT] = {.code = 0x6b, .extended = true},
    [SDL_SCANCODE_RIGHT] = {.code = 0x74, .extended = true},
    [SDL_SCANCODE_INSERT] = {.code = 0x70, .extended = true},
    [SDL_SCANCODE_DELETE] = {.code = 0x71, .extended = true},
    [SDL_SCANCODE_HOME] = {.code = 0x6c, .extended = true},
    [SDL_SCANCODE_END] = {.code = 0x69, .extended = true},
    [SDL_SCANCODE_PAGEUP] = {.code = 0x7d, .extended = true},
    [SDL_SCANCODE_PAGEDOWN] = {.code = 0x7a, .extended = true},
};

static void push(Ps2 *ps2, uint8_t scancode) {
  // 队列满时保留旧数据，丢弃新字节。
  if (ps2->count == PS2_FIFO_CAPACITY)
    return;
  ps2->fifo[ps2->write_position] = scancode;
  ps2->write_position = (ps2->write_position + 1) % PS2_FIFO_CAPACITY;
  ++ps2->count;
}

static uint8_t pop(Ps2 *ps2) {
  if (ps2->count == 0)
    return 0;
  const uint8_t scancode = ps2->fifo[ps2->read_position];
  ps2->read_position = (ps2->read_position + 1) % PS2_FIFO_CAPACITY;
  --ps2->count;
  return scancode;
}

static bool ps2_read(void *opaque, uint32_t offset, unsigned len, word_t *data) {
  Ps2 *ps2 = opaque;
  *data = 0;
  if (mmio_register_byte(offset, CONFIG_DEVICE_PS2_DATA_OFFSET)) {
    // 从数据寄存器读取会弹出一个扫描码，空队列读零。
    const word_t scancode = pop(ps2);
    const unsigned shift = (offset - CONFIG_DEVICE_PS2_DATA_OFFSET) * 8;
    const word_t mask =
        len == sizeof(word_t) ? UINT32_MAX : (1u << (len * 8)) - 1;
    *data = (scancode >> shift) & mask;
  }
  return true;
}

static void ps2_write(void *opaque, uint32_t offset, unsigned len, word_t data) {
  (void)opaque;
  (void)offset;
  (void)len;
  (void)data;
  // 数据和保留寄存器接受写事务，但保持原值。
}
#endif

void ps2_init(Ps2 *ps2, AddressSpace *space, DeviceMode mode) {
#if CONFIG_HAS_DEVICE_PS2
  if (mode == DEVICE_REPLAY) {
    mmio_map_replay(space, CONFIG_DEVICE_PS2_BASE, CONFIG_DEVICE_PS2_SIZE);
    return;
  }
  mmio_map(space, CONFIG_DEVICE_PS2_BASE, CONFIG_DEVICE_PS2_SIZE,
           MEM_READ | MEM_WRITE, ps2_read, ps2_write, ps2);
  if (SDL_InitSubSystem(SDL_INIT_EVENTS) != 0)
    errx(EXIT_FAILURE, "riscv-nemu PS/2: SDL_InitSubSystem: %s", SDL_GetError());
#else
  (void)ps2;
  (void)space;
  (void)mode;
#endif
}

void ps2_destroy(void) {
#if CONFIG_HAS_DEVICE_PS2
  SDL_QuitSubSystem(SDL_INIT_EVENTS);
#endif
}

void ps2_enqueue_key(Ps2 *ps2, uint32_t scancode, bool keydown) {
#if CONFIG_HAS_DEVICE_PS2
  if (scancode >= SDL_NUM_SCANCODES)
    return;
  const Set2Code key = set2_codes[scancode];
  if (key.code == 0)
    return;
  // 0xE0 标记扩展键，0xF0 标记松键。
  if (key.extended)
    push(ps2, 0xe0);
  if (!keydown)
    push(ps2, 0xf0);
  push(ps2, key.code);
#else
  (void)ps2;
  (void)scancode;
  (void)keydown;
#endif
}
