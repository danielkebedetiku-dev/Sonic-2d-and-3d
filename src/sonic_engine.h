
#ifndef SONIC_ENGINE_H
#define SONIC_ENGINE_H

#include <jo/jo.h>
#include "zones_data.h"

#define GRAVITY       14336
#define JUMP_FORCE    425984
#define ACCEL         3072
#define DECEL         32768
#define FRICTION      3072
#define TOP_SPEED     393216
#define MAX_SPEED     1048576
#define ROLL_FRICTION 1536

typedef struct {
    jo_fixed x, y, vx, vy, gsp, rev;
    bool grounded, left;
    int state, frame, timer, cam_x, cam_y;
} Sonic;

static Sonic p1;
static int sprites[96];
static const unsigned char *lay = zone_ghz1;
static const unsigned char *chk = zone_ghz_chunks;
static int chk_sz = sizeof(zone_ghz_chunks);
static int lw = 56, lh = 8, act = 0;
static jo_color c_sky, c_top, c_d1, c_d2;

static void load_act(int a)
{
    act = a % 6;
    if (act == 0) { lay = zone_ghz1; chk = zone_ghz_chunks; chk_sz = sizeof(zone_ghz_chunks); }
    if (act == 1) { lay = zone_ghz2; chk = zone_ghz_chunks; chk_sz = sizeof(zone_ghz_chunks); }
    if (act == 2) { lay = zone_ghz3; chk = zone_ghz_chunks; chk_sz = sizeof(zone_ghz_chunks); }
    if (act == 3) { lay = zone_slz1; chk = zone_slz_chunks; chk_sz = sizeof(zone_slz_chunks); }
    if (act == 4) { lay = zone_slz2; chk = zone_slz_chunks; chk_sz = sizeof(zone_slz_chunks); }
    if (act == 5) { lay = zone_slz3; chk = zone_slz_chunks; chk_sz = sizeof(zone_slz_chunks); }
    lw = lay[0] + 1; lh = lay[1] + 1;
    c_sky = (act < 3) ? JO_COLOR_RGB(32,96,224) : JO_COLOR_RGB(8,8,32);
    c_top = (act < 3) ? JO_COLOR_RGB(0,208,0) : JO_COLOR_RGB(248,216,0);
    c_d1  = (act < 3) ? JO_COLOR_RGB(208,128,32) : JO_COLOR_RGB(48,64,128);
    c_d2  = (act < 3) ? JO_COLOR_RGB(128,64,0) : JO_COLOR_RGB(24,32,72);

    if (act < 3) { p1.x = jo_int2fixed(96); p1.y = jo_int2fixed(896); }
    else         { p1.x = jo_int2fixed(64); p1.y = jo_int2fixed(640); }

    p1.vx = p1.vy = p1.gsp = p1.rev = 0;
    p1.grounded = false; p1.state = 0;
    p1.cam_x = 0; p1.cam_y = jo_fixed2int(p1.y) - 120;
    jo_clear_background(c_sky);
}

static unsigned short get_blk(int wx, int wy)
{
    int cx = wx >> 8, cy = wy >> 8, cid, off;
    if (cx < 0 || cx >= lw || cy < 0 || cy >= lh) return 0;
    cid = lay[2 + cy * lw + cx] & 0x7F;
    if (!cid) return 0;
    off = (cid - 1) * 512 + (((wy >> 4) & 15) * 16 + ((wx >> 4) & 15)) * 2;
    if (off + 1 >= chk_sz) return 0;
    return (unsigned short)((chk[off] << 8) | chk[off + 1]);
}

static int get_floor(int wx, int sy)
{
    int y = (sy >> 4) << 4, lim = y + 160;
    for (; y < lim; y += 16)
        if ((get_blk(wx, y) & 0xC000) && (get_blk(wx, y) & 0x03FF)) return y;
    return lh * 256;
}
#endif
