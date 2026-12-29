#include <jo/jo.h>
#include "zones_data.h"

/* Klassiska Sonic Physics konstanter (16.16 Fixed-Point för 60 FPS) */
#define GRAVITY             JO_FIXED_0_21875
#define JUMP_FORCE          JO_FIXED_6_5
#define ACCEL               JO_FIXED_0_046875
#define DECEL               JO_FIXED_0_5
#define FRICTION            JO_FIXED_0_046875
#define TOP_SPEED           JO_FIXED_6
#define MAX_SPEED           JO_FIXED_16
#define ROLL_FRICTION       JO_FIXED_0_0234375

/* Animationsindex i SONIC.TGA-remsan */
#define ANIM_IDLE_START     0
#define ANIM_WALK_START     6
#define ANIM_WALK_END       11
#define ANIM_RUN_START      12
#define ANIM_RUN_END        15
#define ANIM_PEEL_START     16
#define ANIM_PEEL_END       19
#define ANIM_SPIN_START     20
#define ANIM_SPIN_END       24
#define ANIM_SPINDASH_START 25
#define ANIM_SPINDASH_END   28

#define MAX_SONIC_SPRITES   64

typedef enum {
    STATE_NORMAL,
    STATE_JUMPING,
    STATE_ROLLING,
    STATE_SPINDASH,
    STATE_PEELOUT
} SonicState;

typedef struct {
    jo_fixed x;
    jo_fixed y;
    jo_fixed vx;
    jo_fixed vy;
    jo_fixed ground_speed;
    jo_fixed spindash_rev;
    bool grounded;
    bool facing_left;
    SonicState state;
    int current_frame;
    int anim_timer;
    int camera_x;
    int camera_y;
} SonicPlayer;

static SonicPlayer sonic;
static int sonic_sprites[MAX_SONIC_SPRITES];

/* Pekare till aktiv disassembly-bana */
static const unsigned char *active_layout = zone_ghz1;
static const unsigned char *active_chunks = zone_ghz_chunks;
static int active_chunks_size = sizeof(zone_ghz_chunks);
static int layout_width = 56;
static int layout_height = 8;
static int current_act = 0; /* 0-2 = GHZ 1-3, 3-5 = SLZ 1-3 */

/* Zonpaletter */
static jo_color sky_color;
static jo_color grass_top_color;
static jo_color dirt_light_color;
static jo_color dirt_dark_color;

/* Laddar vald act (0-5) från Sonic 1-disassemblyn */
void load_disasm_act(int act_index)
{
    current_act = act_index % 6;

    switch (current_act)
    {
        case 0: active_layout = zone_ghz1; active_chunks = zone_ghz_chunks; active_chunks_size = sizeof(zone_ghz_chunks); break;
        case 1: active_layout = zone_ghz2; active_chunks = zone_ghz_chunks; active_chunks_size = sizeof(zone_ghz_chunks); break;
        case 2: active_layout = zone_ghz3; active_chunks = zone_ghz_chunks; active_chunks_size = sizeof(zone_ghz_chunks); break;
        case 3: active_layout = zone_slz1; active_chunks = zone_slz_chunks; active_chunks_size = sizeof(zone_slz_chunks); break;
        case 4: active_layout = zone_slz2; active_chunks = zone_slz_chunks; active_chunks_size = sizeof(zone_slz_chunks); break;
        case 5: active_layout = zone_slz3; active_chunks = zone_slz_chunks; active_chunks_size = sizeof(zone_slz_chunks); break;
    }

    /* Läs banans bredd och höjd i 256x256 chunks från de 2 första bytesen i layoutfilen */
    layout_width  = active_layout[0] + 1;
    layout_height = active_layout[1] + 1;

    if (current_act < 3)
    {
        /* GREEN HILL ZONE PALETT */
        sky_color        = JO_COLOR_RGB(32, 96, 224);
        grass_top_color  = JO_COLOR_RGB(0, 208, 0);
        dirt_light_color = JO_COLOR_RGB(208, 128, 32);
        dirt_dark_color  = JO_COLOR_RGB(128, 64, 0);
    }
    else
    {
        /* STAR LIGHT ZONE PALETT */
        sky_color        = JO_COLOR_RGB(8, 8, 32);
        grass_top_color  = JO_COLOR_RGB(248, 216, 0);
        dirt_light_color = JO_COLOR_RGB(48, 64, 128);
        dirt_dark_color  = JO_COLOR_RGB(24, 32, 72);
    }

    /* Startposition i Sonic 1 */
    sonic.x = jo_int2fixed(96);
    sonic.y = jo_int2fixed(256);
    sonic.vx = 0;
    sonic.vy = 0;
    sonic.ground_speed = 0;
    sonic.spindash_rev = 0;
    sonic.grounded = false;
    sonic.state = STATE_NORMAL;
    sonic.camera_x = 0;
    sonic.camera_y = 160;

    jo_clear_background(sky_color);
}

