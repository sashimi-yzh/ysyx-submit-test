#include <am.h>
#include <klib.h>

#define MSTATUS_MPP_M ((uintptr_t)3 << 11)
#define MCAUSE_INTERRUPT_BIT \
  ((uintptr_t)1 << (sizeof(uintptr_t) * 8 - 1))

// runner 当前为单核平台，因此只需维护一个全局事件处理器。
static Context *(*user_handler)(Event, Context *) = NULL;

static void print_trap_context(const Context *c) {
  printf("Trap CSR: mcause=0x%08x mepc=0x%08x mtval=0x%08x mstatus=0x%08x\n",
         (unsigned)c->mcause, (unsigned)c->mepc,
         (unsigned)c->mtval, (unsigned)c->mstatus);
}

Context *__am_irq_handle(Context *c) {
  Event ev = {.event = EVENT_ERROR, .cause = c->mcause};
  const char *diagnostic = NULL;

  switch (c->mcause) {
    case 0: diagnostic = "misaligned instruction target"; break;
    case 1: diagnostic = "instruction fetch rejected by memory"; break;
    case 2: diagnostic = "illegal or unsupported instruction/CSR access"; break;
    case 3: diagnostic = "unexpected EBREAK or debug trigger"; break;
    case 4: diagnostic = "misaligned load address"; break;
    case 5: diagnostic = "load rejected by memory or device"; break;
    case 6: diagnostic = "misaligned store/AMO address"; break;
    case 7: diagnostic = "store/AMO rejected by memory or device"; break;
    case 8: diagnostic = "unexpected U-mode ECALL"; break;
    case 9: diagnostic = "unexpected S-mode ECALL"; break;
    case 11:
      ev.event = (c->GPR1 == (uintptr_t)-1) ? EVENT_YIELD : EVENT_SYSCALL;
      // ECALL 由软件处理，返回时从下一条指令继续。
      c->mepc += 4;
      break;
    case 12:
      ev.event = EVENT_PAGEFAULT;
      diagnostic = "instruction translation or execute permission failed";
      break;
    case 13:
      ev.event = EVENT_PAGEFAULT;
      diagnostic = "load translation or read permission failed";
      break;
    case 15:
      ev.event = EVENT_PAGEFAULT;
      diagnostic = "store translation or write permission failed";
      break;
    case MCAUSE_INTERRUPT_BIT | 3:
      ev.event = EVENT_IRQ_IODEV;
      diagnostic = "unhandled machine software interrupt";
      break;
    case MCAUSE_INTERRUPT_BIT | 7:
      ev.event = EVENT_IRQ_TIMER;
      diagnostic = "unhandled machine timer interrupt";
      break;
    case MCAUSE_INTERRUPT_BIT | 11:
      ev.event = EVENT_IRQ_IODEV;
      diagnostic = "unhandled machine external interrupt";
      break;
    default:
      diagnostic = (c->mcause & MCAUSE_INTERRUPT_BIT) ?
          "unknown interrupt cause" : "unknown exception cause";
      break;
  }

  // 应用处理器接收已分类事件，并可返回另一个上下文。启动阶段由 AM 报告未处理的异常。
  if (user_handler) {
    c = user_handler(ev, c);
    assert(c != NULL);
  } else if (diagnostic) {
    print_trap_context(c);
    panic(diagnostic);
  }
  return c;
}

extern void __am_asm_trap(void);

bool cte_init(Context *(*handler)(Event, Context *)) {
  // mtvec 使用 direct 模式，所有同步异常进入同一汇编保存入口。
  asm volatile("csrw mtvec, %0" : : "r"(__am_asm_trap));

  // 保存上层处理器，由 __am_irq_handle 在完整上下文上调用。
  user_handler = handler;

  return true;
}

Context *kcontext(Area kstack, void (*entry)(void *), void *arg) {
  // 上下文按 16 字节对齐，确保 trap.S 调用 C 函数时符合 RISC-V ABI。
  uintptr_t top = (uintptr_t)kstack.end & ~(uintptr_t)0xf;
  Context *c = (Context *)(top - sizeof(Context));
  memset(c, 0, sizeof(*c));
  c->mepc = (uintptr_t)entry;
  // mret 后继续运行在 M-mode；runner 暂不提供用户态地址空间。
  c->mstatus = MSTATUS_MPP_M;
  // 新上下文不会经过 _start，必须显式继承当前 global pointer。否则编译器
  // 在 entry 中生成的 gp-relative 访问会以零为基址，首次切换后立即访存异常。
  uintptr_t gp;
  asm volatile("mv %0, gp" : "=r"(gp));
  c->gpr[3] = gp;
  c->gpr[10] = (uintptr_t)arg;
  return c;
}

void yield() {
  register uintptr_t syscall_number asm("x" TOSTRING(CONFIG_SYSCALL_GPR)) = (uintptr_t)-1;
  asm volatile("ecall" : : "r"(syscall_number) : "memory");
}

bool ienabled() {
  uintptr_t mstatus;
  asm volatile("csrr %0, mstatus" : "=r"(mstatus));
  return (mstatus & (1u << 3)) != 0;
}

void iset(bool enable) {
  if (enable) {
    asm volatile("csrsi mstatus, 8");
  } else {
    asm volatile("csrci mstatus, 8");
  }
}
