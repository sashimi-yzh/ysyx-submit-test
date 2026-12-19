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

#include "sdb.h"
#include <cpu/cpu.h>

#define NR_WP 32
#define EXPR_LEN 128

static WP wp_pool[NR_WP] = {};
static WP *head = NULL, *free_ = NULL;
static int wp_count = 0;   //生成唯一序号

void init_wp_pool() {
  int i;
  for (i = 0; i < NR_WP; i++) {
    wp_pool[i].NO = 0;  // 0表示未使用
    wp_pool[i].next = (i == NR_WP - 1) ? NULL : &wp_pool[i + 1];
    memset(wp_pool[i].expr, 0, EXPR_LEN);
    wp_pool[i].old_val = 0;
  }

  head = NULL;
  free_ = wp_pool;
  wp_count = 1;
}

/* TODO: Implement the functionality of watchpoint */

//从空闲链表获取一个监视点节点
WP* new_wp() {
  if (free_ == NULL) {
    printf("错误：没有可用的监视点节点\n");
    return 0;
  }

  WP *wp = free_;
  free_ = free_->next;

  wp->NO = wp_count++;
  wp->next = NULL;

  return wp;
}

void free_wp(WP *wp) {
  if (wp == NULL) return;

  if (head == wp) {
    head = head->next;
  } else {
    // 查找前驱节点，断开链接
    WP *prev = head;
    while (prev != NULL && prev->next != wp) {
      prev = prev->next;
    }
    if (prev != NULL) {
      prev->next = wp->next;  // 跳过当前节点
    }
  }

  wp->next = free_;
  free_ = wp;

  wp->NO = 0;
  memset(wp->expr, 0, EXPR_LEN);
  wp->old_val = 0;
}

WP* find_wp_by_no(int no) {
  WP *wp = head;
  while (wp != NULL) {
    if (wp->NO == no) {
      return wp;
    }
    wp = wp->next;
  }
  return NULL;
}

WP* get_head() {
  return head;
}

void set_head(WP *new_head) {
  head = new_head;
}

void check_watchpoints() {
  WP *wp = get_head();
  bool hit = false;
  
  while (wp != NULL) {
    bool success;
    uint32_t new_val = expr(wp->expr, &success);
    
    if (success && new_val != wp->old_val) {
      printf("Watchpoint %d: %s\n", wp->NO, wp->expr);
      printf("Old value = 0x%08x\n", wp->old_val);
      printf("New value = 0x%08x\n", new_val);
      
      wp->old_val = new_val;
      
      nemu_state.state = NEMU_STOP;
      hit = true;
    }
    wp = wp->next;
  }
  if (hit) {
    printf("Program stopped at watchpoint\n");
  }
}