/* Hämtar 16-bitars block-ID och solid-flaggor vid en exakt världskoordinat (X, Y) */
unsigned short get_disasm_block_at(int world_x, int world_y)
{
    int chunk_x = world_x >> 8;
    int chunk_y = world_y >> 8;
    int layout_idx, chunk_id, local_bx, local_by, chunk_offset;

    if (chunk_x < 0 || chunk_x >= layout_width || chunk_y < 0 || chunk_y >= layout_height)
        return 0;

    /* Läs chunk-ID ur level-layouten (bit 0-6 är chunk-nummer i Sonic 1) */
    layout_idx = 2 + (chunk_y * layout_width) + chunk_x;
    chunk_id = active_layout[layout_idx] & 0x7F;
    if (chunk_id == 0)
        return 0; /* Tom himmel */

    /* Varje 256x256 chunk innehåller 16x16 blocks * 2 bytes = 512 bytes */
    chunk_offset = (chunk_id - 1) * 512;
    local_bx = (world_x >> 4) & 0x0F;
    local_by = (world_y >> 4) & 0x0F;
    chunk_offset += ((local_by * 16) + local_bx) * 2;

    if (chunk_offset + 1 >= active_chunks_size)
        return 0;

    return (unsigned short)((active_chunks[chunk_offset] << 8) | active_chunks[chunk_offset + 1]);
}

/* Kontrollerar om ett 16x16-block är solitt i Sonic 1 (bit 14 eller 15 satt) */
bool is_block_solid(unsigned short block_word)
{
    if ((block_word & 0x03FF) == 0)
        return false;
    /* I Sonic 1 styr bit 14 (0x4000) och bit 15 (0x8000) soliditet */
    return ((block_word & 0xC000) != 0);
}

/* Hittar golvets Y-koordinat under Sonic genom att skanna nedåt genom disassembly-blocken */
int get_disasm_floor_y(int world_x, int start_y)
{
    int scan_y = (start_y >> 4) << 4;
    int limit_y = scan_y + 128;

    for (; scan_y < limit_y; scan_y += 16)
    {
        unsigned short blk = get_disasm_block_at(world_x, scan_y);
        if (is_block_solid(blk))
            return scan_y;
    }
    return layout_height * 256;
}

void init_sonic(void)
{
    sonic.facing_left = false;
    sonic.current_frame = ANIM_IDLE_START;
    sonic.anim_timer = 0;

    jo_sprite_add_tga_tileset("SPRITES", "SONIC.TGA", JO_COLOR_Green, 48, 48, sonic_sprites, MAX_SONIC_SPRITES);
}

