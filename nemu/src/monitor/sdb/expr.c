#include <isa.h>
#include <memory/vaddr.h>
#include <regex.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

enum {
  TK_NOTYPE = 256,  // 无类型（用于不需要处理的符号,如空格)
  TK_EQ,            // 等于（==)
  TK_NUM,           // 十进制整数
  TK_HEX,           // 十六进制数（0x开头）
  TK_REG,           // 寄存器（$开头）
  TK_NEQ,           // 不等于（!=）
  TK_AND,           // 逻辑与（&&）
  TK_DEREF,         // 指针解引用（*）
};

static struct rule {
  const char *regex;    // 正则表达式
  int token_type;       // 匹配到的令牌类型
} rules[] = {
  {" +", TK_NOTYPE},    // 空格（匹配一个或多个空格)
  {"\\(", '('},         // 左括号
  {"\\)", ')'},         // 右括号
  {"0x[0-9a-fA-F]+", TK_HEX}, // 十六进制数规则
  {"[0-9]+", TK_NUM},   // 十进制整数
  {"\\$[a-z0-9]+", TK_REG},   // 寄存器
  {"==", TK_EQ},        // 等于运算符
  {"!=", TK_NEQ},       // 不等于运算符
  {"&&", TK_AND},       // 逻辑与运算符
  {"\\*", '*'},         // 乘号/指针解引用
  {"/", '/'},           // 除号
  {"\\+", '+'},         // 加号
  {"-", '-'},           // 减号
};

#define NR_REGEX (sizeof(rules) / sizeof(rules[0]))

static regex_t re[NR_REGEX] = {};  // 存储编译后的正则表达式

void init_regex() {
  int i;
  char error_msg[128];
  int ret;

  for (i = 0; i < NR_REGEX; i ++) {
    ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
    if (ret != 0) {
      regerror(ret, &re[i], error_msg, 128);  //可读化错误信息
      panic("正则表达式编译失败: %s\n%s", error_msg, rules[i].regex);
    }
  }
}

typedef struct token {
  int type;
  char str[128];
} Token;

static Token tokens[10240] __attribute__((used)) = {};  //防止被优化
static int nr_token __attribute__((used))  = 0;

static bool make_token(char *e) {
  int position = 0;
  int i;
  regmatch_t pmatch;

  nr_token = 0;

  while (e[position] != '\0') {
    for (i = 0; i < NR_REGEX; i ++) {
      if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
        char *substr_start = e + position;
        int substr_len = pmatch.rm_eo;

        position += substr_len;

        switch (rules[i].token_type) {
          case TK_NOTYPE:
            break;
          default:
            if (nr_token >= 10240) {
              printf("令牌数量超过上限\n");
              return false;
            }
            if (substr_len > 127) {
              printf("字符串长度超过上限\n");
              return false;
            }
            tokens[nr_token].type = rules[i].token_type;
            strncpy(tokens[nr_token].str, substr_start, substr_len);
            tokens[nr_token].str[substr_len] = '\0';
            nr_token++;
            break;
        }
        break;
      }
    }
    if (i == NR_REGEX) {
      printf("在位置 %d 处没有匹配的规则\n%s\n%.*s^\n", position, e, position, "");
      return false;
    }
  }
  return true;
}

static uint32_t eval(int p, int q, bool *success);

static bool check_parentheses(int p, int q, bool *success) {
  if (p > q) {
    *success = false;
    return false;
  }

  if (tokens[p].type != '(' || tokens[q].type != ')') {
    return false;
  }

  int cnt = 0;
  for (int i = p; i <= q; i++) {
    if (tokens[i].type == '(') {
      cnt++;
    } else if (tokens[i].type == ')') {
      cnt--;
    }

    if (cnt < 0) {
      printf("括号不匹配: 在位置 %d 处右括号多余\n", i);
      *success = false;
      return false;
    }

    // p的匹配位置不是q
    if (cnt == 0 && i < q) {
      return false;
    }
  }

  if (cnt != 0) {
    printf("括号不匹配: 左右括号数量不相等\n");
    *success = false;
    return false;
  }

  return true;
}
static int get_priority(int op_type) {
  switch (op_type) {
    case TK_AND: return 1;
    case TK_EQ: case TK_NEQ: return 2;
    case '+': case '-': return 3;
    case '*': case '/': return 4;
    case TK_DEREF: return 5;
    default: return -1;
  }
}

