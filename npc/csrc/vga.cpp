#include "npc.h"

uint32_t *vga_vmem = NULL;
uint32_t vga_ctl[2];            // vga_ctl[0]=width|height, vga_ctl[1]=sync
SDL_Renderer *renderer = NULL;
SDL_Texture *texture = NULL;

void init_vga() {
    vga_vmem = (uint32_t *)malloc(SCREEN_W * SCREEN_H * sizeof(uint32_t));
    memset(vga_vmem, 0, SCREEN_W * SCREEN_H * sizeof(uint32_t));
    vga_ctl[0] = (SCREEN_W << 16) | SCREEN_H;
    vga_ctl[1] = 0;

    SDL_Window *window = NULL;
    char title[128];
    sprintf(title, "riscv32e-npc");
    SDL_Init(SDL_INIT_VIDEO);
    SDL_CreateWindowAndRenderer(SCREEN_W , SCREEN_H, 0, &window, &renderer);
    SDL_SetWindowTitle(window, title);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, 
                                SDL_TEXTUREACCESS_STATIC, SCREEN_W, SCREEN_H);
    SDL_RenderPresent(renderer);
    
}

void update_screen() {
    SDL_UpdateTexture(texture, NULL, vga_vmem, SCREEN_W * sizeof(uint32_t));
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}

void vga_update_screen() {
  if (vga_ctl[1] != 0) {
    update_screen();
    vga_ctl[1] = 0;
  }
}