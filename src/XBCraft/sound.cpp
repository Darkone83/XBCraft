/*---------------------------------------------------------------------------
    XbCraft - sound.cpp
    Which sound to play when.  See sound.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <stdlib.h>
#include "audio.h"
#include "item.h"
#include "sound.h"

#define FULL_VOLUME_RANGE  3.0f     /* blocks                              */
#define HEAR_RANGE         24.0f
#define DB_PER_BLOCK       1.4f

int g_sound_volume = 8;
int g_music_volume = 6;

static float s_ear[3];

/* Own generator, so that sounds do not change what blocks drop             */
static unsigned int s_rand = 12345;
static int Rnd(int n)
{
    s_rand = s_rand * 1103515245u + 12345u;
    return (int)((s_rand >> 16) & 0x7FFF) % n;
}

/* Settings step to decibels: 10 is 0 dB, and each step is about 3 dB       */
static float StepDb(int step)
{
    return (float)(step - VOLUME_MAX) * 3.0f;
}

void Sound_Init(void)
{
    Audio_SfxLoad("D:\\sfx\\sfx.bin", SND_COUNT);
    Sound_ApplyVolume();
}

void Sound_ApplyVolume(void)
{
    Audio_MusicVolume(g_music_volume <= 0 ? -100.0f : StepDb(g_music_volume));
}

static void Play(int id, float db, float pitch)
{
    if (g_sound_volume <= 0) return;
    Audio_SfxPlay(id, db + StepDb(g_sound_volume), pitch);
}

void Sound_Play(int id) { Play(id, 0.0f, 1.0f); }

void Sound_PlayVolume(int id, float db) { Play(id, db, 1.0f); }

/* A little pitch variation keeps repeated sounds from sounding mechanical  */
static float Vary(void) { return 0.94f + 0.12f * (float)Rnd(101) / 100.0f; }

void Sound_PlayAny(int first, int count)
{
    Play(first + Rnd(count), 0.0f, Vary());
}

void Sound_Listener(float x, float y, float z)
{
    s_ear[0] = x; s_ear[1] = y; s_ear[2] = z;
}

void Sound_PlayAt(int first, int count, float x, float y, float z, float pitch)
{
    float dx = x - s_ear[0], dy = y - s_ear[1], dz = z - s_ear[2];
    float d = sqrtf(dx * dx + dy * dy + dz * dz), db = 0.0f;
    if (d > HEAR_RANGE) return;
    if (d > FULL_VOLUME_RANGE) db = (FULL_VOLUME_RANGE - d) * DB_PER_BLOCK;
    Play(first + Rnd(count), db, pitch * Vary());
}

/* =========================================================================
   Materials
========================================================================= */

typedef struct {
    unsigned char step, steps, dig, digs, smash, place;
} Material;

static const Material s_earth = { SND_STEP_GRASS1, 3, SND_DIG_DIRT1, 2, SND_BREAK_DIRT, SND_PLACE_DIRT };
static const Material s_loose = { SND_STEP_SOFT1, 3, SND_DIG_DIRT1, 2, SND_BREAK_DIRT, SND_PLACE_DIRT };
static const Material s_wood  = { SND_STEP_WOOD1, 3, SND_DIG_WOOD1, 3, SND_BREAK_WOOD, SND_PLACE_WOOD };
static const Material s_stone = { SND_STEP_STONE1, 3, SND_DIG_STONE1, 3, SND_BREAK_STONE, SND_PLACE_STONE };
static const Material s_glass = { SND_STEP_STONE1, 3, SND_DIG_STONE1, 3, SND_BREAK_GLASS, SND_PLACE_STONE };

static const Material* MaterialOf(int w)
{
    w = block_kind(w);
    if (is_log(w)) return &s_wood;
    if (is_leaves(w)) return &s_earth;
    if (w == LANTERN || w == LANTERN_HANGING) return &s_glass;
    if (w >= RUG && w < RUG + 4) return &s_earth;
    if (is_slab(w) || is_stairs(w))
        switch (block_material(w))
        {
        case MATERIAL_PLANK: case MATERIAL_PINE: case MATERIAL_BIRCH: case MATERIAL_BOG:
            return &s_wood;
        case MATERIAL_THATCH: return &s_earth;
        default:              return &s_stone;
        }
    if (w >= PINE_PLANK && w <= TIMBER_FRAME) return &s_wood;
    if (w == REED_MAT || (w >= COBWEB && w < COBWEB + 4)) return &s_earth;
    if (w == CRYSTAL || (w >= POT && w <= VASE)) return &s_glass;
    if (w == BONES || w == CANDLES) return &s_wood;
    if (w == CHAIN) return &s_stone;
    if (is_shape(w) && w != CACTUS && !is_lily(w)) return &s_wood;
    switch (w)
    {
    case TORCH:
    case WOOD: case PLANK: case CHEST: case CHEST_LOOT: case WORKBENCH:
        return &s_wood;
    case CLAY: case MUD: case CACTUS: case LILY: case LILY_FLOWER:
        return &s_earth;
    case BOOKSHELF: case PANEL:
        return &s_wood;
    case HAY: case THATCH: case COMPOST:
    case GRASS: case DIRT: case LEAVES: case LEAVES_PLACED:
        return &s_earth;
    case SAND: case SNOW:
        return &s_loose;
    case GLASS:
        return &s_glass;
    }
    return is_plant(w) ? &s_earth : &s_stone;
}

void Sound_Step(int w)
{
    const Material* m = MaterialOf(w);
    Sound_PlayAny(m->step, m->steps);
}

void Sound_Dig(int w)
{
    const Material* m = MaterialOf(w);
    Sound_PlayAny(m->dig, m->digs);
}

void Sound_Break(int w) { Play(MaterialOf(w)->smash, 0.0f, Vary()); }
void Sound_Place(int w) { Play(MaterialOf(w)->place, 0.0f, Vary()); }
