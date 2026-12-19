#include "soc.h"

VysyxSoCFull *g_top = NULL;
uint64_t g_cycle = 0;
long img_size = 0;
#ifdef CONFIG_SOC_DIFFTEST
bool is_skip_difftest = false;
#endif
SoC_State SoC_state = { .state = SoC_STOP };
#ifdef CONFIG_SOC_FST_WAVE
VerilatedFstC *soc_tfp = NULL;
uint64_t soc_sim_time = 0;
#endif

extern "C" void notify_ebreak(int ebreak_code, int pc) {
    SoC_state.state    = SoC_END;
    SoC_state.halt_pc  = (uint32_t)pc;
    SoC_state.halt_ret = (uint32_t)ebreak_code;
}

static const char *soc_logo =
"\n"
"██████╗ ██╗███████╗ ██████╗██╗   ██╗       ███████╗ ██████╗  ██████╗\n"
"██╔══██╗██║██╔════╝██╔════╝██║   ██║       ██╔════╝██╔═══██╗██╔════╝\n"
"██████╔╝██║███████╗██║     ██║   ██║█████╗ ███████╗██║   ██║██║     \n"
"██╔══██╗██║╚════██║██║     ╚██╗ ██╔╝╚════╝ ╚════██║██║   ██║██║     \n"
"██║  ██║██║███████║╚██████╗ ╚████╔╝        ███████║╚██████╔╝╚██████╗\n"
"╚═╝  ╚═╝╚═╝╚══════╝ ╚═════╝  ╚═══╝         ╚══════╝ ╚═════╝  ╚═════╝";

static void welcome() {
    printf("\033[1;5;36m%s\033[0m\n", soc_logo);
    printf("Welcome to \033[33;41mysyx\033[0m-soc!\n");
}

#ifdef CONFIG_SOC_NVBOARD
static void soc_nvboard_init(VysyxSoCFull *top) {
    nvboard_bind_pin(&top->externalPins_gpio_out, 16,
                     LD15, LD14, LD13, LD12, LD11, LD10, LD9, LD8,
                     LD7,  LD6,  LD5,  LD4,  LD3,  LD2,  LD1, LD0);
    nvboard_bind_pin(&top->externalPins_gpio_in, 16,
                     SW15, SW14, SW13, SW12, SW11, SW10, SW9, SW8,
                     SW7,  SW6,  SW5,  SW4,  SW3,  SW2,  SW1, SW0);
    nvboard_bind_pin(&top->externalPins_gpio_seg_0, 8,
                     SEG0A, SEG0B, SEG0C, SEG0D, SEG0E, SEG0F, SEG0G, DEC0P);
    nvboard_bind_pin(&top->externalPins_gpio_seg_1, 8,
                     SEG1A, SEG1B, SEG1C, SEG1D, SEG1E, SEG1F, SEG1G, DEC1P);
    nvboard_bind_pin(&top->externalPins_gpio_seg_2, 8,
                     SEG2A, SEG2B, SEG2C, SEG2D, SEG2E, SEG2F, SEG2G, DEC2P);
    nvboard_bind_pin(&top->externalPins_gpio_seg_3, 8,
                     SEG3A, SEG3B, SEG3C, SEG3D, SEG3E, SEG3F, SEG3G, DEC3P);
    nvboard_bind_pin(&top->externalPins_gpio_seg_4, 8,
                     SEG4A, SEG4B, SEG4C, SEG4D, SEG4E, SEG4F, SEG4G, DEC4P);
    nvboard_bind_pin(&top->externalPins_gpio_seg_5, 8,
                     SEG5A, SEG5B, SEG5C, SEG5D, SEG5E, SEG5F, SEG5G, DEC5P);
    nvboard_bind_pin(&top->externalPins_gpio_seg_6, 8,
                     SEG6A, SEG6B, SEG6C, SEG6D, SEG6E, SEG6F, SEG6G, DEC6P);
    nvboard_bind_pin(&top->externalPins_gpio_seg_7, 8,
                     SEG7A, SEG7B, SEG7C, SEG7D, SEG7E, SEG7F, SEG7G, DEC7P);
    nvboard_bind_pin(&top->externalPins_uart_tx, 1, UART_TX);
    nvboard_bind_pin(&top->externalPins_uart_rx, 1, UART_RX);
    nvboard_bind_pin(&top->externalPins_ps2_clk, 1, PS2_CLK);
    nvboard_bind_pin(&top->externalPins_ps2_data, 1, PS2_DAT);
    nvboard_bind_pin(&top->externalPins_vga_r, 8,
                     VGA_R7, VGA_R6, VGA_R5, VGA_R4, VGA_R3, VGA_R2, VGA_R1, VGA_R0);
    nvboard_bind_pin(&top->externalPins_vga_g, 8,
                     VGA_G7, VGA_G6, VGA_G5, VGA_G4, VGA_G3, VGA_G2, VGA_G1, VGA_G0);
    nvboard_bind_pin(&top->externalPins_vga_b, 8,
                     VGA_B7, VGA_B6, VGA_B5, VGA_B4, VGA_B3, VGA_B2, VGA_B1, VGA_B0);
    nvboard_bind_pin(&top->externalPins_vga_hsync, 1, VGA_HSYNC);
    nvboard_bind_pin(&top->externalPins_vga_vsync, 1, VGA_VSYNC);
    nvboard_bind_pin(&top->externalPins_vga_valid, 1, VGA_BLANK_N);
    nvboard_init();
    nvboard_update();
}
#endif


