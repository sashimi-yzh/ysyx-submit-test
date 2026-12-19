#include <am.h>
#include <klib.h>

// 测试框架只靠 putch 和逐字节比较，避免 klib 出错时连报错也失效。
static void log_text(const char *s) {
  while (*s) putch(*s++);
}

static bool same(const void *a, const void *b, size_t n) {
  const unsigned char *x = a, *y = b;
  for (size_t i = 0; i < n; i++) {
    if (x[i] != y[i]) return false;
  }
  return true;
}

static const char *current;

static void report(const char *status) {
  log_text(status);
  log_text(current);
  putch('\n');
}

#define TEST(fn) do { current = #fn; report("[TEST] "); } while (0)
#define PASS() report("[PASS] ")
#define CHECK(expr) do {                     \
  if (!(expr)) {                             \
    report("[FAIL] ");                       \
    log_text("  " #expr "\n");               \
    halt(1);                                 \
  }                                          \
} while (0)

static void test_memory(void) {
  // 两端保留字符，检查越界写。中间包含零字节和最高位为 1 的字节。
  char buf[] = "<abcd>";
  const char src[] = "A\0B\xff!";
  TEST(memcpy);
  CHECK(memcpy(buf + 1, src, 0) == buf + 1);
  CHECK(same(buf, "<abcd>", 7));
  CHECK(memcpy(buf + 1, src, 4) == buf + 1);
  CHECK(same(buf, "<A\0B\xff>", 7));
  PASS();

  TEST(memset);
  CHECK(memset(buf + 1, 0, 0) == buf + 1);
  CHECK(same(buf, "<A\0B\xff>", 7));
  CHECK(memset(buf + 1, 0x158, 4) == buf + 1);
  CHECK(same(buf, "<XXXX>", 7));
  CHECK(memset(buf + 2, 0, 2) == buf + 2);
  CHECK(same(buf, "<X\0\0X>", 7));
  PASS();

  TEST(memmove);
  char m[] = "12345";
  CHECK(memmove(m + 1, m, 4) == m + 1);
  CHECK(same(m, "11234", 6));
  CHECK(memmove(m, m + 1, 4) == m);
  CHECK(same(m, "12344", 6));
  CHECK(memmove(m, m, 5) == m);
  CHECK(memmove(m, m + 1, 0) == m && same(m, "12344", 6));
  PASS();

  TEST(memcmp);
  CHECK(memcmp("a", "b", 0) == 0);
  CHECK(memcmp("abX", "abY", 2) == 0);
  CHECK(memcmp("a\0b", "a\0c", 3) < 0);
  CHECK(memcmp("\xff", "\x01", 1) > 0);
  PASS();
}

static void test_strings(void) {
  TEST(strlen);
  CHECK(strlen("") == 0 && strlen("abc") == 3);
  CHECK(strlen("a\0bc") == 1);
  PASS();

  char buf[] = "<.....>";
  TEST(strcpy);
  CHECK(strcpy(buf + 1, "ab") == buf + 1);
  CHECK(same(buf, "<ab\0..>", 8));
  PASS();

  TEST(strcat);
  CHECK(strcat(buf + 1, "cd") == buf + 1);
  CHECK(same(buf, "<abcd\0>", 8));
  PASS();

  TEST(strncpy);
  CHECK(strncpy(buf + 1, "xy", 0) == buf + 1);
  CHECK(same(buf, "<abcd\0>", 8));
  CHECK(strncpy(buf + 1, "xyz", 2) == buf + 1);
  CHECK(same(buf, "<xycd\0>", 8));
  CHECK(strncpy(buf + 1, "z", 4) == buf + 1);
  CHECK(same(buf, "<z\0\0\0\0>", 8));
  PASS();

  TEST(strcmp);
  CHECK(strcmp("abc", "abc") == 0);
  CHECK(strcmp("ab", "abc") < 0);
  CHECK(strcmp("abz", "aba") > 0);
  CHECK(strcmp("\xff", "\x01") > 0);
  PASS();

  TEST(strncmp);
  CHECK(strncmp("a", "b", 0) == 0);
  CHECK(strncmp("abc", "abd", 2) == 0);
  CHECK(strncmp("abc", "abd", 3) < 0);
  CHECK(strncmp("ab", "a", 2) > 0);
  CHECK(strncmp("a\0x", "a\0y", 3) == 0);
  PASS();
}

static void test_malloc(void) {
  TEST(malloc);
  CHECK(malloc(0) == NULL);
  unsigned char *a = malloc(9);
  unsigned char *b = malloc(3);
  CHECK(a && b && (uintptr_t)b >= (uintptr_t)a + 9);
  CHECK(((uintptr_t)b & 7) == 0);
  a[8] = 42;
  b[0] = 7;
  CHECK(a[8] == 42 && b[0] == 7);
  PASS();
}

// 独立的堆和 Linux i386 系统调用，不依赖 AM 启动代码和宿主 libc。
static unsigned char pool[4096] __attribute__((aligned(8)));
Area heap = {pool, pool + sizeof(pool)};

void halt(int code) {
  __asm__ volatile("int $0x80" : : "a"(1), "b"(code) : "memory");
  __builtin_unreachable();
}

// 仅在 printf 用例中截取字符，其他输出直接写到终端。
static bool capture;
static char output[32];
static size_t count;

void putch(char ch) {
  if (!capture) {
    int result;
    __asm__ volatile("int $0x80" : "=a"(result)
                     : "0"(4), "b"(1), "c"(&ch), "d"(1) : "memory");
    return;
  }
  if (count < sizeof(output)) output[count] = ch;
  count++;
}

// 通过可变参数构造 va_list，直接测试两个 v 系列入口。
static void test_va_format(const char *fmt, ...) {
  char buf[16];
  va_list ap;
  TEST(vsprintf);
  va_start(ap, fmt);
  int n = vsprintf(buf, fmt, ap);
  va_end(ap);
  CHECK(n == 5 && same(buf, "ab:-7", 6));
  PASS();

  TEST(vsnprintf);
  buf[4] = '!';
  va_start(ap, fmt);
  n = vsnprintf(buf, 4, fmt, ap);
  va_end(ap);
  CHECK(n == 5 && same(buf, "ab:\0!", 5));
  PASS();
}

static void test_stdio(void) {
  char buf[64];
  TEST(sprintf);
  CHECK(sprintf(buf, "%s %c %% %05d %08x", "ok", 'A', -42, 0xabu) == 21);
  CHECK(same(buf, "ok A % -0042 000000ab", 22));
  CHECK(sprintf(buf, "%u %d %ld", 0xffffffffu, 0, -2147483647L - 1) == 24);
  CHECK(same(buf, "4294967295 0 -2147483648", 25));
  PASS();

  TEST(snprintf);
  char small[] = "<....>";
  CHECK(snprintf(small + 1, 0, "abc") == 3 && same(small, "<....>", 7));
  CHECK(snprintf(small + 1, 1, "abc") == 3 && same(small, "<\0...>", 7));
  CHECK(snprintf(small + 1, 4, "abcde") == 5 && same(small, "<abc\0>", 7));
  PASS();

  TEST(printf);
  capture = true;
  int n = printf("%s %d %x", "ok", -7, 42u);
  capture = false;
  CHECK(n == 8 && count == 8 && same(output, "ok -7 2a", 8));
  PASS();
}

void _start(void) {
  log_text("===== KLIB TEST =====\n");
  test_memory();
  test_strings();
  test_malloc();
  test_va_format("%s:%d", "ab", -7);
  test_stdio();
  log_text("KLIB TEST PASS\n");
  halt(0);
}
