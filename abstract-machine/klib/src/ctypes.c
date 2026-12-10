// 这些函数实现 ASCII 语义；调用方传入 EOF 或 unsigned char 可提升后的值。
int isspace(int c) {
  switch (c) {
    case ' ': case '\f': case '\n': case '\r': case '\t': case '\v':
      return 1;
  }
  return 0;
}

int isprint(int c) {
  return (c >= 0x20 && c < 0x7f);
}

int isdigit(int c) {
  return (c >= '0' && c <= '9');
}

int isxdigit(int c) {
  return isdigit(c) || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

int islower(int c) {
  return (c >= 'a' && c <= 'z');
}

int isupper(int c) {
  return (c >= 'A' && c <= 'Z');
}

int isalpha(int c) {
  return islower(c) || isupper(c);
}

int isalnum(int c) {
  return isalpha(c) || isdigit(c);
}

int ispunct(int c) {
  return isprint(c) && !isspace(c) && !isalnum(c);
}

int iscntrl(int c) {
  return (c >= 0 && c < 0x20) || c == 0x7f;
}

int isgraph(int c) {
  return isprint(c) && !isspace(c);
}

int tolower(int c) {
  return isupper(c) ? c + 'a' - 'A' : c;
}

int toupper(int c) {
  return islower(c) ? c + 'A' - 'a' : c;
}
