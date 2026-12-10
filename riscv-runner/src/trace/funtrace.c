#include "trace_internal.h"

#include <elf.h>
#include <err.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#include <utils/log.h>

static const char filename[] = "runner-funtrace.log";

struct FunTrace {
  FILE *file;
  Elf32_Sym *symbols;
  size_t count;
  char *strings;
  size_t depth;
};

static void read_elf(FILE *elf, long offset, void *buffer, size_t size) {
  if (fseek(elf, offset, SEEK_SET) != 0 || fread(buffer, 1, size, elf) != size)
    errx(EXIT_FAILURE, "cannot read funtrace ELF at offset %#lx", (unsigned long)offset);
}

FunTrace *funtrace_open(const char *dir, const char *elf_path) {
  FILE *elf = fopen(elf_path, "rb");
  if (!elf) err(EXIT_FAILURE, "open funtrace ELF %s", elf_path);

  Elf32_Ehdr header;
  read_elf(elf, 0, &header, sizeof(header));
  if (memcmp(header.e_ident, ELFMAG, SELFMAG) != 0 ||
      header.e_ident[EI_CLASS] != ELFCLASS32 || header.e_ident[EI_DATA] != ELFDATA2LSB ||
      header.e_machine != EM_RISCV || header.e_shentsize != sizeof(Elf32_Shdr))
    errx(EXIT_FAILURE, "%s: expected a RISC-V ELF32 file", elf_path);

  Elf32_Shdr symtab = {0};
  for (size_t i = 0; i < header.e_shnum; ++i) {
    read_elf(elf, header.e_shoff + i * sizeof(symtab), &symtab, sizeof(symtab));
    if (symtab.sh_type == SHT_SYMTAB) break;
  }
  if (symtab.sh_type != SHT_SYMTAB || symtab.sh_entsize != sizeof(Elf32_Sym))
    errx(EXIT_FAILURE, "%s: missing ELF32 symbol table", elf_path);

  // sh_link 指向符号表关联的字符串表，st_name 是其中的字节偏移。
  Elf32_Shdr strtab;
  read_elf(elf, header.e_shoff + symtab.sh_link * sizeof(strtab), &strtab, sizeof(strtab));
  FunTrace *trace = calloc(1, sizeof(*trace));
  if (!trace) err(EXIT_FAILURE, "allocate funtrace");
  trace->symbols = malloc(symtab.sh_size);
  trace->strings = malloc(strtab.sh_size);
  if (!trace->symbols || !trace->strings) err(EXIT_FAILURE, "allocate funtrace symbols");
  read_elf(elf, symtab.sh_offset, trace->symbols, symtab.sh_size);
  read_elf(elf, strtab.sh_offset, trace->strings, strtab.sh_size);
  fclose(elf);

  // 初始化时把已定义的函数符号收拢到数组前部，后续按地址查找。
  for (size_t i = 0; i < symtab.sh_size / sizeof(Elf32_Sym); ++i) {
    Elf32_Sym symbol = trace->symbols[i];
    if (ELF32_ST_TYPE(symbol.st_info) == STT_FUNC && symbol.st_shndx != SHN_UNDEF &&
        symbol.st_name < strtab.sh_size)
      trace->symbols[trace->count++] = symbol;
  }
  trace->file = open_log_file(dir, filename, "w");
  return trace;
}

static const Elf32_Sym *find_function(const FunTrace *trace, uint32_t pc) {
  for (size_t i = 0; i < trace->count; ++i) {
    const Elf32_Sym *symbol = &trace->symbols[i];
    if (pc == symbol->st_value ||
        (pc > symbol->st_value && pc - symbol->st_value < symbol->st_size))
      return symbol;
  }
  return NULL;
}

static bool is_link_register(uint32_t reg) {
  // RISC-V 用 x1 保存返回地址，x5 可作备用链接寄存器。
  return reg == 1 || reg == 5;
}

void funtrace_record(FunTrace *trace, const rv_sim_retire_trace_t *retire) {
  uint32_t instr = retire->instr;
  uint32_t opcode = instr & 0x7fu;
  bool jalr = opcode == 0x67u && ((instr >> 12) & 7u) == 0;
  // 发生异常时，下一 PC 指向异常入口，跳过这条指令的函数跟踪。
  if (retire->trap_taken || (opcode != 0x6fu && !jalr)) return;

  uint32_t rd = (instr >> 7) & 31u;
  uint32_t rs1 = (instr >> 15) & 31u;
  uint32_t next_pc = retire_next_pc(retire);
  const Elf32_Sym *symbol;
  const char *event;
  bool call = is_link_register(rd);
  if (call) {
    event = "call";
    symbol = find_function(trace, next_pc);
  } else if (jalr && rd == 0 && is_link_register(rs1) && (instr >> 20) == 0) {
    event = "ret";
    symbol = find_function(trace, retire->pc);
    if (trace->depth > 0) --trace->depth;
  } else if (rd == 0) {
    // 无链接跳转到另一个函数的入口时记为尾调用，调用深度保持原值。
    symbol = find_function(trace, next_pc);
    if (!symbol || next_pc != symbol->st_value) return;
    const Elf32_Sym *caller = find_function(trace, retire->pc);
    if (!caller || caller->st_value == symbol->st_value) return;
    event = "tail";
  } else {
    return;
  }

  const char *name = symbol ? trace->strings + symbol->st_name : "???";
  fprintf(trace->file, "instid=%" PRIu64 " pc=0x%08" PRIx32
                       " depth=%zu %s [%s] -> 0x%08" PRIx32 "\n",
          retire->instid, retire->pc, trace->depth, event, name, next_pc);
  if (call) ++trace->depth;
}

bool funtrace_close(FunTrace *trace) {
  bool ok = close_log_file(trace->file, filename);
  free(trace->strings);
  free(trace->symbols);
  free(trace);
  return ok;
}
