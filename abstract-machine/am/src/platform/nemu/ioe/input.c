#include <am.h>
#include <nemu.h>

#define KEYDOWN_MASK 0x8000

void __am_input_keybrd(AM_INPUT_KEYBRD_T *kbd) {//
  // i8042 键盘数据寄存器是 32-bit
  // bit15 = keydown
  // 低 15 位 = keycode
  uint32_t scancode = inl(KBD_ADDR);

  if (scancode == 0) {
    kbd->keydown = false;
    kbd->keycode = AM_KEY_NONE;
  } else {
    kbd->keydown = (scancode & KEYDOWN_MASK) != 0;
    kbd->keycode = scancode & ~KEYDOWN_MASK;
  }//
}