static uint32_t eval(int p, int q, bool *success) {
  *success = true;

  if (p > q) {
    printf("错误:无效的表达式区间(p = %d > q = %d)\n", p, q);
    *success = false;
    return 0;
  }

  if (p == q) {
    switch (tokens[p].type) {
      case TK_NUM: {
        char *endptr;
        uint32_t val = strtoul(tokens[p].str, &endptr, 10);  //endptr指向结束位置
        if (*endptr != '\0') {     
          printf("错误:数字转换失败（%s 包含非数字字符)\n", tokens[p].str);
          *success = false;
          return 0;
        }
        return val;
      }
      case TK_HEX: {
        char *endptr;
        uint32_t val = strtoul(tokens[p].str, &endptr, 16);
        if (*endptr != '\0') {
          printf("错误:十六进制转换失败（%s 包含非法字符)\n", tokens[p].str);
          *success = false;
          return 0;
        }
        return val;
      }
      case TK_REG: {
        bool reg_success;
        uint32_t val = isa_reg_str2val(tokens[p].str + 1, &reg_success);
        if (!reg_success) {
          printf("错误:寄存器 %s 不存在\n", tokens[p].str);
          *success = false;
          return 0;
        }
        return val;
      }
      default:
        printf("错误:单个令牌类型非法（%d)\n", tokens[p].type);
        *success = false;
        return 0;
    }
  }

  if (check_parentheses(p, q, success)) {
    if (!*success) return 0;
    return eval(p + 1, q - 1, success);
  }

  // 区分'*'是乘号还是指针解引用
  for (int i = p; i <= q; i++) {
    if (tokens[i].type == '*') {
      bool is_deref = (i == p) ||(tokens[i-1].type != TK_HEX && tokens[i-1].type != TK_NUM &&tokens[i-1].type != TK_REG && tokens[i-1].type != ')');
      is_deref = is_deref && (i + 1 <= q &&(tokens[i+1].type == TK_HEX || tokens[i+1].type == TK_NUM ||tokens[i+1].type == TK_REG || tokens[i+1].type == '('));
      if (is_deref) {
        tokens[i].type = TK_DEREF;
      }
    }
  }

  //找主运算符
  int main_op = -1;
  int min_priority = 1000;
  int cnt = 0;

  for (int i = p; i <= q; i++) {
    if (tokens[i].type == '(') {
      cnt++;
    } else if (tokens[i].type == ')') {
      cnt--;
    } else if (cnt == 0) {
      int priority = get_priority(tokens[i].type);
      if (priority != -1) {
        if (priority < min_priority) {
          min_priority = priority;
          main_op = i;
        } else if (priority == min_priority) {        //相同优先级取右边以实现左结合性
          main_op = i;
        }
      }
    }
  }

  if (main_op == -1) {
    printf("错误:表达式非法（区间 %d..%d 未找到有效运算符)\n", p, q);
    *success = false;
    return 0;
  }

  //单目运算符：指针解引用
  if (tokens[main_op].type == TK_DEREF) {
    uint32_t addr = eval(main_op + 1, q, success);
    if (!*success) return 0;
    return vaddr_read(addr, 4);
  }

  //双目运算符：计算左右子表达式
  uint32_t left_val = eval(p, main_op - 1, success);
  if (!*success) return 0;
  uint32_t right_val = eval(main_op + 1, q, success);
  if (!*success) return 0;

  switch (tokens[main_op].type) {
    case '+': return left_val + right_val;
    case '-': return left_val - right_val;
    case '*': return left_val * right_val;
    case '/':
      if (right_val == 0) {
        printf("错误:除数为 0\n");
        *success = false;
        return 0;
      }
      return left_val / right_val;
    case TK_EQ: return (left_val == right_val) ? 1 : 0;
    case TK_NEQ: return (left_val != right_val) ? 1 : 0;
    case TK_AND: return ((left_val != 0) && (right_val != 0)) ? 1 : 0;
    default:
      printf("错误:未知运算符（类型 %d)\n", tokens[main_op].type);
      *success = false;
      return 0;
  }
}

uint32_t expr(char *e, bool *success) {
  *success = true;
  if (!make_token(e)) {
    *success = false;
    return 0;
  }

  return eval(0, nr_token - 1, success);
}