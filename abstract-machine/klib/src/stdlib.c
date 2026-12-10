#include <klib.h>

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)
static unsigned long int next = 1;

int rand(void) {
  // RAND_MAX assumed to be 32767
  next = next * 1103515245 + 12345;
  return (unsigned int)(next/65536) % 32768;
}

void srand(unsigned int seed) {
  next = seed;
}

int abs(int x) {
  return (x < 0 ? -x : x);
}

static int digit_value(int c) {
  if (isdigit(c)) return c - '0';
  if (c >= 'a' && c <= 'z') return c - 'a' + 10;
  if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
  return -1;
}

static unsigned long long parse_uint(const char *nptr, char **endptr, int base, int *neg) {
  // 统一解析符号、进制前缀和数字主体，包装函数再转换为目标整数类型。
  const char *p = nptr;
  const char *start;
  unsigned long long val = 0;

  while (isspace((unsigned char)*p)) p++;

  *neg = 0;
  if (*p == '+' || *p == '-') {
    *neg = (*p == '-');
    p++;
  }

  if (base == 0) {
    if (*p == '0') {
      if ((p[1] == 'x' || p[1] == 'X') && isxdigit((unsigned char)p[2])) {
        base = 16;
        p += 2;
      } else {
        base = 8;
      }
    } else {
      base = 10;
    }
  } else if (base == 16 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X') && isxdigit((unsigned char)p[2])) {
    p += 2;
  }

  start = p;
  while (1) {
    int d = digit_value((unsigned char)*p);
    if (d < 0 || d >= base) break;
    val = val * base + d;
    p++;
  }

  if (endptr) {
    *endptr = (char *)(p == start ? nptr : p);
  }
  return val;
}

#define def_strto_signed(type, name) \
  type name(const char *nptr, char **endptr, int base) { \
    int neg; \
    unsigned long long val = parse_uint(nptr, endptr, base, &neg); \
    return neg ? (type)(-val) : (type)val; \
  }

#define def_strto_unsigned(type, name) \
  type name(const char *nptr, char **endptr, int base) { \
    int neg; \
    unsigned long long val = parse_uint(nptr, endptr, base, &neg); \
    return neg ? (type)(-val) : (type)val; \
  }

def_strto_signed(long, strtol)
def_strto_unsigned(unsigned long, strtoul)
def_strto_signed(long long, strtoll)
def_strto_unsigned(unsigned long long, strtoull)

int atoi(const char* nptr) {
  return strtol(nptr, NULL, 10);
}

void *malloc(size_t size) {
  // 只增长分配器：Header 仅供 realloc 获得旧大小，free 不回收空间。
  static uintptr_t brk = 0;
  typedef struct {
    size_t size;
  } Header;

  if (size == 0) return NULL;
  if (heap.start == NULL || heap.end == NULL) return NULL;

  if (brk == 0) {
    brk = ROUNDUP(heap.start, sizeof(uintptr_t));
  }

  size = ROUNDUP(size, sizeof(uintptr_t));
  uintptr_t p = ROUNDUP(brk, sizeof(uintptr_t));
  uintptr_t next = p + sizeof(Header) + size;
  if (next < p || next > (uintptr_t)heap.end) {
    return NULL;
  }

  Header *h = (Header *)p;
  h->size = size;
  brk = next;
  return h + 1;
}

void *calloc(size_t nmemb, size_t size) {
  if (nmemb != 0 && size > (size_t)-1 / nmemb) return NULL;
  size *= nmemb;
  void *ret = malloc(size);
  if (ret) memset(ret, 0, size);
  return ret;
}

void *realloc(void *ptr, size_t size) {
  if (ptr == NULL) return malloc(size);
  if (size == 0) {
    free(ptr);
    return NULL;
  }
  void *ret = malloc(size);
  if (ret) {
    typedef struct {
      size_t size;
    } Header;
    Header *h = (Header *)ptr - 1;
    memcpy(ret, ptr, h->size < size ? h->size : size);
  }
  free(ptr);
  return ret;
}

void free(void *ptr) {
  // 整个 AM 程序结束时由平台一次性回收内存，因此这里设计为空操作。
  (void)ptr;
}

void exit(int status) {
  halt(status);
}

#endif
