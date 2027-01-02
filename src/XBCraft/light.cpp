/*---------------------------------------------------------------------------
    XbCraft - light.cpp
    Block lighting.  See light.h.
---------------------------------------------------------------------------*/

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <xtl.h>       /* DWORD */
#include "light.h"

#define START_ROWS    80
#define QUEUE_SIZE    65536             /* power of 2                       */
#define MAX_EMITTERS  4096

unsigned char g_lightCurve[61];

static unsigned char  s_pass[256];
static unsigned char  s_emit[256];
static unsigned char* s_blocks = NULL;
static unsigned char* s_light = NULL;
static int            s_rows = 0;
static int*           s_queue = NULL;
static unsigned int   s_head, s_tail;
static short          s_lowest[LIGHT_LAYER];    /* lowest y in direct sun   */
static int            s_emitters[MAX_EMITTERS];

static int Grow(int rows)
{
    size_t size = (size_t)((rows + 3) * LIGHT_LAYER);   /* floor, sky, and lid */
    unsigned char* b, * l;
    if (rows <= s_rows) return 1;
    b = (unsigned char*)malloc(size);
    l = (unsigned char*)malloc(size);
    if (!b || !l)
    {
        if (b) free(b);
        if (l) free(l);
        return 0;
    }
    if (s_blocks) free(s_blocks);
    if (s_light) free(s_light);
    s_blocks = b;
    s_light = l;
    s_rows = rows;
    return 1;
}

int Light_Init(void)
{
    int i;
    for (i = 0; i <= 60; i++)
    {
        /* Each level is 13 percent darker than the one above it            */
        float v = powf(0.87f, 15.0f - (float)i * 0.25f);
        g_lightCurve[i] = (unsigned char)(v * 255.0f + 0.5f);
    }
    s_queue = (int*)malloc(QUEUE_SIZE * sizeof(int));
    return s_queue && Grow(START_ROWS);
}

void Light_Shutdown(void)
{
    if (s_queue) free(s_queue);
    if (s_blocks) free(s_blocks);
    if (s_light) free(s_light);
    s_queue = NULL;
    s_blocks = s_light = NULL;
    s_rows = 0;
}

void Light_SetBlock(int w, int pass, int emit)
{
    s_pass[w] = (unsigned char)pass;
    s_emit[w] = (unsigned char)emit;
}

unsigned char* Light_Region(int rows)
{
    return Grow(rows) ? s_blocks : NULL;
}

static void Push(int i)
{
    /* The frontier of a flood is far smaller than the queue.  If it ever
       were not, light would end early instead of corrupting memory.        */
    if (s_tail - s_head >= QUEUE_SIZE) return;
    s_queue[s_tail++ & (QUEUE_SIZE - 1)] = i;
}

static const int s_step[6] =
{
    -LIGHT_SIDE, LIGHT_SIDE, LIGHT_LAYER, -LIGHT_LAYER, -1, 1
};

static void FloodSun(void)
{
    while (s_head != s_tail)
    {
        int i = s_queue[s_head++ & (QUEUE_SIZE - 1)];
        int next = (s_light[i] & 0xF0) - 0x10;
        int k;
        if (next <= 0) continue;
        for (k = 0; k < 6; k++)
        {
            unsigned char* p = s_light + i + s_step[k];
            if (*p == LIGHT_SOLID || (*p & 0xF0) >= next) continue;
            *p = (unsigned char)((*p & 0x0F) | next);
            if (s_pass[s_blocks[i + s_step[k]]] != PASS_DIM) Push(i + s_step[k]);
        }
    }
}

static void FloodTorch(void)
{
    while (s_head != s_tail)
    {
        int i = s_queue[s_head++ & (QUEUE_SIZE - 1)];
        int next = (s_light[i] & 0x0F) - 1;
        int k;
        if (next <= 0) continue;
        for (k = 0; k < 6; k++)
        {
            unsigned char* p = s_light + i + s_step[k];
            if (*p == LIGHT_SOLID || (*p & 0x0F) >= next) continue;
            *p = (unsigned char)((*p & 0xF0) | next);
            if (s_pass[s_blocks[i + s_step[k]]] != PASS_DIM) Push(i + s_step[k]);
        }
    }
}