int main(int argc, char **argv) {
    const char *bin_file = NULL;
#if defined(CONFIG_SOC_FTRACE) || defined(CONFIG_SOC_DIFFTEST)
    const char *elf_file = NULL;
#endif
#ifdef CONFIG_SOC_DIFFTEST
    char *diff_so_file = NULL;
#endif

    for (int i = 1; i < argc; i++) {
        if (strstr(argv[i], ".bin")) {
            bin_file = argv[i];
        }
#if defined(CONFIG_SOC_FTRACE) || defined(CONFIG_SOC_DIFFTEST)
        else if (strstr(argv[i], ".elf")) {
            elf_file = argv[i];
        }
#endif
#ifdef CONFIG_SOC_DIFFTEST
        else if (strcmp(argv[i], "--diff") == 0 && i + 1 < argc) {
            diff_so_file = argv[++i];
        }
#endif
    }

    if (bin_file == NULL) {
        printf("Error: bin file is required!\n");
        return -1;
    }
    img_size=soc_load_image(bin_file);

    Verilated::commandArgs(argc, argv);
#if defined(CONFIG_SOC_ITRACE) || defined(CONFIG_SOC_DIFFTEST)
    init_disasm();
#endif
#ifdef CONFIG_SOC_FST_WAVE
    Verilated::traceEverOn(true);
#endif

    VysyxSoCFull *top = new VysyxSoCFull();
    g_top = top;

#ifdef CONFIG_SOC_FST_WAVE
    soc_tfp = new VerilatedFstC();
    top->trace(soc_tfp, 99);
    const char *npc_home = getenv("NPC_HOME");
    char wave_path[PATH_MAX];
    int path_len = snprintf(wave_path, sizeof(wave_path),
                            "%s/build/soc-wave.fst",
                            npc_home != NULL ? npc_home : ".");
    assert(path_len > 0 && path_len < (int)sizeof(wave_path));
    soc_tfp->open(wave_path);
    printf("SoC waveform: %s\n", wave_path);
#endif

#ifdef CONFIG_SOC_NVBOARD
    soc_nvboard_init(top);
#endif

    welcome();
    soc_reset(top);

#ifdef CONFIG_SOC_FTRACE
    if (elf_file != NULL) {
        soc_init_ftrace(elf_file);
    } else {
        printf("\033[1;33m[ftrace] Warning: No ELF file provided.\033[0m\n");
    }
#endif

#ifdef CONFIG_SOC_DIFFTEST
    if (diff_so_file != NULL) {
        init_difftest(diff_so_file, img_size, elf_file);
    }
#endif

#ifdef CONFIG_SOC_BATCH
    soc_execute(top);
#else
    sdb_mainloop();
#endif

#ifdef CONFIG_SOC_STATISTICS
    statistics();
#endif
    int ret = (SoC_state.state == SoC_END && SoC_state.halt_ret == 0) ? 0 : 1;

#ifdef CONFIG_SOC_NVBOARD
    nvboard_quit();
#endif
#ifdef CONFIG_SOC_FST_WAVE
    soc_tfp->close();
    delete soc_tfp;
    soc_tfp = NULL;
#endif
    delete top;
    return ret;
}
