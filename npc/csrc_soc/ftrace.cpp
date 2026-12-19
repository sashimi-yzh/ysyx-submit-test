#include "soc.h"

#include <elf.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#define CPU_FTRACE(name) \
  (top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__##name)

struct FtraceSymbol {
    char name[64];
    uint32_t addr;
    uint32_t size;
};

static std::vector<FtraceSymbol> ftrace_symbols;

#define MAX_STACK_DEPTH 1024
static char ftrace_stack[MAX_STACK_DEPTH][64];
static int ftrace_depth = 0;

static const char *find_func_name(uint32_t addr) {
    for (const auto &sym : ftrace_symbols) {
        if (sym.size != 0 &&
            addr >= sym.addr && addr < sym.addr + sym.size) {
            return sym.name;
        }
    }
    for (const auto &sym : ftrace_symbols) {
        if (addr == sym.addr) {
            return sym.name;
        }
    }
    return "???";
}

void soc_init_ftrace(const char *elf_file) {
    if (elf_file == NULL) {
        return;
    }

    FILE *fp = fopen(elf_file, "rb");
    if (fp == NULL) {
        printf("[ftrace] Cannot open %s\n", elf_file);
        return;
    }

    Elf32_Ehdr ehdr;
    if (fread(&ehdr, sizeof(ehdr), 1, fp) != 1 ||
        memcmp(ehdr.e_ident, ELFMAG, SELFMAG) != 0 ||
        ehdr.e_ident[EI_CLASS] != ELFCLASS32) {
        printf("[ftrace] Invalid ELF32 file: %s\n", elf_file);
        fclose(fp);
        return;
    }

    std::vector<Elf32_Shdr> shdrs(ehdr.e_shnum);
    fseek(fp, ehdr.e_shoff, SEEK_SET);
    if (fread(shdrs.data(), sizeof(Elf32_Shdr), ehdr.e_shnum, fp) !=
        ehdr.e_shnum) {
        printf("[ftrace] Cannot read section headers: %s\n", elf_file);
        fclose(fp);
        return;
    }

    for (const auto &symtab_shdr : shdrs) {
        if (symtab_shdr.sh_type != SHT_SYMTAB ||
            symtab_shdr.sh_link >= shdrs.size()) {
            continue;
        }

        const Elf32_Shdr &strtab_shdr = shdrs[symtab_shdr.sh_link];
        std::vector<char> strtab(strtab_shdr.sh_size);
        std::vector<Elf32_Sym> symtab(
            symtab_shdr.sh_size / sizeof(Elf32_Sym));

        fseek(fp, strtab_shdr.sh_offset, SEEK_SET);
        if (fread(strtab.data(), 1, strtab.size(), fp) != strtab.size()) {
            break;
        }
        fseek(fp, symtab_shdr.sh_offset, SEEK_SET);
        if (fread(symtab.data(), sizeof(Elf32_Sym),
                  symtab.size(), fp) != symtab.size()) {
            break;
        }

        for (const auto &sym : symtab) {
            if (sym.st_name == 0 || sym.st_value == 0 ||
                sym.st_shndx == SHN_UNDEF || sym.st_shndx >= shdrs.size()) {
                continue;
            }

            unsigned type = ELF32_ST_TYPE(sym.st_info);
            bool in_text =
                (shdrs[sym.st_shndx].sh_flags & SHF_EXECINSTR) != 0;
            if (type != STT_FUNC && !(type == STT_NOTYPE && in_text)) {
                continue;
            }

            const char *name = strtab.data() + sym.st_name;
            if (name >= strtab.data() + strtab.size()) {
                continue;
            }

            FtraceSymbol entry = {};
            strncpy(entry.name, name, sizeof(entry.name) - 1);
            entry.addr = sym.st_value;
            entry.size = sym.st_size;
            ftrace_symbols.push_back(entry);
        }
        break;
    }

    fclose(fp);
}

static void trace_call(uint32_t pc, uint32_t target, bool is_call) {
    const char *tag = "\033[1;36m[ftrace]\033[0m";

    if (is_call) {
        const char *name = find_func_name(target);
        printf("%s 0x%08x: %*scall [%s@0x%08x]\n",
               tag, pc, ftrace_depth * 2, "", name, target);
        if (ftrace_depth < MAX_STACK_DEPTH) {
            strncpy(ftrace_stack[ftrace_depth], name,
                    sizeof(ftrace_stack[ftrace_depth]) - 1);
            ftrace_stack[ftrace_depth][sizeof(ftrace_stack[ftrace_depth]) - 1] =
                '\0';
        }
        ftrace_depth++;
    } else {
        if (ftrace_depth > 0) {
            ftrace_depth--;
            const char *name = ftrace_depth < MAX_STACK_DEPTH
                             ? ftrace_stack[ftrace_depth]
                             : "???";
            printf("%s 0x%08x: %*sret  [%s]\n",
                   tag, pc, ftrace_depth * 2, "", name);
        }
    }
}

void soc_ftrace(VysyxSoCFull *top) {
    if (!CPU_FTRACE(inst_valid)) {
        return;
    }

    uint32_t inst = CPU_FTRACE(inst);
    uint32_t pc = CPU_FTRACE(pc);
    uint32_t next_pc = CPU_FTRACE(next_pc);
    uint32_t opcode = inst & 0x7f;
    uint32_t rd = (inst >> 7) & 0x1f;
    uint32_t rs1 = (inst >> 15) & 0x1f;

    bool is_jal = opcode == 0x6f;
    bool is_jalr = opcode == 0x67;
    bool is_call = (is_jal || is_jalr) && (rd == 1 || rd == 5);
    bool is_ret = is_jalr && rd == 0 && (rs1 == 1 || rs1 == 5);

    if (is_call) {
        trace_call(pc, next_pc, true);
    } else if (is_ret) {
        trace_call(pc, next_pc, false);
    }
}
