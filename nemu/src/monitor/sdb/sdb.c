/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>
#include <cpu/cpu.h>
#include <readline/readline.h>
#include <readline/history.h>
#include "sdb.h"
#include <memory/vaddr.h>
#include <memory/paddr.h>
#include <limits.h>

static int is_batch_mode = false;

void init_regex();
void init_wp_pool();

/* We use the `readline' library to provide more flexibility to read from stdin. */
static char* rl_gets() {
  static char *line_read = NULL;

  if (line_read) {
    free(line_read);
    line_read = NULL;
  }

  line_read = readline("(nemu) ");

  if (line_read && *line_read) {
    add_history(line_read);
  }

  return line_read;
}

static int cmd_c(char *args) {
  cpu_exec(-1);
  return 0;
}


static int cmd_q(char *args) {
	nemu_state.state = NEMU_QUIT;
  return -1;
}

static int cmd_help(char *args);

static int cmd_si(char *args){
  char *arg = strtok(NULL, " ");
  int step = 1;
  if (arg == NULL) {
    cpu_exec(step);
  }
  else if(arg != NULL){
    step = atoi(arg);
    cpu_exec(step);
  }
  return 0;
}


static int cmd_info(char *args) {
  char *arg = strtok(NULL, " ");  

  if (arg == NULL) {
    printf("info r - 显示寄存器信息\n");
    printf("info w - 显示所有监视点\n");
    return 0;
  } else if (strcmp(arg, "r") == 0) {
    isa_reg_display();  // 显示寄存器
  } else if (strcmp(arg, "w") == 0) {
    // 显示所有监视点
    if (get_head() == NULL) {
      printf("无活跃的监视点\n");
      return 0;
    }
    printf("%-10s %-20s %s\n", "序号", "表达式", "上一次的值");
    printf("-----------------------------------------\n");
    WP *wp = get_head();
    while (wp != NULL) {
      printf("%-10d %-20s 0x%08x\n", 
             wp->NO, 
             wp->expr, 
             wp->old_val);
      wp = wp->next;
    }
  } else {
    printf("未知参数: info %s\n", arg);
  }
  return 0;
}

static int cmd_watchpoint(char *args) { 
  if (args == NULL || args[0] == '\0') {
    printf("用法: watch <表达式>\n示例: watch $t0 + 0x10 或 watch *0x80000000\n");
    return 0;
  }

  WP *wp = new_wp();
  strncpy(wp->expr, args, 127); 
  wp->expr[127] = '\0';

  bool success;
  uint32_t val = expr(args, &success);
  if (!success) {
    free_wp(wp);
    printf("错误：表达式解析失败\n");
    return 0;
  }
  wp->old_val = val;

  // 将新监视点加入在用链表头部
  wp->next = get_head();
  set_head(wp);

  printf("已设置监视点 %d: %s(初始值: 0x%08x)\n", wp->NO, wp->expr, wp->old_val);
  return 0;
}

static int cmd_delete_watchpoint(char *args) { 
  if (args == NULL || args[0] == '\0') {
    printf("用法: d <监视点序号>\n示例: d 1\n");
    printf("使用 info w 查看所有监视点序号\n");
    return 0;
  }

  int no = atoi(args);
  if (no <= 0) {
    printf("错误：无效的序号 %s\n", args);
    return 0;
  }

  WP *wp = find_wp_by_no(no);
  if (wp == NULL) {
    printf("错误：未找到序号为 %d 的监视点\n", no);
    return 0;
  }

  free_wp(wp);
  printf("已删除监视点 %d\n", no);
  return 0;
}

static int cmd_x_N_EXPR(char *args){
  char *arg1 = strtok(NULL, " ");  
  char *arg2 = strtok(NULL, "");  
  if (arg1 == NULL || arg2 == NULL) {
    printf("用法: x N EXPR\n示例: x 10 $esp 或 x 4 0x80000000+0x100\n");
    return 0;
  }
  int n = atoi(arg1);
  if (n <= 0) {
    printf("错误: N必须是正整数: %s\n", arg1);
    return 0;
  }

  // 对表达式求值获取地址
  bool success;
  vaddr_t addr = expr(arg2, &success);
  if (!success) {
    printf("错误: 表达式求值失败: %s\n", arg2);
    return 0;
  }

  // 读取并显示内存内容
  for (int i = 0; i < n; i++) {
    uint32_t data = vaddr_read(addr + i * 4, 4);
    printf("0x%08x: 0x%08x\n", addr + i * 4, data);
  }
  return 0;
}

