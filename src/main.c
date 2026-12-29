#include "sonic_engine.h"
#include "sonic_sprites.h"

void update_game(void)
{
    int wx = jo_fixed2int(p1.x), wy = jo_fixed2int(p1.y), fy, spd;
    bool jmp = (jo_is_pad1_key_down(JO_KEY_A) || jo_is_pad1_key_down(JO_KEY_B) || jo_is_pad1_key_down(JO_KEY_C));

    if (jo_is_pad1_key_down(JO_KEY_START) || jo_is_pad1_key_down(JO_KEY_R)) { load_act(act + 1); return; }

    /* Spindash (NER + Hopp) & Peelout (UPP + Hopp) */
    if (p1.state == 3) {
        if (jo_is_pad1_key_pressed(JO_KEY_DOWN)) { if (jmp && p1.rev < jo_int2fixed(8)) p1.rev += JO_FIXED_2; return; }
        p1.gsp = p1.left ? -(jo_int2fixed(8) + (p1.rev >> 1)) : (jo_int2fixed(8) + (p1.rev >> 1));
        p1.state = 2; p1.rev = 0;
    } else if (p1.state == 4) {
        if (jo_is_pad1_key_pressed(JO_KEY_UP)) { if (jmp && p1.rev < jo_int2fixed(12)) p1.rev += JO_FIXED_2; return; }
        if (p1.rev >= jo_int2fixed(6)) p1.gsp = p1.left ? -jo_int2fixed(12) : jo_int2fixed(12);
        p1.state = 0; p1.rev = 0;
    }

    if (p1.grounded) {
        if (p1.gsp == 0 && jmp && jo_is_pad1_key_pressed(JO_KEY_DOWN)) { p1.state = 3; p1.rev = JO_FIXED_2; return; }
        if (p1.gsp == 0 && jmp && jo_is_pad1_key_pressed(JO_KEY_UP))   { p1.state = 4; p1.rev = JO_FIXED_2; return; }
        if (p1.state == 0 && jo_is_pad1_key_pressed(JO_KEY_DOWN) && JO_ABS(p1.gsp) > JO_FIXED_1) p1.state = 2;

        p1.gsp += jo_fixed_mult(jo_int2fixed(get_floor(wx + 8, wy + 8) - get_floor(wx - 8, wy + 8)), 1024);

        if (p1.state != 2) {
            if (jo_is_pad1_key_pressed(JO_KEY_RIGHT)) { p1.gsp += (p1.gsp < 0) ? DECEL : (p1.gsp < TOP_SPEED ? ACCEL : 0); p1.left = false; }
            else if (jo_is_pad1_key_pressed(JO_KEY_LEFT)) { p1.gsp -= (p1.gsp > 0) ? DECEL : (p1.gsp > -TOP_SPEED ? ACCEL : 0); p1.left = true; }
            else if (p1.gsp > 0) { p1.gsp = (p1.gsp > FRICTION) ? p1.gsp - FRICTION : 0; }
            else if (p1.gsp < 0) { p1.gsp = (p1.gsp < -FRICTION) ? p1.gsp + FRICTION : 0; }
        } else {
            if (p1.gsp > 0) { p1.gsp -= ROLL_FRICTION; if (p1.gsp <= 0) { p1.gsp = 0; p1.state = 0; } }
            else if (p1.gsp < 0) { p1.gsp += ROLL_FRICTION; if (p1.gsp >= 0) { p1.gsp = 0; p1.state = 0; } }
        }
        if (p1.gsp > MAX_SPEED) p1.gsp = MAX_SPEED;
        if (p1.gsp < -MAX_SPEED) p1.gsp = -MAX_SPEED;
        p1.vx = p1.gsp;
        if (jmp) { p1.vy = -JUMP_FORCE; p1.grounded = false; p1.state = 1; }
    } else {
        if (jo_is_pad1_key_pressed(JO_KEY_RIGHT) && p1.vx < TOP_SPEED) { p1.vx += ACCEL; p1.left = false; }
        if (jo_is_pad1_key_pressed(JO_KEY_LEFT) && p1.vx > -TOP_SPEED) { p1.vx -= ACCEL; p1.left = true; }
        p1.vy += GRAVITY;
    }

    p1.x += p1.vx; p1.y += p1.vy;
    wx = jo_fixed2int(p1.x); wy = jo_fixed2int(p1.y);
    fy = get_floor(wx, wy + 16);

    if (p1.grounded) {
        if (fy - (wy + 24) > 20) p1.grounded = false; else p1.y = jo_int2fixed(fy - 24);
    } else if (p1.vy >= 0 && wy + 24 >= fy && wy + 24 <= fy + 24) {
        p1.y = jo_int2fixed(fy - 24); p1.vy = 0; p1.grounded = true; p1.gsp = p1.vx; p1.state = 0;
    }
    if (wy > lh * 256) { load_act(act); return; }

    p1.cam_x = JO_MAX(0, JO_MIN(wx - 160, lw * 256 - 320));
    p1.cam_y = JO_MAX(0, JO_MIN(wy - 120, lh * 256 - 224));

    spd = jo_fixed2int(JO_ABS(p1.gsp));
    p1.timer++;
    if (p1.state == 3)
        p1.frame = 52 + ((p1.timer >> 1) % 6);
    else if (p1.state == 4 || spd >= 10)
        p1.frame = 38 + ((p1.timer >> 1) % 4);
    else if (p1.state == 1 || p1.state == 2)
        p1.frame = 44 + ((p1.timer >> 1) % 5);
    else if (spd >= 6)
        p1.frame = 32 + ((p1.timer >> 1) % 4);
    else if (spd > 0)
        p1.frame = 20 + ((p1.timer >> 2) % 8);
    else
        p1.frame = 0;

    if (p1.frame >= TOTAL_SONIC_FRAMES) p1.frame = 0;
}

void draw_game(void)
{
    int bx, by, py, sx, sy, wx, wy;
    unsigned short blk;
    for (by = 0; by <= 14; by++) {
        for (bx = 0; bx <= 20; bx++) {
            wx = ((p1.cam_x >> 4) + bx) << 4; wy = ((p1.cam_y >> 4) + by) << 4;
            blk = get_blk(wx, wy);
            if ((blk & 0xC000) && (blk & 0x03FF)) {
                sx = (bx << 4) - (p1.cam_x & 15); sy = (by << 4) - (p1.cam_y & 15);
                for (py = JO_MAX(0, sy); py <= JO_MIN(223, sy + 15); py++)
                    jo_draw_background_line(JO_MAX(0, sx), py, JO_MIN(319, sx + 15), py,
                        (!(get_blk(wx, wy - 16) & 0xC000) && py < sy + 4) ? c_top :
                        ((((p1.cam_x >> 4) + bx + (p1.cam_y >> 4) + by) & 1) ? c_d1 : c_d2));
            }
        }
    }
    if (p1.left) jo_sprite_enable_horizontal_flip();
    jo_sprite_draw3D(sprites[p1.frame], (jo_fixed2int(p1.x) - p1.cam_x) - 160, (jo_fixed2int(p1.y) - p1.cam_y) - 112, 500);
    if (p1.left) jo_sprite_disable_horizontal_flip();
}

void loop(void) { update_game(); draw_game(); }

void jo_main(void)
{
    int i;
    jo_core_init(JO_COLOR_Blue);
    for (i = 0; i < TOTAL_SONIC_FRAMES; i++) {
        sprites[i] = jo_sprite_add_rgb(sonic_frames[i], 48, 48);
    }
    load_act(0);
    jo_core_add_callback(loop);
    jo_core_run();
}
