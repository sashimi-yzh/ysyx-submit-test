#include "npc.h"


void device_update() {
    static uint64_t last = 0;
    uint64_t now = get_time_us(); 
    if (now - last < 1000000 / 60) {
        return ;
    }
    last = now;
    vga_update_screen();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_KEYDOWN: send_key(event.key.keysym.scancode, true);  break;
            case SDL_KEYUP:   send_key(event.key.keysym.scancode, false); break;
            case SDL_QUIT:
                npc_state.state = NPC_END;
                npc_state.halt_pc = NPC_OBS(pc);
                break;
            default: break;
        }
    }
    if (i8042_data_port_base == 0) {
        i8042_data_port_base = key_dequeue();
    } else {
        static int count = 0;
        if (count++ > 2) {
            i8042_data_port_base = 0;
            count = 0;
        }
    }
}

void sdl_clear_event_queue() {
  SDL_Event event;
  while (SDL_PollEvent(&event));
}

void init_device() {
    init_vga();
    init_i8042();
}
