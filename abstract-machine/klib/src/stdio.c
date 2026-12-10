#include <klib.h>

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)

// 格式化接口共用同一个输出游标：stream=true 时写 putch，否则写缓冲区。
// pos 始终统计“本应输出”的长度，从而满足 snprintf 的返回值语义。
typedef struct {
  char *buf;
  size_t size;
  size_t pos;
  int stream;
} Out;

enum { LEN_NONE, LEN_HH, LEN_H, LEN_L, LEN_LL, LEN_Z };

static void out_ch(Out *out, char ch) {
  if (out->stream) {
    putch(ch);
  } else if (out->buf && out->size && out->pos + 1 < out->size) {
    out->buf[out->pos] = ch;
  }
  out->pos++;
}

static void out_repeat(Out *out, char ch, int n) {
  while (n-- > 0) out_ch(out, ch);
}

static int utoa_base(unsigned long long val, unsigned base, int upper, char *buf) {
  const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  char tmp[32];
  int len = 0;
  int i = 0;

  if (val == 0) tmp[len++] = '0';
  while (val) {
    tmp[len++] = digits[val % base];
    val /= base;
  }
  while (len) buf[i++] = tmp[--len];
  buf[i] = '\0';
  return i;
}

static void out_strn(Out *out, const char *s, int len) {
  for (int i = 0; i < len; i++) out_ch(out, s[i]);
}

static int parse_int(const char **pfmt) {
  int x = 0;
  while (isdigit((unsigned char)**pfmt)) {
    x = x * 10 + **pfmt - '0';
    (*pfmt)++;
  }
  return x;
}

static int format_to(Out *out, const char *fmt, va_list ap) {
  // 按“标志、宽度、精度、长度、转换符”的顺序解析标准 printf 子集。
  while (*fmt) {
    if (*fmt != '%') {
      out_ch(out, *fmt++);
      continue;
    }

    fmt++;
    if (*fmt == '%') {
      out_ch(out, *fmt++);
      continue;
    }

    int left = 0, plus = 0, space = 0, alt = 0, zero = 0;
    int width = 0, precision = -1;
    int len = LEN_NONE;

    for (int done = 0; !done; fmt++) {
      switch (*fmt) {
        case '-': left = 1; break;
        case '+': plus = 1; break;
        case ' ': space = 1; break;
        case '#': alt = 1; break;
        case '0': zero = 1; break;
        default: done = 1; fmt--; break;
      }
    }

    if (*fmt == '*') {
      width = va_arg(ap, int);
      if (width < 0) {
        left = 1;
        width = -width;
      }
      fmt++;
    } else {
      width = parse_int(&fmt);
    }

    if (*fmt == '.') {
      fmt++;
      if (*fmt == '*') {
        precision = va_arg(ap, int);
        if (precision < 0) precision = -1;
        fmt++;
      } else {
        precision = parse_int(&fmt);
      }
    }

    if (*fmt == 'h') {
      fmt++;
      len = (*fmt == 'h') ? (fmt++, LEN_HH) : LEN_H;
    } else if (*fmt == 'l') {
      fmt++;
      len = (*fmt == 'l') ? (fmt++, LEN_LL) : LEN_L;
    } else if (*fmt == 'z') {
      fmt++;
      len = LEN_Z;
    }

    char conv = *fmt ? *fmt++ : '\0';
    char num[64];
    const char *text = num;
    int text_len = 0;
    char sign = '\0';
    const char *prefix = "";
    int prefix_len = 0;
    unsigned base = 10;
    int upper = 0;

    switch (conv) {
      case 'c':
        num[0] = (char)va_arg(ap, int);
        text_len = 1;
        precision = -1;
        zero = 0;
        break;

      case 's':
        text = va_arg(ap, const char *);
        if (!text) text = "(null)";
        text_len = strlen(text);
        if (precision >= 0 && precision < text_len) text_len = precision;
        precision = -1;
        zero = 0;
        break;

      case 'p': {
        unsigned long long val = (uintptr_t)va_arg(ap, void *);
        text_len = utoa_base(val, 16, 0, num);
        prefix = "0x";
        prefix_len = 2;
        break;
      }

      case 'd':
      case 'i': {
        long long val;
        if (len == LEN_LL) val = va_arg(ap, long long);
        else if (len == LEN_L) val = va_arg(ap, long);
        else if (len == LEN_Z) val = va_arg(ap, intptr_t);
        else val = va_arg(ap, int);

        unsigned long long u;
        if (val < 0) {
          sign = '-';
          u = (unsigned long long)(-(val + 1)) + 1;
        } else {
          sign = plus ? '+' : (space ? ' ' : '\0');
          u = val;
        }
        text_len = utoa_base(u, 10, 0, num);
        break;
      }

      case 'u':
      case 'o':
      case 'x':
      case 'X': {
        unsigned long long val;
        if (len == LEN_LL) val = va_arg(ap, unsigned long long);
        else if (len == LEN_L) val = va_arg(ap, unsigned long);
        else if (len == LEN_Z) val = va_arg(ap, size_t);
        else val = va_arg(ap, unsigned int);

        base = (conv == 'o') ? 8 : ((conv == 'x' || conv == 'X') ? 16 : 10);
        upper = (conv == 'X');
        text_len = utoa_base(val, base, upper, num);
        if (alt && val != 0) {
          if (base == 8) {
            prefix = "0";
            prefix_len = 1;
          } else if (base == 16) {
            prefix = upper ? "0X" : "0x";
            prefix_len = 2;
          }
        }
        break;
      }

      default:
        out_ch(out, '%');
        if (conv) out_ch(out, conv);
        continue;
    }

    if (precision == 0 && text_len == 1 && text[0] == '0' && conv != 'p') {
      text_len = 0;
    }
    if (precision >= 0) zero = 0;

    int zeros = (precision > text_len) ? precision - text_len : 0;
    int total = text_len + zeros + prefix_len + (sign ? 1 : 0);
    int pad = (width > total) ? width - total : 0;

    if (!left && !zero) out_repeat(out, ' ', pad);
    if (sign) out_ch(out, sign);
    out_strn(out, prefix, prefix_len);
    if (!left && zero) out_repeat(out, '0', pad);
    out_repeat(out, '0', zeros);
    out_strn(out, text, text_len);
    if (left) out_repeat(out, ' ', pad);
  }
  return out->pos;
}

