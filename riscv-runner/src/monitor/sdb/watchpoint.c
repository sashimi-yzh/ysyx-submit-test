#include "watchpoint.h"

#include <monitor/sdb.h>

#include <err.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "expr.h"

typedef struct Watchpoint {
  uint64_t id;
  char *source;
  uint32_t value;
  struct Watchpoint *next;
} Watchpoint;

static Watchpoint *head;
static uint64_t next_id = 1;

static void free_watchpoint(Watchpoint *watch) {
  free(watch->source);
  free(watch);
}

void watchpoint_add(const LoadedModel *dut, const char *source) {
  // 先算一次，第一次单步时就有旧值可以比较。
  ExprResult initial;
  if (!expr_eval(source, dut, &initial)) {
    printf("cannot create watchpoint: %s\n", initial.error);
    return;
  }

  Watchpoint *watch = malloc(sizeof(*watch));
  if (!watch) err(EXIT_FAILURE, "allocate watchpoint");
  *watch = (Watchpoint){.id = next_id++, .source = strdup(source),
                        .value = initial.value};
  if (!watch->source) err(EXIT_FAILURE, "copy watchpoint expression");

  // 新观察点接在链表末尾，列表和触发提示都按添加顺序显示。
  Watchpoint **tail = &head;
  while (*tail) tail = &(*tail)->next;
  *tail = watch;

  printf("watchpoint %" PRIu64 ": %s (initial=0x%08" PRIx32 ")\n",
         watch->id, source, watch->value);
  if (!initial.has_dynamic_dependency) {
    puts("warning: expression has no register or memory dependency");
  }
}

void watchpoint_delete(uint64_t id) {
  // link 指着 head 或上一节点的 next。删除时把 *link 改成被删节点的 next。
  Watchpoint **link = &head;
  while (*link && (*link)->id != id) link = &(*link)->next;
  if (!*link) {
    printf("watchpoint %" PRIu64 " does not exist\n", id);
    return;
  }

  Watchpoint *watch = *link;
  *link = watch->next;
  free_watchpoint(watch);
  printf("watchpoint %" PRIu64 " deleted\n", id);
}

void watchpoint_print(void) {
  if (!head) puts("no watchpoints");
  for (const Watchpoint *watch = head; watch; watch = watch->next) {
    printf("%" PRIu64 "  0x%08" PRIx32 "  %s\n", watch->id, watch->value, watch->source);
  }
}

bool watchpoint_check(const LoadedModel *dut) {
  // 一条指令可能同时触发几个观察点，所以整条链表都要查完。
  bool stop = false;
  for (Watchpoint *watch = head; watch; watch = watch->next) {
    ExprResult current;
    if (!expr_eval(watch->source, dut, &current)) {
      printf("watchpoint %" PRIu64 " evaluation failed: %s\n  %s\n",
             watch->id, watch->source, current.error);
      stop = true;
    } else if (current.value != watch->value) {
      printf("watchpoint %" PRIu64 " changed: %s\n"
             "  old = 0x%08" PRIx32 "\n  new = 0x%08" PRIx32 "\n",
             watch->id, watch->source, watch->value, current.value);
      // 这次的新值就是下一步的旧值。
      watch->value = current.value;
      stop = true;
    }
  }
  return stop;
}

void watchpoint_clear(void) {
  while (head) {
    Watchpoint *watch = head;
    head = watch->next;
    free_watchpoint(watch);
  }
  next_id = 1;
}
