/* Ändra i init_sonic() i src/main.c: */
void init_sonic(void)
{
    sonic.x = jo_int2fixed(160);
    sonic.y = jo_int2fixed(140);
    sonic.vx = 0;
    sonic.vy = 0;
    sonic.grounded = true;
    sonic.facing_left = false;
    sonic.current_frame = 0;
    sonic.anim_timer = 0;

    /* Laddar hela raden (48x48 per ruta, max 64 rutor) till sonic_sprites-arrayen */
    jo_sprite_add_tga_tileset("SPRITES", "SONIC.TGA", JO_COLOR_Green, 48, 48, sonic_sprites, 64);
}
