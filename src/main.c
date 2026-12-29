c
#include <jo/jo.h>
#include <stdio.h>

/* Fixed-point konstanter för klassisk Sonic-fysik (60 FPS) */
#define GRAVITY         JO_FIXED_0_21875
#define JUMP_FORCE      JO_FIXED_6_5
#define ACCEL           JO_FIXED_0_046875
#define DECEL           JO_FIXED_0_5
#define FRICTION        JO_FIXED_0_046875
#define TOP_SPEED       JO_FIXED_6

/* Antal sprites att ladda in från /cd/SPRITES/ */
#define MAX_SONIC_SPRITES 16

typedef struct {
    jo_fixed x;
    jo_fixed y;
    jo_fixed vx;
    jo_fixed vy;
    bool grounded;
    bool facing_left;
    int current_frame;
    int anim_timer;
} SonicPlayer;

static SonicPlayer sonic;
static int sonic_sprites[MAX_SONIC_SPRITES];

/* Initiera Sonic och ladda in urklippta sprites */
void init_sonic(void)
{
    char filename[16];
    int i;

    sonic.x = jo_int2fixed(160);
    sonic.y = jo_int2fixed(140);
    sonic.vx = 0;
    sonic.vy = 0;
    sonic.grounded = true;
    sonic.facing_left = false;
    sonic.current_frame = 0;
    sonic.anim_timer = 0;

    /* Laddar SONIC0.TGA till SONIC15.TGA som skapades i build.yml */
    for (i = 0; i < MAX_SONIC_SPRITES; i++)
    {
        sprintf(filename, "SONIC%d.TGA", i);
        sonic_sprites[i] = jo_sprite_add_tga("SPRITES", filename, JO_COLOR_Green);
    }
}

/* Uppdatera Sonic-fysik och animation i 60 FPS */
void update_sonic_2d(void)
{
    /* Höger / Vänster styrning */
    if (jo_is_pad1_key_pressed(JO_KEY_RIGHT))
    {
        if (sonic.vx < 0)
            sonic.vx += DECEL;
        else if (sonic.vx < TOP_SPEED)
            sonic.vx += ACCEL;
        sonic.facing_left = false;
    }
    else if (jo_is_pad1_key_pressed(JO_KEY_LEFT))
    {
        if (sonic.vx > 0)
            sonic.vx -= DECEL;
        else if (sonic.vx > -TOP_SPEED)
            sonic.vx -= ACCEL;
        sonic.facing_left = true;
    }
    else
    {
        /* Friktion */
        if (sonic.vx > 0)
        {
            sonic.vx -= FRICTION;
            if (sonic.vx < 0) sonic.vx = 0;
        }
        else if (sonic.vx < 0)
        {
            sonic.vx += FRICTION;
            if (sonic.vx > 0) sonic.vx = 0;
        }
    }

    /* Hopp med A, B eller C */
    if (sonic.grounded && (jo_is_pad1_key_down(JO_KEY_A) || jo_is_pad1_key_down(JO_KEY_B) || jo_is_pad1_key_down(JO_KEY_C)))
    {
        sonic.vy = -JUMP_FORCE;
        sonic.grounded = false;
    }

    /* Gravitation */
    if (!sonic.grounded)
    {
        sonic.vy += GRAVITY;
    }

    /* Flytta Sonic */
    sonic.x += sonic.vx;
    sonic.y += sonic.vy;

    /* Håll Sonic inom skärmens kanter tillfälligt */
    if (sonic.x < jo_int2fixed(24)) sonic.x = jo_int2fixed(24);
    if (sonic.x > jo_int2fixed(296)) sonic.x = jo_int2fixed(296);

    /* Testgolv vid Y = 150 */
    if (sonic.y >= jo_int2fixed(150))
    {
        sonic.y = jo_int2fixed(150);
        sonic.vy = 0;
        sonic.grounded = true;
    }

    /* Enkel animationslogik */
    if (!sonic.grounded)
    {
        /* Hopp-frame */
        sonic.current_frame = 8;
    }
    else if (sonic.vx != 0)
    {
        /* Spring-animation (växlar bildruta snabbare ju fortare Sonic springer) */
        sonic.anim_timer++;
        if (sonic.anim_timer >= 4)
        {
            sonic.anim_timer = 0;
            sonic.current_frame++;
            if (sonic.current_frame > 7 || sonic.current_frame < 4)
                sonic.current_frame = 4;
        }
    }
    else
    {
        /* Stående (Idle) */
        sonic.current_frame = 0;
    }
}

/* Rita ut spelvärlden på VDP1 */
void draw_game_2d(void)
{
    jo_printf(1, 1, "SONIC SATURN ENGINE - 2D 60FPS");
    jo_printf(1, 2, "X:%d Y:%d FRAME:%d", jo_fixed2int(sonic.x), jo_fixed2int(sonic.y), sonic.current_frame);

    if (sonic.facing_left)
        jo_sprite_enable_horizontal_flip();

    jo_sprite_draw3D(sonic_sprites[sonic.current_frame], jo_fixed2int(sonic.x) - 160, jo_fixed2int(sonic.y) - 112, 500);

    if (sonic.facing_left)
        jo_sprite_disable_horizontal_flip();
}

/* Huvudloop (60 Hz V-Blank) */
void my_game_loop(void)
{
    update_sonic_2d();
    draw_game_2d();
}

void jo_main(void)
{
    jo_core_init(JO_COLOR_Blue);
    init_sonic();
    jo_core_add_callback(my_game_loop);
    jo_core_run();
}
