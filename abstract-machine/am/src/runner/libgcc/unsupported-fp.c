#include <klib.h>

// runner 不启用浮点 ISA。保留编译器可能引用的 ABI 符号，但一旦实际执行就
// 明确终止，避免用不完整的软件浮点实现产生静默错误。
double __muldf3(double a, double b) {
  (void)a;
  (void)b;
  panic("floating-point helpers are unsupported on runner");
}

long long __fixdfdi(double a) {
  (void)a;
  panic("floating-point helpers are unsupported on runner");
}
