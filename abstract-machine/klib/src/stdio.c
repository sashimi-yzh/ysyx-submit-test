#include <am.h>
#include <klib.h>
#include <klib-macros.h>
#include <stdarg.h>
#include <limits.h>

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)

// buf 为空时直接输出到串口。count 记录完整长度，即使缓冲区已经写满。
typedef struct {
  char *buf;
  size_t capacity;
  size_t count;
} Output;

static void put_char(Output *out, char ch) {
  if (out->buf == NULL) {
    putch(ch);
  } else if (out->count + 1 < out->capacity) {
    // 给末尾的 '\0' 留一个位置。
    out->buf[out->count] = ch;
  }
  out->count++;
}

// 十进制和十六进制都从最低位开始取，最后倒序输出。
static void print_number(Output *out, unsigned long value, int base,
                         bool negative, int width, char pad) {
  char digits[3 * sizeof(value)];  // 每字节最多需要 3 位十进制数字
  int count = 0;
  do {
    digits[count] = "0123456789abcdef"[value % base];
    count++;
    value /= base;
  } while (value != 0);

  // %5d 在负号前补空格，%05d 在负号后补零。
  int padding = width - count;
  if (negative) padding--;
  if (negative && pad == '0') put_char(out, '-');
  for (int i = 0; i < padding; i++) {
    put_char(out, pad);
  }
  if (negative && pad == ' ') put_char(out, '-');

  while (count > 0) {
    count--;
    put_char(out, digits[count]);
  }
}

int vsnprintf(char *out, size_t n, const char *fmt, va_list ap) {
  Output output = { .buf = out, .capacity = n, .count = 0 };

  while (*fmt != '\0') {
    if (*fmt != '%') {
      put_char(&output, *fmt);
      fmt++;
      continue;
    }

    // 例如 SoC 启动时的 %08x，补零，宽度为 8。
    const char *start = fmt;
    fmt++;
    char pad = (*fmt == '0') ? '0' : ' ';
    int width = 0;
    while (*fmt >= '0' && *fmt <= '9') {
      int digit = *fmt - '0';
      if (width > (INT_MAX - digit) / 10) width = INT_MAX;
      else width = width * 10 + digit;
      fmt++;
    }

    // RT-Thread 启动时用 %ld 打印数据段大小。
    bool is_long = (*fmt == 'l');
    if (is_long) fmt++;

    char type = *fmt;
    if (type != '\0') fmt++;
    switch (type) {
      case 'c':
        put_char(&output, (char)va_arg(ap, int));
        break;

      case 's': {
        const char *s = va_arg(ap, const char *);
        if (s == NULL) s = "(null)";
        while (*s) {
          put_char(&output, *s);
          s++;
        }
        break;
      }

      case 'd': {
        long value = is_long ? va_arg(ap, long) : va_arg(ap, int);
        // 在无符号域取绝对值，最小负数也能正确输出。
        unsigned long magnitude = value;
        if (value < 0) magnitude = 0 - magnitude;
        print_number(&output, magnitude, 10, value < 0, width, pad);
        break;
      }

      case 'u':
      case 'x': {
        unsigned long value = is_long ? va_arg(ap, unsigned long) : va_arg(ap, unsigned int);
        int base = (type == 'x') ? 16 : 10;
        print_number(&output, value, base, false, width, pad);
        break;
      }

      case '%':
        put_char(&output, '%');
        break;

      default:
        // 未识别的格式原样输出，包括末尾单独的 '%'。
        while (start < fmt) {
          put_char(&output, *start);
          start++;
        }
        break;
    }
  }

  if (out != NULL && n > 0) {
    size_t end = output.count < n ? output.count : n - 1;
    out[end] = '\0';
  }
  return output.count;
}

int vsprintf(char *out, const char *fmt, va_list ap) {
  return vsnprintf(out, (size_t)-1, fmt, ap);
}

int sprintf(char *out, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int ret = vsnprintf(out, (size_t)-1, fmt, ap);
  va_end(ap);
  return ret;
}

int snprintf(char *out, size_t n, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int ret = vsnprintf(out, n, fmt, ap);
  va_end(ap);
  return ret;
}

int printf(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int ret = vsnprintf(NULL, 0, fmt, ap);
  va_end(ap);
  return ret;
}

#endif
