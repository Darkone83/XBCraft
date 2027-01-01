#ifndef _mobfmt_h_
#define _mobfmt_h_

/*---------------------------------------------------------------------------
    XbCraft - mobfmt.h
    Layout of a .mob file, as written by mobpack.py.  Little-endian.  All
    offsets are in bytes from the start of the file, and all sections start
    on a 16-byte boundary.

    Units are blocks.  Models face -Z, with +Y up and the feet at Y = 0.

    Matrix of a part:  parent * T(pivot + pos) * Ry * Rx * Rz
---------------------------------------------------------------------------*/

#define MOB_MAGIC        0x31424F4D     /* "MOB1"                          */
#define MOB_VERSION      1

#define MOB_MAX_PARTS    12
#define MOB_CLIPS        5
#define MOB_IDLE         0
#define MOB_WALK         1
#define MOB_ATTACK       2
#define MOB_HURT         3
#define MOB_DIE          4

#define MOB_HOSTILE      0x0001
#define MOB_SLOW_FALL    0x0002
#define MOB_GROUPS       0x0004         /* spawns in groups                */
#define MOB_SUN_DIES     0x0008         /* dies off at sunrise             */

/* Behaviors, one bit each */
#define MOB_AI_WANDER    0x0001
#define MOB_AI_FLEE      0x0002         /* after being hit                 */
#define MOB_AI_CHASE     0x0004
#define MOB_AI_MELEE     0x0008
#define MOB_AI_LEAP      0x0010
#define MOB_AI_SHOOT     0x0020
#define MOB_AI_KEEPAWAY  0x0040         /* stays at shooting distance      */

#define MOB_PART_SHOT    0x0001         /* projectile: not part of the body */

#define MOB_TEX_P8       0
#define MOB_TEX_A8R8G8B8 1

typedef struct {
    unsigned char id;                   /* ITEM_*                          */
    unsigned char min, max;
    unsigned char chance;               /* percent                         */
} MobDrop;

typedef struct {
    unsigned int   magic;
    unsigned short version, header_size;
    char           name[16];
    unsigned int   file_size;

    /* Stats */
    unsigned short flags, ai;
    short          health, damage;      /* half hearts                     */
    float          speed;               /* blocks per second               */
    float          half_width, height;  /* hitbox                          */
    float          sight, reach;
    unsigned short attack_ms, group_max;
    unsigned char  light_min, light_max;/* light level needed to spawn     */
    unsigned char  drop_count, reserved;
    MobDrop        drop[3];

    /* Sections */
    unsigned short part_count, key_count, vert_count, tex_size;
    unsigned char  tex_format, tex_levels, sound_count, reserved2;
    unsigned int   parts_ofs, clips_ofs, keys_ofs, verts_ofs;
    unsigned int   palette_ofs, tex_ofs, tex_bytes, sounds_ofs;
} MobHeader;

typedef struct {
    signed char    parent;              /* -1 for none; always earlier     */
    unsigned char  flags;
    unsigned short first_vert, vert_count, reserved;
    float          pivot[3];            /* relative to the parent's pivot  */
} MobPart;

typedef struct {
    unsigned short ms, loop;
    unsigned short first_key, key_count;
} MobClip;

/* Keys are sorted by part, and then by time.  Blend linearly.             */
typedef struct {
    unsigned char  part, reserved;
    unsigned short ms;
    short          rot[3];              /* tenths of a degree, about X Y Z */
    short          pos[3];              /* 1/256 block                     */
} MobKey;

/* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, four per quad, with the same
   winding and face shading as cube.cpp                                    */
typedef struct {
    float        x, y, z;
    unsigned int color;
    float        u, v;
} MobVertex;

#endif /* _mobfmt_h_ */