void update_sonic_physics(void)
{
    int wx = jo_fixed2int(sonic.x);
    int wy = jo_fixed2int(sonic.y);
    int floor_y, floor_left, floor_right, slope;
    int max_world_x = (layout_width * 256) - 32;
    int max_world_y = (layout_height * 256) - 32;

    bool btn_jump = (jo_is_pad1_key_down(JO_KEY_A) || jo_is_pad1_key_down(JO_KEY_B) || jo_is_pad1_key_down(JO_KEY_C));
    bool btn_hold = (jo_is_pad1_key_pressed(JO_KEY_A) || jo_is_pad1_key_pressed(JO_KEY_B) || jo_is_pad1_key_pressed(JO_KEY_C));

    /* Byt akt med START eller R */
    if (jo_is_pad1_key_down(JO_KEY_START) || jo_is_pad1_key_down(JO_KEY_R))
    {
        load_disasm_act(current_act + 1);
        return;
    }

    /* 1. SPINDASH */
    if (sonic.state == STATE_SPINDASH)
    {
        if (jo_is_pad1_key_pressed(JO_KEY_DOWN))
        {
            if (btn_jump)
            {
                sonic.spindash_rev += JO_FIXED_2;
                if (sonic.spindash_rev > JO_FIXED_8) sonic.spindash_rev = JO_FIXED_8;
            }
            sonic.spindash_rev -= (sonic.spindash_rev >> 5);
            return;
        }
        else
        {
            jo_fixed launch = JO_FIXED_8 + (sonic.spindash_rev >> 1);
            sonic.ground_speed = sonic.facing_left ? -launch : launch;
            sonic.state = STATE_ROLLING;
            sonic.spindash_rev = 0;
        }
    }

    /* 2. SUPER PEEL-OUT */
    if (sonic.state == STATE_PEELOUT)
    {
        if (jo_is_pad1_key_pressed(JO_KEY_UP))
        {
            if (btn_jump)
            {
                sonic.spindash_rev += JO_FIXED_2;
                if (sonic.spindash_rev > JO_FIXED_12) sonic.spindash_rev = JO_FIXED_12;
            }
            return;
        }
        else
        {
            if (sonic.spindash_rev >= JO_FIXED_6)
            {
                sonic.ground_speed = sonic.facing_left ? -JO_FIXED_12 : JO_FIXED_12;
            }
            sonic.state = STATE_NORMAL;
            sonic.spindash_rev = 0;
        }
    }

    /* 3. MARKRÖRELSE & SLUTTNINGAR */
    if (sonic.grounded)
    {
        if (sonic.ground_speed == 0)
        {
            if (jo_is_pad1_key_pressed(JO_KEY_DOWN) && btn_jump)
            {
                sonic.state = STATE_SPINDASH;
                sonic.spindash_rev = JO_FIXED_2;
                return;
            }
            if (jo_is_pad1_key_pressed(JO_KEY_UP) && btn_jump)
            {
                sonic.state = STATE_PEELOUT;
                sonic.spindash_rev = JO_FIXED_2;
                return;
            }
        }

        if (sonic.state == STATE_NORMAL && jo_is_pad1_key_pressed(JO_KEY_DOWN) && jo_abs(sonic.ground_speed) > JO_FIXED_1)
        {
            sonic.state = STATE_ROLLING;
        }

        floor_left = get_disasm_floor_y(wx - 8, wy + 8);
        floor_right = get_disasm_floor_y(wx + 8, wy + 8);
        slope = floor_right - floor_left;
        if (slope > -32 && slope < 32)
            sonic.ground_speed += jo_fixed_mult(jo_int2fixed(slope), JO_FIXED_0_015625);

        if (sonic.state != STATE_ROLLING)
        {
            if (jo_is_pad1_key_pressed(JO_KEY_RIGHT))
            {
                if (sonic.ground_speed < 0)
                    sonic.ground_speed += DECEL;
                else if (sonic.ground_speed < TOP_SPEED)
                    sonic.ground_speed += ACCEL;
                sonic.facing_left = false;
            }
            else if (jo_is_pad1_key_pressed(JO_KEY_LEFT))
            {
                if (sonic.ground_speed > 0)
                    sonic.ground_speed -= DECEL;
                else if (sonic.ground_speed > -TOP_SPEED)
                    sonic.ground_speed -= ACCEL;
                sonic.facing_left = true;
            }
            else
            {
                if (sonic.ground_speed > 0)
                {
                    sonic.ground_speed -= FRICTION;
                    if (sonic.ground_speed < 0) sonic.ground_speed = 0;
                }
                else if (sonic.ground_speed < 0)
                {
                    sonic.ground_speed += FRICTION;if (sonic.ground_speed > 0) sonic.ground_speed = 0;
}
}
}
else
{
if (sonic.ground_speed > 0)
{
sonic.ground_speed -= ROLL_FRICTION;
if (sonic.ground_speed <= 0) { sonic.ground_speed = 0; sonic.state = STATE_NORMAL; }
}
else if (sonic.ground_speed < 0)
{
sonic.ground_speed += ROLL_FRICTION;
if (sonic.ground_speed >= 0) { sonic.ground_speed = 0; sonic.state = STATE_NORMAL; }
}
}
if (sonic.ground_speed > MAX_SPEED) sonic.ground_speed = MAX_SPEED;
if (sonic.ground_speed < -MAX_SPEED) sonic.ground_speed = -MAX_SPEED;
sonic.vx = sonic.ground_speed;
if (btn_jump)
{
sonic.vy = -JUMP_FORCE;
sonic.grounded = false;
sonic.state = STATE_JUMPING;
}
}
else
{
if (jo_is_pad1_key_pressed(JO_KEY_RIGHT))
{
if (sonic.vx < TOP_SPEED) sonic.vx += (ACCEL << 1);
sonic.facing_left = false;
}
else if (jo_is_pad1_key_pressed(JO_KEY_LEFT))
{
if (sonic.vx > -TOP_SPEED) sonic.vx -= (ACCEL << 1);
sonic.facing_left = true;
}
if (!btn_hold && sonic.vy < -JO_FIXED_4)
sonic.vy = -JO_FIXED_4;
sonic.vy += GRAVITY;
}
/* Väggkollision i sidled mot disassembly-block */
int next_wx = jo_fixed2int(sonic.x + sonic.vx);
int side_offset = (sonic.vx >= 0) ? 10 : -10;
if (is_block_solid(get_disasm_block_at(next_wx + side_offset, wy + 8)))
{
sonic.vx = 0;
sonic.ground_speed = 0;
}
sonic.x += sonic.vx;
sonic.y += sonic.vy;
if (sonic.x < jo_int2fixed(24)) { sonic.x = jo_int2fixed(24); sonic.vx = 0; sonic.ground_speed = 0; }
if (sonic.x > jo_int2fixed(max_world_x)) { sonic.x = jo_int2fixed(max_world_x); sonic.vx = 0; sonic.ground_speed = 0; }
wx = jo_fixed2int(sonic.x);
wy = jo_fixed2int(sonic.y);
floor_y = get_disasm_floor_y(wx, wy + 16);
if (sonic.grounded)
{
/* Om marken försvinner under Sonic (t.ex. vid ett stup), börja falla */
if (floor_y - (wy + 24) > 20)
{
sonic.grounded = false;
}
else
{
sonic.y = jo_int2fixed(floor_y - 24);
}
}
else if (sonic.vy >= 0 && wy + 24 >= floor_y && wy + 24 <= floor_y + 24)
{
sonic.y = jo_int2fixed(floor_y - 24);
sonic.vy = 0;
sonic.grounded = true;
sonic.ground_speed = sonic.vx;
sonic.state = STATE_NORMAL;
}
/* Återställ om Sonic ramlar ner i ett bottenlöst hål */
if (jo_fixed2int(sonic.y) > max_world_y)
{
load_disasm_act(current_act);
return;
}
/* Följ Sonic med kameran i både X- och Y-led */
sonic.camera_x = wx - 160;
sonic.camera_y = jo_fixed2int(sonic.y) - 120;
if (sonic.camera_x < 0) sonic.camera_x = 0;
if (sonic.camera_x > (layout_width * 256) - 320) sonic.camera_x = (layout_width * 256) - 320;
if (sonic.camera_y < 0) sonic.camera_y = 0;
if (sonic.camera_y > (layout_height * 256) - 224) sonic.camera_y = (layout_height * 256) - 224;
}
void update_sonic_animation(void)
{
int abs_speed = jo_fixed2int(jo_abs(sonic.ground_speed));
int delay = 6 - (abs_speed >> 1);
if (delay < 1) delay = 1;
sonic.anim_timer++;
if (sonic.state == STATE_SPINDASH)
{
if (sonic.anim_timer >= 2)
{
sonic.anim_timer = 0;
sonic.current_frame++;
if (sonic.current_frame < ANIM_SPINDASH_START || sonic.current_frame > ANIM_SPINDASH_END)
sonic.current_frame = ANIM_SPINDASH_START;
}
}
else if (sonic.state == STATE_PEELOUT)
{
if (sonic.anim_timer >= 2)
{
sonic.anim_timer = 0;
sonic.current_frame++;
if (sonic.current_frame < ANIM_PEEL_START || sonic.current_frame > ANIM_PEEL_END)
sonic.current_frame = ANIM_PEEL_START;
}
}
else if (sonic.state == STATE_JUMPING || sonic.state == STATE_ROLLING)
{
if (sonic.anim_timer >= delay)
{
sonic.anim_timer = 0;
sonic.current_frame++;
if (sonic.current_frame < ANIM_SPIN_START || sonic.current_frame > ANIM_SPIN_END)
sonic.current_frame = ANIM_SPIN_START;
}
}
else if (abs_speed == 0)
{
sonic.current_frame = ANIM_IDLE_START;
}
else if (abs_speed >= 10)
{
if (sonic.anim_timer >= 2)
{
sonic.anim_timer = 0;
sonic.current_frame++;
if (sonic.current_frame < ANIM_PEEL_START || sonic.current_frame > ANIM_PEEL_END)
sonic.current_frame = ANIM_PEEL_START;
}
}
else if (abs_speed >= 6)
{
if (sonic.anim_timer >= delay)
{
sonic.anim_timer = 0;
sonic.current_frame++;
if (sonic.current_frame < ANIM_RUN_START || sonic.current_frame > ANIM_RUN_END)
sonic.current_frame = ANIM_RUN_START;
}
}
else
{
if (sonic.anim_timer >= delay)
{
sonic.anim_timer = 0;
sonic.current_frame++;
if (sonic.current_frame < ANIM_WALK_START || sonic.current_frame > ANIM_WALK_END)
sonic.current_frame = ANIM_WALK_START;
}
}
}
/* Ritar ut alla synliga 16x16-block från den riktiga Sonic 1-disassemblyn */
void draw_disasm_level(void)
{
int start_bx = sonic.camera_x >> 4;
int start_by = sonic.camera_y >> 4;
int offset_x = sonic.camera_x & 0x0F;
int offset_y = sonic.camera_y & 0x0F;
int bx, by;
/* Stjärnor i Star Light Zone */
if (current_act >= 3)
{
int s;
for (s = 0; s < 20; s++)
{
int sx = ((s * 73) - (sonic.camera_x >> 2)) % 320;
int sy = 25 + ((s * 37) % 140);
if (sx < 0) sx += 320;
jo_draw_background_line(sx, sy, sx + 1, sy, JO_COLOR_White);
}
}
for (by = 0; by <= 14; by++)
{
for (bx = 0; bx <= 20; bx++)
{
int world_x = (start_bx + bx) << 4;
int world_y = (start_by + by) << 4;
unsigned short blk = get_disasm_block_at(world_x, world_y);
if ((blk & 0x03FF) != 0)
{
int sx = (bx << 4) - offset_x;
int sy = (by << 4) - offset_y;
int y_end = (sy + 15 < 224) ? sy + 15 : 223;
int y_start = (sy < 0) ? 0 : sy;
int x_start = (sx < 0) ? 0 : sx;
int x_end = (sx + 15 < 320) ? sx + 15 : 319;
int py;
if (x_start <= x_end && y_start <= y_end)
{
bool solid = is_block_solid(blk);
bool top_solid = is_block_solid(get_disasm_block_at(world_x, world_y - 16));
jo_color col = (((start_bx + bx) + (start_by + by)) % 2 == 0) ? dirt_light_color : dirt_dark_color;
for (py = y_start; py <= y_end; py++)
{
if (solid && !top_solid && py < sy + 4)
jo_draw_background_line(x_start, py, x_end, py, grass_top_color);
else
jo_draw_background_line(x_start, py, x_end, py, col);
}
}
}
}
}
}
void draw_game_2d(void)
{
if (current_act < 3)
jo_printf(1, 1, "GREEN HILL ACT %d (DISASM 60FPS)", current_act + 1);
else
jo_printf(1, 1, "STAR LIGHT ACT %d (DISASM 60FPS)", (current_act - 3) + 1);
jo_printf(1, 2, "X:%d Y:%d [START: NASTA ACT]", jo_fixed2int(sonic.x), jo_fixed2int(sonic.y));
draw_disasm_level();
if (sonic.facing_left)
jo_sprite_enable_horizontal_flip();
jo_sprite_draw3D(
sonic_sprites[sonic.current_frame],
(jo_fixed2int(sonic.x) - sonic.camera_x) - 160,
(jo_fixed2int(sonic.y) - sonic.camera_y) - 112,
500
);
if (sonic.facing_left)
jo_sprite_disable_horizontal_flip();
}
void my_game_loop(void)
{
update_sonic_physics();
update_sonic_animation();
draw_game_2d();
}
void jo_main(void)
{
jo_core_init(JO_COLOR_Blue);
init_sonic();
load_disasm_act(0);
jo_core_add_callback(my_game_loop);
jo_core_run();
}