int printf(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int ret = vprintf(fmt, ap);
  va_end(ap);
  return ret;
}

int vprintf(const char *fmt, va_list ap) {
  Out out = { .buf = NULL, .size = 0, .pos = 0, .stream = 1 };
  va_list aq;
  va_copy(aq, ap);
  int ret = format_to(&out, fmt, aq);
  va_end(aq);
  return ret;
}

int vsprintf(char *out, const char *fmt, va_list ap) {
  return vsnprintf(out, (size_t)-1, fmt, ap);
}

int sprintf(char *out, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int ret = vsprintf(out, fmt, ap);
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

int vsnprintf(char *out, size_t n, const char *fmt, va_list ap) {
  Out o = { .buf = out, .size = n, .pos = 0, .stream = 0 };
  va_list aq;
  va_copy(aq, ap);
  int ret = format_to(&o, fmt, aq);
  va_end(aq);
  if (out && n) {
    out[o.pos < n ? o.pos : n - 1] = '\0';
  }
  return ret;
}

static void assign_signed(va_list ap, int len, long long val) {
  switch (len) {
    case LEN_HH: *va_arg(ap, signed char *) = val; break;
    case LEN_H:  *va_arg(ap, short *) = val; break;
    case LEN_L:  *va_arg(ap, long *) = val; break;
    case LEN_LL: *va_arg(ap, long long *) = val; break;
    case LEN_Z:  *va_arg(ap, intptr_t *) = val; break;
    default:     *va_arg(ap, int *) = val; break;
  }
}

static void assign_unsigned(va_list ap, int len, unsigned long long val) {
  switch (len) {
    case LEN_HH: *va_arg(ap, unsigned char *) = val; break;
    case LEN_H:  *va_arg(ap, unsigned short *) = val; break;
    case LEN_L:  *va_arg(ap, unsigned long *) = val; break;
    case LEN_LL: *va_arg(ap, unsigned long long *) = val; break;
    case LEN_Z:  *va_arg(ap, size_t *) = val; break;
    default:     *va_arg(ap, unsigned int *) = val; break;
  }
}

static const char *limited_number(const char *pstr, int width, char *buf, size_t bufsz) {
  if (width <= 0) return pstr;
  size_t i = 0;
  while (i + 1 < bufsz && i < (size_t)width && pstr[i]) {
    buf[i] = pstr[i];
    i++;
  }
  buf[i] = '\0';
  return buf;
}

int __am_vsscanf_internal(const char *str, const char **end_pstr, const char *fmt, va_list ap) {
  // scanf 只消费内存字符串，不为裸机引入输入流和回退缓冲机制。
  const char *pstr = str;
  int assigned = 0;

  while (*fmt) {
    if (isspace((unsigned char)*fmt)) {
      while (isspace((unsigned char)*fmt)) fmt++;
      while (isspace((unsigned char)*pstr)) pstr++;
      continue;
    }

    if (*fmt != '%') {
      if (*pstr != *fmt) break;
      pstr++;
      fmt++;
      continue;
    }

    fmt++;
    if (*fmt == '%') {
      if (*pstr != '%') break;
      pstr++;
      fmt++;
      continue;
    }

    int suppress = 0;
    int width = 0;
    int len = LEN_NONE;

    if (*fmt == '*') {
      suppress = 1;
      fmt++;
    }
    width = parse_int(&fmt);
    if (*fmt == 'h') {
      fmt++;
      len = (*fmt == 'h') ? (fmt++, LEN_HH) : LEN_H;
    } else if (*fmt == 'l') {
      fmt++;
      len = (*fmt == 'l') ? (fmt++, LEN_LL) : LEN_L;
    } else if (*fmt == 'z') {
      fmt++;
      len = LEN_Z;
    }

    char conv = *fmt ? *fmt++ : '\0';
    if (conv != 'c' && conv != '[') {
      while (isspace((unsigned char)*pstr)) pstr++;
    }

    switch (conv) {
      case 'd':
      case 'i': {
        char tmp[128];
        char *end;
        const char *src = limited_number(pstr, width, tmp, sizeof(tmp));
        long long val = strtoll(src, &end, conv == 'i' ? 0 : 10);
        if (end == src) goto end;
        pstr += end - src;
        if (!suppress) {
          assign_signed(ap, len, val);
          assigned++;
        }
        break;
      }

      case 'u':
      case 'o':
      case 'x':
      case 'X': {
        char tmp[128];
        char *end;
        int base = (conv == 'o') ? 8 : ((conv == 'u') ? 10 : 16);
        const char *src = limited_number(pstr, width, tmp, sizeof(tmp));
        unsigned long long val = strtoull(src, &end, base);
        if (end == src) goto end;
        pstr += end - src;
        if (!suppress) {
          assign_unsigned(ap, len, val);
          assigned++;
        }
        break;
      }

      case 's': {
        char *dst = suppress ? NULL : va_arg(ap, char *);
        int n = 0;
        while (*pstr && !isspace((unsigned char)*pstr) && (width == 0 || n < width)) {
          if (!suppress) dst[n] = *pstr;
          pstr++;
          n++;
        }
        if (n == 0) goto end;
        if (!suppress) {
          dst[n] = '\0';
          assigned++;
        }
        break;
      }

      case 'c': {
        char *dst = suppress ? NULL : va_arg(ap, char *);
        int n = width ? width : 1;
        for (int i = 0; i < n; i++) {
          if (*pstr == '\0') goto end;
          if (!suppress) dst[i] = *pstr;
          pstr++;
        }
        if (!suppress) assigned++;
        break;
      }

      default:
        printf("Unsupported conversion specifier '%c'\n", conv);
        assert(0);
    }
  }

end:
  if (end_pstr) {
    *end_pstr = pstr;
  }
  return assigned;
}

int vsscanf(const char *str, const char *fmt, va_list ap) {
  return __am_vsscanf_internal(str, NULL, fmt, ap);
}

int sscanf(const char *str, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vsscanf(str, fmt, ap);
  va_end(ap);
  return r;
}

int __isoc99_sscanf(const char *str, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vsscanf(str, fmt, ap);
  va_end(ap);
  return r;
}

#endif