const unsigned char* Light_Bake(int rows, int solid)
{
    /* 1 while the sun still reaches this far down.  As DWORDs, so that the
       scan can test four columns at once.                                  */
    static DWORD open_words[LIGHT_LAYER / 4];
    unsigned char* open = (unsigned char*)open_words;
    int y, i, x, z, k, n_emit = 0;

    /* Floor below the world, open sky above the region                     */
    memset(s_light, LIGHT_SOLID, LIGHT_LAYER);
    memset(s_light + (solid + 1) * LIGHT_LAYER, LIGHT_SKY,
        (size_t)((rows + 1 - solid) * LIGHT_LAYER));
    memset(open, 1, LIGHT_LAYER);
    memset(s_lowest, 0, sizeof(s_lowest));

    /* Direct sun, straight down, one layer at a time                       */
    for (y = solid - 1; y >= 0; y--)
    {
        const unsigned char* b = s_blocks + (y + 1) * LIGHT_LAYER;
        unsigned char* l = s_light + (y + 1) * LIGHT_LAYER;
        int g;
        for (g = 0; g < LIGHT_LAYER / 4; g++, b += 4, l += 4)
        {
            /* Most groups are all air or all rock.  Handle them as one     */
            DWORD four = *(const DWORD*)b;
            DWORD sky = open_words[g];
            if (four == 0)
            {
                *(DWORD*)l = sky * LIGHT_SKY;       /* 1 per open column    */
                continue;
            }
            if (sky == 0 && four == (four & 0xFF) * 0x01010101u &&
                s_pass[four & 0xFF] == PASS_NONE && !s_emit[four & 0xFF])
            {
                *(DWORD*)l = 0xFFFFFFFFu;
                continue;
            }
            for (k = 0; k < 4; k++)
            {
                int w = b[k];
                int pass = s_pass[w];
                i = g * 4 + k;
                if (pass == PASS_NONE) l[k] = LIGHT_SOLID;
                else l[k] = (open[i] && pass != PASS_DIFFUSE) ? LIGHT_SKY : 0;
                if (pass != PASS_ALL && open[i])
                {
                    open[i] = 0;
                    s_lowest[i] = (short)(y + 1);
                }
                if (s_emit[w] && n_emit < MAX_EMITTERS)
                    s_emitters[n_emit++] = (y + 1) * LIGHT_LAYER + i;
            }
        }
    }

    /* Wall off the outermost ring, so that the flood stays in the buffer.
       Light that would cross it cannot reach the chunk.                    */
    for (y = 0; y <= rows; y++)
    {
        unsigned char* l = s_light + (y + 1) * LIGHT_LAYER;
        memset(l, LIGHT_SOLID, LIGHT_SIDE);
        memset(l + LIGHT_LAYER - LIGHT_SIDE, LIGHT_SOLID, LIGHT_SIDE);
        for (x = 0; x < LIGHT_SIDE; x++)
        {
            l[x * LIGHT_SIDE] = LIGHT_SOLID;
            l[x * LIGHT_SIDE + LIGHT_SIDE - 1] = LIGHT_SOLID;
        }
    }

    /* A lid, or light from a lamp on the highest block leaves the buffer     */
    memset(s_light + (rows + 2) * LIGHT_LAYER, LIGHT_SOLID, LIGHT_LAYER);

    /* Spread sunlight.  Only sunlit cells next to a shaded cell matter: the
       ones beside a taller column, and the one above leaves.               */
    s_head = s_tail = 0;
    for (x = 1; x < LIGHT_SIDE - 1; x++)
    {
        for (z = 1; z < LIGHT_SIDE - 1; z++)
        {
            static const int side[4] = { -LIGHT_SIDE, LIGHT_SIDE, -1, 1 };
            int col = x * LIGHT_SIDE + z;
            int low = s_lowest[col];
            int high = low;             /* seed from low to high - 1        */
            for (k = 0; k < 4; k++)
                if (s_lowest[col + side[k]] > high) high = s_lowest[col + side[k]];
            if (high == low && low > 0 &&
                s_light[low * LIGHT_LAYER + col] != LIGHT_SOLID) high = low + 1;
            for (y = low; y < high; y++) Push((y + 1) * LIGHT_LAYER + col);
        }
    }
    FloodSun();

    /* Torches.  Solid emitters, such as a furnace, light their neighbours  */
    s_head = s_tail = 0;
    for (k = 0; k < n_emit; k++)
    {
        int e, j;
        i = s_emitters[k];
        x = (i % LIGHT_LAYER) / LIGHT_SIDE;
        z = i % LIGHT_SIDE;
        if (x < 1 || z < 1 || x > LIGHT_SIDE - 2 || z > LIGHT_SIDE - 2) continue;
        e = s_emit[s_blocks[i]];
        if (s_light[i] != LIGHT_SOLID)
        {
            if ((s_light[i] & 0x0F) >= e) continue;
            s_light[i] = (unsigned char)((s_light[i] & 0xF0) | e);
            Push(i);
            continue;
        }
        for (j = 0; j < 6; j++)
        {
            unsigned char* p = s_light + i + s_step[j];
            if (*p == LIGHT_SOLID || (*p & 0x0F) >= e - 1) continue;
            *p = (unsigned char)((*p & 0xF0) | (e - 1));
            Push(i + s_step[j]);
        }
    }
    FloodTorch();
    return s_light;
}
