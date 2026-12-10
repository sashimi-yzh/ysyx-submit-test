#include "expr.h"

#include <stdio.h>
#include <string.h>

#include <utils/host.h>

enum {
  TK_END = 256, TK_NUMBER, TK_REGISTER, TK_NAME, TK_INVALID,
  TK_OR, TK_AND, TK_EQ, TK_NE, TK_LE, TK_GE, TK_SHL, TK_SHR,
};

// 两个字符的放前面，这样读到 <= 时不会先把它拆成 <。
static const struct {
  const char *text;
  int kind;
  int precedence;
} operators[] = {
    {"||", TK_OR, 1}, {"&&", TK_AND, 2},
    {"==", TK_EQ, 6}, {"!=", TK_NE, 6},
    {"<=", TK_LE, 7}, {">=", TK_GE, 7},
    {"<<", TK_SHL, 8}, {">>", TK_SHR, 8},
    {"|", '|', 3}, {"^", '^', 4}, {"&", '&', 5},
    {"<", '<', 7}, {">", '>', 7},
    {"+", '+', 9}, {"-", '-', 9},
    {"*", '*', 10}, {"/", '/', 10}, {"%", '%', 10},
};

typedef struct {
  // 保留原文里的起止位置，报错时就能指出是哪几个字符。
  const char *begin;
  const char *end;
  int kind;
  int precedence;
  uint32_t number;
} Token;

typedef struct {
  const char *source;
  const LoadedModel *dut;
  ExprResult *result;
  Token token;
} Parser;

static Token next_token(const char *text) {
  while (isspace((unsigned char)*text)) ++text;
  unsigned char ch = (unsigned char)*text;
  Token token = {.begin = text, .end = text, .kind = TK_END};
  if (ch == '\0') return token;

  token.end = text + 1;
  if (isdigit(ch)) {
    // 只有 0x 开头才按十六进制读，010 也是十进制的 10。
    bool hex = ch == '0' && (text[1] == 'x' || text[1] == 'X');
    const char *digits = hex ? text + 2 : text;
    char *end;
    errno = 0;
    uint64_t number = strtoull(text, &end, hex ? 16 : 10);
    token.end = end > digits ? end : digits;
    token.kind = TK_INVALID;
    if (end > digits && errno != ERANGE && number <= UINT32_MAX) {
      token.number = (uint32_t)number;
      token.kind = TK_NUMBER;
    }
  } else if (ch == '$') {
    token.kind = TK_REGISTER;
    while (isalnum((unsigned char)*token.end)) ++token.end;
  } else if (isalpha(ch) || ch == '_') {
    token.kind = TK_NAME;
    while (isalnum((unsigned char)*token.end) || *token.end == '_') ++token.end;
  } else {
    for (size_t i = 0; i < sizeof(operators) / sizeof(operators[0]); ++i) {
      size_t len = strlen(operators[i].text);
      if (strncmp(text, operators[i].text, len) == 0) {
        token.kind = operators[i].kind;
        token.precedence = operators[i].precedence;
        token.end = text + len;
        return token;
      }
    }
    token.kind = strchr("(),=!~", ch) ? ch : TK_INVALID;
  }
  return token;
}

static void advance(Parser *parser) {
  parser->token = next_token(parser->token.end);
}

static bool syntax_error(Parser *parser, Token token, const char *message) {
  snprintf(parser->result->error, sizeof(parser->result->error),
           "%s at column %zu", message, (size_t)(token.begin - parser->source) + 1);
  return false;
}

static bool token_error(Parser *parser, Token token, const char *message) {
  snprintf(parser->result->error, sizeof(parser->result->error),
           "%s '%.*s' at column %zu", message, (int)(token.end - token.begin),
           token.begin, (size_t)(token.begin - parser->source) + 1);
  return false;
}

static bool eval_error(Parser *parser, const char *message) {
  snprintf(parser->result->error, sizeof(parser->result->error), "%s", message);
  return false;
}

static bool read_error(Parser *parser, const char *operation, int rc) {
  snprintf(parser->result->error, sizeof(parser->result->error),
           "%s failed: rc=%d", operation, rc);
  return false;
}

static bool token_is(Token token, const char *name) {
  size_t len = (size_t)(token.end - token.begin);
  return strlen(name) == len && strncmp(token.begin, name, len) == 0;
}

static bool eval_register(Parser *parser, Token token, bool evaluate, uint32_t *out) {
  rv_sim_reg_kind_t kind = RV_SIM_REG_PC;
  uint64_t index = 0;
  if (!token_is(token, "$pc")) {
    if (token.end - token.begin < 3 || token.begin[1] != 'x') {
      return token_error(parser, token, "unknown register");
    }
    const char *digits = token.begin + 2;
    char *end;
    if (!isdigit((unsigned char)*digits) ||
        !parse_u64(digits, 10, &end, &index) || end != token.end) {
      return token_error(parser, token, "invalid register");
    }
    if (index >= 32) {
      snprintf(parser->result->error, sizeof(parser->result->error),
               "register '%.*s' is unavailable for this platform at column %zu",
               (int)(token.end - token.begin), token.begin,
               (size_t)(token.begin - parser->source) + 1);
      return false;
    }
    kind = RV_SIM_REG_GPR;
  }

  // 短路时也记下这里用到了寄存器，只跳过这次读取。
  parser->result->has_dynamic_dependency = true;
  if (!evaluate) return true;

  uint64_t value;
  int rc = model_read_register(parser->dut, kind, (uint32_t)index, &value);
  if (rc != 0) return read_error(parser, "register read", rc);
  *out = (uint32_t)value;
  return true;
}

