#include <dlfcn.h>
#include <capstone/capstone.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <stdint.h>
#include <limits.h>

static size_t (*cs_disasm_dl)(csh handle, const uint8_t *code, size_t code_size, uint64_t address, size_t count, cs_insn **insn);
static void (*cs_free_dl)(cs_insn *insn, size_t count);

static csh handle;

void init_disasm() {
  void *dl_handle;
  const char *nemu_home = getenv("NEMU_HOME");
  assert(nemu_home != NULL);
  char libcapstone_path[PATH_MAX];
  int path_len = snprintf(libcapstone_path, sizeof(libcapstone_path),
      "%s/tools/capstone/repo/libcapstone.so.5", nemu_home);
  assert(path_len > 0 && path_len < (int)sizeof(libcapstone_path));
  dl_handle = dlopen(libcapstone_path, RTLD_LAZY);
  assert(dl_handle);

  cs_err (*cs_open_dl)(cs_arch arch, cs_mode mode, csh *handle) = (cs_err (*)(cs_arch, cs_mode, csh *))dlsym(dl_handle, "cs_open");
  assert(cs_open_dl);
  cs_disasm_dl = (size_t (*)(csh, const uint8_t *, size_t, uint64_t, size_t, cs_insn **))dlsym(dl_handle, "cs_disasm");
  cs_free_dl = (void (*)(cs_insn *, size_t))dlsym(dl_handle, "cs_free");

  cs_arch arch = (cs_arch)CS_ARCH_RISCV;
  cs_mode mode = (cs_mode)(CS_MODE_RISCV32 | CS_MODE_RISCVC);

  int ret = cs_open_dl(arch, mode, &handle);
  assert(ret == CS_ERR_OK);
}

void disassemble(char *str, int size, uint64_t pc, uint8_t *code, int nbyte) {
  cs_insn *insn;
  size_t count = cs_disasm_dl(handle, code, nbyte, pc, 1, &insn);
  
  if (count > 0) {
    int ret = snprintf(str, size, "%s", insn->mnemonic);
    if (insn->op_str[0] != '\0') {
      snprintf(str + ret, size - ret, "\t%s", insn->op_str);
    }
    cs_free_dl(insn, count);
  } else {
    snprintf(str, size, "???");
  }
}
