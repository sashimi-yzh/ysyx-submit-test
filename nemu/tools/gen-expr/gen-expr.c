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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <assert.h>
#include <string.h>

// this should be enough
static char buf[65536] = {};
static char code_buf[65536 + 128] = {}; // a little larger than `buf`
static char *code_format =
"#include <stdio.h>\n"
"int main() { "
"  unsigned result = %s; "
"  printf(\"%%u\", result); "
"  return 0; "
"}";


static int pos = 0;
#define MAX_DEPTH 3               
#define MAX_NUM 100            
static char ops[] = "+-*/";

static uint32_t choose(uint32_t n) {
  assert(n > 0);
  return rand() % n;
}

static void gen_num() {
  if (pos >= 65500) return;
  int x = sprintf(&buf[pos], "%d", choose(MAX_NUM + 1));  //返回长度
  pos += x;
}

static void gen_space() {
  if (pos >= 65500) return;
  if (choose(2) == 0) {
    buf[pos++] = ' ';
  }
}

static void gen_expr(int depth) {
  if (depth >= MAX_DEPTH) {
    gen_num();
    return;
  }


  int rule = choose(4);
  if (rule >= 3) rule = 2;

  switch (rule) {
    case 0:
      gen_num();
      break;

    case 1: 
      if (pos >= 65500) break;
      buf[pos++] = '(';
      gen_space();
      gen_expr(depth + 1);
      gen_space();
      buf[pos++] = ')';
      break;

    default: 
      gen_expr(depth + 1);
      gen_space();
      char op = ops[choose(4)];
      buf[pos++] = op;
      gen_space();
      gen_expr(depth + 1);
      break;
  }
}

static void gen_rand_expr() {
  pos = 0;
  gen_expr(0);
  if (pos >= 65535) pos = 65535;
  buf[pos] = '\0';
}

int main(int argc, char *argv[]) {

  int seed = time(0);  //整数
  srand(seed);  //初始化

  int loop = 1;
  if (argc > 1) {
    sscanf(argv[1], "%d", &loop);
  }

  int i;
  for (i = 0; i < loop; i ++) {
    gen_rand_expr();

    sprintf(code_buf, code_format, buf);

    FILE *fp = fopen("/tmp/.code.c", "w");
    assert(fp != NULL);
    fputs(code_buf, fp);
    fclose(fp);

    int ret = system("gcc -Wall -Werror /tmp/.code.c -o /tmp/.expr ");  //返回值退出状态
    if (ret != 0) continue;

    fp = popen("/tmp/.expr", "r");  //执行并从管道获取结果
    assert(fp != NULL);
    
    unsigned result;
    ret = fscanf(fp, "%u", &result);
    pclose(fp);

    if (ret == 1) {
      printf("%u %s\n", result, buf);
    }
  }
  return 0;
}
