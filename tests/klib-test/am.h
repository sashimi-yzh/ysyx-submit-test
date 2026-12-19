#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// 只提供 klib 所需的接口，具体实现位于 main.c。
typedef struct { void *start, *end; } Area;
extern Area heap;
void putch(char ch);
_Noreturn void halt(int code);