static int cmd_print_expr(char *args) {
  if (args == NULL || args[0] == '\0') {
    printf("用法: p <表达式>\n");
    return 0;
  }

  bool success;
  word_t result = expr(args, &success);

  success?printf("结果: 0x%08x (%u)\n",result,result):printf("求值失败\n");

  return 0;
}

static int cmd_ptest(char *args) {
  const char *nemu_home = getenv("NEMU_HOME");
  if (nemu_home == NULL) {
    printf("错误：请先通过 setup.sh 设置 NEMU_HOME\n");
    return 0;
  }
  char input_path[PATH_MAX];
  int path_len = snprintf(input_path, sizeof(input_path),
      "%s/tools/gen-expr/build/input", nemu_home);
  if (path_len < 0 || path_len >= (int)sizeof(input_path)) {
    printf("错误：表达式测试文件路径过长\n");
    return 0;
  }
  FILE *fp = fopen(input_path, "r");
  if (fp == NULL) {
    printf("错误：无法打开测试文件\n");
    return 0;
  }

  char line[128];
  unsigned int total = 0, wrong = 0;

  printf("开始表达式测试\n");

  while (fgets(line, sizeof(line), fp)) { //fgets到达文件末尾时返回NULL
    line[strcspn(line,"\n")] = 0;
    if (line[0] == '\0') continue;

    unsigned expected;
    char expr_str[128];
    
    if (sscanf(line, "%u %[^\n]", &expected, expr_str) != 2) {  //%[^\n]匹配除换行符以外的任意字符
      printf("格式错误: %s\n", line);
      wrong++;
      continue;
    }

    bool success;
    word_t actual = expr(expr_str, &success);
    
    total++;
    if (!success) {
      printf("第%d行: 表达式解析失败: %s\n", total, expr_str);
      wrong++;
    } else if (actual != expected) {
      printf("第%d行: 表达式计算错误: %s (期望值: %u, 实际值: %u)\n", 
             total, expr_str, expected, actual);
      wrong++;
    }
  }

  fclose(fp);
  
  if (wrong == 0) {
    printf("测试完成: 全部 %d 个测试用例通过\n", total);
  } else {
    printf("测试完成: 总计 %d, 错误 %d, 正确率 %.2f%%\n", 
           total, wrong, total ? (float)(total - wrong) / total * 100 : 0);
  }
  return 0;
}

static struct {
  const char *name;
  const char *description;
  int (*handler) (char *);
} cmd_table [] = {
  { "help", "Display information about all supported commands", cmd_help },
  { "c", "Continue the execution of the program", cmd_c },
  { "q", "Exit NEMU", cmd_q },

  /* TODO: Add more commands */
  { "si", "Step into the next instruction", cmd_si },
  {"info", "Display registers information", cmd_info},
  {"x","Scan the memory",cmd_x_N_EXPR},
  {"p","Evaluate expression",cmd_print_expr},
  {"watch","Set a watchpoint",cmd_watchpoint},
  {"d","Delete a watchpoint",cmd_delete_watchpoint},
  {"ptest","Test the print command",cmd_ptest},
};

#define NR_CMD ARRLEN(cmd_table)
static int cmd_help(char *args) {
  /* extract the first argument */
  char *arg = strtok(NULL, " ");
  int i;

  if (arg == NULL) {
    /* no argument given */
    for (i = 0; i < NR_CMD; i ++) {
      printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
    }
  }
  else {
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(arg, cmd_table[i].name) == 0) {
        printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
        return 0;
      }
    }
    printf("Unknown command '%s'\n", arg);
  }
  return 0;
}

void sdb_set_batch_mode() {
  is_batch_mode = true;
}

void sdb_mainloop() {
  if (is_batch_mode) {
    cmd_c(NULL);
    return;
  }

  for (char *str; (str = rl_gets()) != NULL; ) {
    char *str_end = str + strlen(str);

    /* extract the first token as the command */
    char *cmd = strtok(str, " ");
    if (cmd == NULL) { continue; }

    /* treat the remaining string as the arguments,
     * which may need further parsing
     */
    char *args = cmd + strlen(cmd) + 1;
    if (args >= str_end) {
      args = NULL;
    }

#ifdef CONFIG_DEVICE
    extern void sdl_clear_event_queue();
    sdl_clear_event_queue();
#endif

    int i;
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(cmd, cmd_table[i].name) == 0) {
        if (cmd_table[i].handler(args) < 0) { return; }
        break;
      }
    }

    if (i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
  }
}

void init_sdb() {
  /* Compile the regular expressions. */
  init_regex();

  /* Initialize the watchpoint pool. */
  init_wp_pool();
}
