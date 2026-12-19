#include <elf.h>
#include <common.h>
#include <errno.h>
#include <string.h>
#ifdef CONFIG_FTRACE
typedef struct {
  char name[64];
  vaddr_t addr;
  size_t size;
} FtraceSymbol;

#define MAX_STACK_DEPTH 1024
static const char* shadow_stack[MAX_STACK_DEPTH];
static int stack_depth = 0;

FtraceSymbol *funcs = NULL;
int func_cnt = 0;

void init_ftrace(const char *elf_file) {
  if (elf_file == NULL) return;

  FILE *fp = fopen(elf_file, "rb");
  if (!fp) Assert(fp, "Can not open '%s'.", elf_file);

  Elf32_Ehdr ehdr;
  if (fread(&ehdr, sizeof(Elf32_Ehdr), 1, fp) != 1) Assert(0, "Fail to read ELF header");
  if (memcmp(ehdr.e_ident, ELFMAG, SELFMAG) != 0) Assert(0, "Not a valid ELF file");

  Elf32_Shdr *shdr = malloc(sizeof(Elf32_Shdr) * ehdr.e_shnum);
  fseek(fp, ehdr.e_shoff, SEEK_SET);
  if (fread(shdr, sizeof(Elf32_Shdr), ehdr.e_shnum, fp) != ehdr.e_shnum) Assert(0, "Fail to read Section Headers");

  char *strtab = NULL;
  Elf32_Sym *symtab = NULL;
  int nr_sym = 0;

  for (int i = 0; i < ehdr.e_shnum; i++) {
    if (shdr[i].sh_type == SHT_SYMTAB) {
      nr_sym = shdr[i].sh_size / sizeof(Elf32_Sym);
      symtab = malloc(shdr[i].sh_size);
      fseek(fp, shdr[i].sh_offset, SEEK_SET);
      int ret = fread(symtab, shdr[i].sh_size, 1, fp);
      Assert(ret == 1, "Fail to read symtab");

      int strtab_idx = shdr[i].sh_link;
      strtab = malloc(shdr[strtab_idx].sh_size);
      fseek(fp, shdr[strtab_idx].sh_offset, SEEK_SET);
      ret = fread(strtab, shdr[strtab_idx].sh_size, 1, fp);
      Assert(ret == 1, "Fail to read strtab");
      break; 
    }
  }

  funcs = malloc(sizeof(FtraceSymbol) * nr_sym); 
  for (int i = 0; i < nr_sym; i++) {
    if (ELF32_ST_TYPE(symtab[i].st_info) == STT_FUNC) {
      const char *name = strtab + symtab[i].st_name;
      strncpy(funcs[func_cnt].name, name, 63);
      funcs[func_cnt].name[63] = '\0';
      funcs[func_cnt].addr = symtab[i].st_value;
      funcs[func_cnt].size = symtab[i].st_size;
      func_cnt++;
    }
  }

  free(shdr);
  free(symtab);
  free(strtab); 
  fclose(fp);
}

const char* find_func_name(vaddr_t addr) {
  for (int i = 0; i < func_cnt; i++) {
    if (addr >= funcs[i].addr && addr < funcs[i].addr + funcs[i].size) {
      return funcs[i].name;
    }
  }
  return "???";
}


void ftrace_call(vaddr_t pc, vaddr_t target) {
  const char *name = find_func_name(target);
  
  printf("0x%08x: %*scall [%s@0x%08x]\n", (unsigned int)pc, stack_depth * 2, "", name, (unsigned int)target);
  
  if (stack_depth < MAX_STACK_DEPTH) {
    shadow_stack[stack_depth] = name;
  }
  stack_depth++;
}

void ftrace_ret(vaddr_t pc) {
  if (stack_depth > 0) {
    stack_depth--;
    const char *name = "???";
    
    if (stack_depth < MAX_STACK_DEPTH) {
      name = shadow_stack[stack_depth];
    }
    
    printf("0x%08x: %*sret  [%s]\n", (unsigned int)pc, stack_depth * 2, "", name);
  }
}
#endif