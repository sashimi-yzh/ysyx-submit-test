#include <cstdio>
#include "npc.h"
#include <vector>
#include <string>
#include <elf.h>
#include <assert.h>
#include <string.h>
#include <assert.h>
#include <string>

typedef struct {
    char name[64];
    uint32_t addr;
    uint32_t size;
} FtraceSymbol;

#define MAX_STACK_DEPTH 1024
static char shadow_stack[MAX_STACK_DEPTH][64];
static int stack_depth = 0;

static std::vector<FtraceSymbol> funcs;

void init_ftrace(const char *elf_file) {
    if (elf_file == NULL) return;

    FILE *fp = fopen(elf_file, "rb");
    if (!fp) {
        printf("Can not open '%s'.\n", elf_file);
        return;
    }

    Elf32_Ehdr ehdr;
    int ret = fread(&ehdr, sizeof(Elf32_Ehdr), 1, fp);
    assert( ret == 1);
    if (memcmp(ehdr.e_ident, "\177ELF",4) != 0) {
        printf("Not a .ELF file.\n");
        return;
    }

    Elf32_Shdr *shdr = (Elf32_Shdr *)malloc(sizeof(Elf32_Shdr) * ehdr.e_shnum);
    fseek(fp, ehdr.e_shoff, 0);
    assert(fread(shdr, sizeof(Elf32_Shdr), ehdr.e_shnum, fp) == ehdr.e_shnum);

    char *strtab = NULL;
    Elf32_Sym *symtab = NULL;
    int nr_sym = 0;

    // 寻找符号表和字符串表
    for (int i = 0; i < ehdr.e_shnum; i++) {
        if (shdr[i].sh_type == 2) {
            nr_sym = shdr[i].sh_size / sizeof(Elf32_Sym);
            symtab = (Elf32_Sym *)malloc(shdr[i].sh_size);
            fseek(fp, shdr[i].sh_offset, 0);
            assert(fread(symtab, shdr[i].sh_size, 1, fp) == 1);

            int strtab_idx = shdr[i].sh_link;
            strtab = (char *)malloc(shdr[strtab_idx].sh_size);
            fseek(fp, shdr[strtab_idx].sh_offset, 0);
            assert(fread(strtab, shdr[strtab_idx].sh_size, 1, fp) == 1);
            break;
        }
    }

    // 筛选函数符号
    for (int i = 0; i < nr_sym; i++) {
        if (ELF32_ST_TYPE(symtab[i].st_info) == STT_FUNC && symtab[i].st_value != 0) {
            FtraceSymbol s;
            strncpy(s.name, strtab + symtab[i].st_name, 63);
            s.name[63] = '\0';
            s.addr = symtab[i].st_value;
            s.size = symtab[i].st_size;
            funcs.push_back(s);
        }
    }
    free(shdr);free(symtab);free(strtab);fclose(fp);
}

static const char* find_func_name(uint32_t addr) {
    int count = funcs.size();
    for (int i = 0; i < count; i++) {
        if (addr >= funcs[i].addr && addr < (funcs[i].addr + funcs[i].size)) {
            return funcs[i].name; 
        }
    }
    return "???";
}

void check_ftrace(uint32_t pc, uint32_t target, bool is_call, bool is_ret) {
    const char* ftrace_tag = "\033[1;36m[ftrace]\033[0m";
    if (is_call) {
        const char *name_ptr = find_func_name(target);
        printf("%s 0x%08x: %*scall [%s@0x%08x]\n", 
               ftrace_tag, pc, stack_depth * 2, "", name_ptr, target);

        if (stack_depth < MAX_STACK_DEPTH) {
            strncpy(shadow_stack[stack_depth], name_ptr, 63);
            shadow_stack[stack_depth][63] = '\0';
        }
        stack_depth++;
    } 
    else if (is_ret) {
        if (stack_depth > 0) {
            stack_depth--;
            const char* func_name = "???";
            if (stack_depth < MAX_STACK_DEPTH) {
                func_name = shadow_stack[stack_depth];
            }
            printf("%s 0x%08x: %*sret  [%s]\n", 
                   ftrace_tag, pc, stack_depth * 2, "", func_name);
        }
    }
}

void ftrace(Vysyx_25110284* top) {
    if (top->reset || !NPC_OBS(inst_valid)) {
        return;
    }

    uint32_t inst = NPC_OBS(inst);
    uint32_t pc = NPC_OBS(pc);
    uint32_t next_pc = NPC_OBS(next_pc);

    uint32_t opcode = inst & 0x7f;
    uint32_t rd     = (inst >> 7) & 0x1f;
    uint32_t rs1    = (inst >> 15) & 0x1f;

    bool is_jal  = (opcode == 0x6f);
    bool is_jalr = (opcode == 0x67);
    bool is_call = (is_jal || is_jalr) && (rd == 1 || rd == 5);   //5 link reg
    bool is_ret  = is_jalr && (rd == 0) && (rs1 == 1 || rs1 == 5);

    if (is_call) {
        check_ftrace(pc, next_pc, true, false); 
    } else if (is_ret) {
        check_ftrace(pc, next_pc, false, true);
    }
}