static bool eval_memory(Parser *parser, uint32_t address, size_t size,
                        bool evaluate, uint32_t *out) {
  parser->result->has_dynamic_dependency = true;
  if (!evaluate) return true;

  uint8_t bytes[4];
  int rc = model_read_memory(parser->dut, address, bytes, size);
  if (rc == ENOSYS) return eval_error(parser, "model does not support memory reads");
  if (rc != 0) return read_error(parser, "memory read", rc);
  *out = read_le(bytes, size);
  return true;
}

static bool parse_binary(Parser *parser, int minimum, bool evaluate, uint32_t *out);

static bool parse_group(Parser *parser, bool evaluate, uint32_t *out) {
  advance(parser);
  if (!parse_binary(parser, 1, evaluate, out)) return false;
  if (parser->token.kind != ')') {
    return syntax_error(parser, parser->token, "expected ')'");
  }
  advance(parser);
  return true;
}

static bool parse_prefix(Parser *parser, bool evaluate, uint32_t *out) {
  Token token = parser->token;
  if (token.kind == '(') return parse_group(parser, evaluate, out);

  advance(parser);
  uint32_t value = 0;
  switch (token.kind) {
    case TK_NUMBER: *out = token.number; return true;
    case TK_REGISTER: return eval_register(parser, token, evaluate, out);
    case TK_NAME: {
      size_t size;
      if (token_is(token, "mem8")) size = 1;
      else if (token_is(token, "mem16")) size = 2;
      else if (token_is(token, "mem32")) size = 4;
      else return token_error(parser, token, "unknown function");
      if (parser->token.kind != '(') {
        return syntax_error(parser, parser->token, "expected '(' after memory function");
      }
      if (!parse_group(parser, evaluate, &value)) return false;
      return eval_memory(parser, value, size, evaluate, out);
    }
    case '+': case '-': case '!': case '~': case '*':
      if (!parse_prefix(parser, evaluate, &value)) return false;
      // 写在操作数前的 * 表示读一个 32 位的字，夹在两个数中间才是乘法。
      if (token.kind == '*') return eval_memory(parser, value, 4, evaluate, out);
      if (evaluate) {
        switch (token.kind) {
          case '+': *out = value; break;
          case '-': *out = 0u - value; break;
          case '!': *out = !value; break;
          case '~': *out = ~value; break;
        }
      }
      return true;
    case TK_INVALID: return token_error(parser, token, "invalid token");
    default: return syntax_error(parser, token, "expected an operand");
  }
}

// 用 32 位无符号数算，右移补零，加减乘自然保留低 32 位。
static bool eval_binary(Parser *parser, int op, uint32_t lhs, uint32_t rhs,
                        uint32_t *out) {
  switch (op) {
    case '*': *out = lhs * rhs; break;
    case '/':
      if (!rhs) return eval_error(parser, "division by zero");
      *out = lhs / rhs;
      break;
    case '%':
      if (!rhs) return eval_error(parser, "modulo by zero");
      *out = lhs % rhs;
      break;
    case '+': *out = lhs + rhs; break;
    case '-': *out = lhs - rhs; break;
    case TK_SHL: case TK_SHR:
      if (rhs >= 32) return eval_error(parser, "shift count must be less than 32");
      *out = op == TK_SHL ? lhs << rhs : lhs >> rhs;
      break;
    case '<': *out = lhs < rhs; break;
    case TK_LE: *out = lhs <= rhs; break;
    case '>': *out = lhs > rhs; break;
    case TK_GE: *out = lhs >= rhs; break;
    case TK_EQ: *out = lhs == rhs; break;
    case TK_NE: *out = lhs != rhs; break;
    case '&': *out = lhs & rhs; break;
    case '^': *out = lhs ^ rhs; break;
    case '|': *out = lhs | rhs; break;
    case TK_AND: *out = lhs && rhs; break;
    case TK_OR: *out = lhs || rhs; break;
  }
  return true;
}

static bool parse_binary(Parser *parser, int minimum, bool evaluate, uint32_t *out) {
  if (!parse_prefix(parser, evaluate, out)) return false;
  while (parser->token.precedence >= minimum) {
    Token op = parser->token;
    advance(parser);

    // && 和 || 短路时，右边照样检查语法，但跳过求值。
    // 右边只处理优先级更高的运算。同级的留在外层，从左往右算。
    bool use_rhs = evaluate && !(op.kind == TK_AND && *out == 0) &&
                   !(op.kind == TK_OR && *out != 0);
    uint32_t rhs = 0;
    if (!parse_binary(parser, op.precedence + 1, use_rhs, &rhs)) return false;
    if (evaluate && !eval_binary(parser, op.kind, *out, rhs, out)) return false;
  }
  return true;
}

bool expr_eval(const char *source, const LoadedModel *dut, ExprResult *result) {
  *result = (ExprResult){0};
  Parser parser = {.source = source, .dut = dut, .result = result,
                   .token = next_token(source)};
  if (parser.token.kind == TK_END) return eval_error(&parser, "expression is empty");
  if (!parse_binary(&parser, 1, true, &result->value)) return false;
  // 比如 1 2 只能算出前面的 1，后面还有内容就得报错。
  if (parser.token.kind != TK_END) {
    return token_error(&parser, parser.token, "unexpected token");
  }
  return true;
}
