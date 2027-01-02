/*---------------------------------------------------------------------------
    XbCraft - chunks.cpp
    Chunk streaming, mesh building, the block atlas, and world draw calls.

    Streaming
        Chunks live in a 16x16 table indexed by the low bits of (p,q), so
        lookup is O(1).  Each frame, Chunks_Update() spends up to
        STREAM_BUDGET_MS generating terrain and building meshes, nearest
        chunk first.  Chunks that the player edits are rebuilt in the same
        frame, outside the budget.

    Tiers
        Unpacked  80 KB array.  Chunks near the player, and chunks that are
                  waiting to be meshed.
        Packed    RLE in RAM, 5 to 15 KB.  Chunks that are only looked at.
                  Any block access unpacks them again.
        On disk   Edited chunks outside the delete radius.  Chunks that were
                  never edited are regenerated instead.
        Disk access happens on the loader thread (stream.h).

    Meshing
        A chunk is meshed only when its eight neighbours are loaded.  Their
        blocks decide which edge faces are visible and how light falls into
        the chunk.  The mesher copies all blocks within 15 blocks of the
        chunk into one region, bakes the light (light.h), and emits visible
        faces as quads.  Corner colours average the light of the cells around
        the corner, which gives soft shadows.

    Chunks next to the player get a fine mesh.  All others get a coarse one,
    which needs less than half of the vertex memory:
        - no faces that sunlight never reaches, such as caves.  main.cpp hides
          the edge in darkness
        - no faces between two blocks of leaves
        - every other tuft of grass
        - one quad for up to MERGE_MAX evenly lit blocks of ground or water.
          The texture is stretched, which does not show from 32 blocks away

    Each chunk has one vertex buffer with four ranges:
        opaque   alpha test off, backface culling on
        cutout   glass and leaves: alpha test on, backface culling on
        plants   alpha test on, culling off
        water    blended, drawn last, after mobs and dropped items
    Doors, fences, and other small blocks (shape.h) are in the opaque and
    cutout ranges.

    Matrix note:
      matrix.cpp stores column-major matrices for column vectors.  D3D8
      reads row-major matrices for row vectors.  The two layouts are the
      same in memory, so no transpose is needed.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "lodepng.h"

#include "chunks.h"
#include "config.h"
#include "game.h"
#include "render.h"
#include "cube.h"
#include "fire.h"
#include "mob.h"
#include "item.h"
#include "grid.h"
#include "matrix.h"
#include "util.h"
#include "world.h"
#include "db.h"
#include "chunkcache.h"
#include "atlas_png.h"
#include "voxel.h"
#include "shape.h"
#include "trace.h"
#include "light.h"

/* Runtime feature toggles -- defined in main.cpp                         */
extern int g_show_plants;
extern int g_show_trees;
extern int g_show_clouds;

/* =========================================================================
   Constants
========================================================================= */

/* Staging buffer: opaque quads grow up from the start, cutout quads grow
   down from the end.  Plants have their own buffer.                      */
#define STAGE_MAX_QUADS   16384
#define PLANT_MAX_QUADS    3072     /* plants grow up, water grows down   */
#define QUAD_FLOATS       (4 * CRAFT_VERT_FLOATS)

/* Mesher classes                                                         */
#define CLASS_AIR     0
#define CLASS_OPAQUE  1
#define CLASS_CUTOUT  2
#define CLASS_PLANT   3
#define CLASS_SHAPE   4     /* boxes from shape.cpp                        */
#define CLASS_WATER   5
#define ID_FLOOR      255   /* opaque filler under the world              */

#define GEN_COLUMNS_PER_STEP  2

#define KEEP_RADIUS    2        /* chunks this close stay unpacked          */
#define UNPACKED_SOFT  30       /* above this, packing goes before loading  */
#define LIGHT_RADIUS   1        /* chunks this close keep their light       */
#define FINE_RADIUS    1        /* chunks this close get a fine mesh        */
#define MERGE_MAX      4        /* blocks in one quad of a coarse mesh      */

/* =========================================================================
   Chunk struct
========================================================================= */

typedef struct {
    int  p, q;      /* chunk grid coordinates                              */
    int  active;    /* 1 = slot in use                                     */
    int  gen_x;     /* next local column to generate; CHUNK_SIZE = ready   */
    int  dirty;     /* 1 = mesh is out of date                             */
    int  urgent;    /* 1 = rebuild this frame (player edit)                */
    int  modified;  /* 1 = blocks differ from what is on disk              */
    int  edited;    /* 1 = blocks differ from what was generated           */
    int  top;       /* one past the highest row, valid in every tier       */
    BlockGrid grid; /* grid.data is NULL while packed or loading           */
    unsigned char* packed;
    int  packed_size;
    CCRead* read;   /* load in progress                                    */
    unsigned char* light;   /* baked light, near chunks only; same layout
                               as grid.data, light_rows layers             */
    int  light_rows;
    IDirect3DVertexBuffer8* vb;
    int  n_opaque, n_cutout, n_plant, n_water;      /* vertex counts       */
    int  fine;      /* 1 = the mesh has every detail                       */
    int  spare;     /* quads that only the fine mesh has                   */
    int  lost;      /* 1 = on disk, but it could not be read               */
} Chunk;

#define CHUNK_READY(c) ((c)->gen_x >= CHUNK_SIZE)

/* =========================================================================
   Module state
========================================================================= */

static Chunk              s_chunks[CHUNK_TABLE][CHUNK_TABLE];
static Chunk* s_list = &s_chunks[0][0];
#define CHUNK_SLOTS (CHUNK_TABLE * CHUNK_TABLE)

static int s_lost = 0;              /* for the message to the player       */
static IDirect3DTexture8* s_pAtlas = NULL;
static int s_generation = WORLD_GEN_LATEST;
static float* s_stage = NULL;           /* STAGE_MAX_QUADS                 */
static float* s_plant_stage = NULL;     /* PLANT_MAX_QUADS                 */
static unsigned char s_class[256];      /* block id -> CLASS_*             */
static int   s_corner_step[6][4][2];    /* region steps to the two cells
                                           beside each face corner         */
static int   s_face_step[6];            /* region step out of each face    */
static int   s_discarding_chunks = 0;
static int   s_survival_world = 0;      /* layers and ore under the surface */
static int   s_dropped_quads = 0;       /* quads lost to a full stage      */
static ChunkStats s_stats;
static int   s_world_on = 0;            /* a world is loaded               */
static int   s_pp = 0, s_pq = 0;        /* chunk the player is in          */
static int   s_render_r = VIEW_DIST_DEFAULT;

/* =========================================================================
   Internal helpers
========================================================================= */

/* Integer floor division -- correct for negative chunk coordinates */
static int floordiv(int n, int d)
{
    return n / d - (n % d != 0 && (n ^ d) < 0);
}

/* World X or Z to chunk coordinate */
static int chunked(int v)
{
    return floordiv(v, CHUNK_SIZE);
}

/* Chebyshev distance between two chunk positions */
static int chunk_dist(int p1, int q1, int p2, int q2)
{
    int dp = ABS(p1 - p2);
    int dq = ABS(q1 - q2);
    return dp > dq ? dp : dq;
}

#define CHUNK_SLOT(p, q) \
    (&s_chunks[(p) & (CHUNK_TABLE - 1)][(q) & (CHUNK_TABLE - 1)])

/* Active chunk at (p,q), which may still be generating */
static Chunk* Chunk_Find(int p, int q)
{
    Chunk* c = CHUNK_SLOT(p, q);
    return (c->active && c->p == p && c->q == q) ? c : NULL;
}

/* Active chunk at (p,q) with all of its blocks, or NULL */
static Chunk* Chunk_FindReady(int p, int q)
{
    Chunk* c = Chunk_Find(p, q);
    return (c && CHUNK_READY(c)) ? c : NULL;
}

/* Make sure that the blocks are unpacked.  Returns 0 if that failed.      */
static int Chunk_Unpack(Chunk* c)
{
    if (c->grid.data) return 1;
    if (!c->packed) return 0;
    if (!grid_alloc(&c->grid, c->p * CHUNK_SIZE, c->q * CHUNK_SIZE)) return 0;
    if (!ChunkCache_Unpack(c->packed, c->packed_size, &c->grid))
    {
        grid_free(&c->grid);
        return 0;
    }
    free(c->packed);
    c->packed = NULL;
    return 1;
}

static int Chunk_Pack(Chunk* c)
{
    c->packed = ChunkCache_Pack(&c->grid, &c->packed_size);
    if (!c->packed) return 0;
    grid_free(&c->grid);
    return 1;
}

/* Ready chunk at (p,q) with its blocks unpacked, or NULL */
static Chunk* Chunk_FindBlocks(int p, int q)
{
    Chunk* c = Chunk_FindReady(p, q);
    return (c && Chunk_Unpack(c)) ? c : NULL;
}

/* Queue a modified chunk for writing */
static void Chunk_Store(Chunk* c)
{
    unsigned char* data;
    int size;

    if (!c->modified || !CHUNK_READY(c)) return;
    /* What is shown is new terrain.  It must not replace what was built.   */
    if (c->lost) { c->modified = 0; return; }
    if (c->packed)
    {
        if (ChunkCache_Write(c->p, c->q, c->packed, c->packed_size))
            c->modified = 0;
        return;
    }
    data = ChunkCache_Pack(&c->grid, &size);
    if (!data) return;
    if (ChunkCache_Write(c->p, c->q, data, size)) c->modified = 0;
    free(data);
}

/* Save edits, release resources, and zero the slot.  Saving is suppressed
   for New Game, where old chunks must not end up in the new chunks.dat.   */
static void Chunk_Free(Chunk* c)
{
    if (!s_discarding_chunks) Chunk_Store(c);
    if (c->read) ChunkCache_CancelRead(c->read);
    if (c->vb) c->vb->Release();
    if (c->packed) free(c->packed);
    if (c->light) free(c->light);
    grid_free(&c->grid);
    memset(c, 0, sizeof(Chunk));
}

/* =========================================================================
   Block queries
========================================================================= */

/* 1 if the settings menu has turned this block type off.  Hidden blocks are
   not drawn, not solid, and cannot be targeted.  Survival needs wood and
   apples, so it always shows trees and plants.                            */
int Chunks_IsHidden(int w)
{
    if (w == CLOUD) return !g_show_clouds;
    if (g_game_mode == MODE_SURVIVAL) return 0;
    if (is_log(w) || (is_leaves(w) && w != LEAVES_PLACED)) return !g_show_trees;
    if (is_wild(w)) return !g_show_plants;
    return 0;
}

int Chunks_GetBlock(int x, int y, int z)
{
    Chunk* c = Chunk_FindBlocks(chunked(x), chunked(z));
    return c ? grid_get(&c->grid, x, y, z) : 0;
}

int Chunks_IsLoaded(int x, int z)
{
    return Chunk_FindReady(chunked(x), chunked(z)) != NULL;
}

int Chunks_CavesMissing(int p, int q)
{
    Chunk* c = Chunk_Find(p, q);
    return !c || (c->spare && !c->fine);
}

int Chunks_HighestBlock(int x, int z)
{
    Chunk* c = Chunk_FindBlocks(chunked(x), chunked(z));
    int y;
    if (!c) return WORLD_Y_MIN;
    for (y = c->grid.top - 1; y >= WORLD_Y_MIN; y--)
    {
        int w = grid_get(&c->grid, x, y, z);
        if (is_obstacle(w) && !Chunks_IsHidden(w))
            return y;
    }
    return WORLD_Y_MIN;
}

/* =========================================================================
   Mesh building
========================================================================= */

/* Blocks whose own texture is always fully lit */
static unsigned char s_glow[256];
static unsigned short s_kind[256];     /* class, pass, and light of a code  */

/* What block id w means for the mesher and for the light.  code is the byte
   that stands for it in the light region.                                 */
static void SetClass(int code, int w)
{
    int c = CLASS_OPAQUE, pass, emit;
    if (w == EMPTY || Chunks_IsHidden(w)) c = CLASS_AIR;
    else if (is_plant(w))                 c = CLASS_PLANT;
    else if (is_shape(w))                 c = CLASS_SHAPE;
    else if (is_water(w))                 c = CLASS_WATER;
    else if (is_transparent(w))           c = CLASS_CUTOUT;
    s_class[code] = (unsigned char)c;

    /* Clouds do not cast shadows; the sun would flicker as you walk        */
    pass = (c == CLASS_OPAQUE && w != CLOUD) ? PASS_NONE :
        is_slab(w) || is_stairs(w) ? PASS_DIM :
        ((is_leaves(w) || is_water(w)) && c != CLASS_AIR) ?
        PASS_DIFFUSE : PASS_ALL;
    emit = (w == TORCH || w == LANTERN || w == LANTERN_HANGING || w == CAMPFIRE) ? 14 :
        w == CAMPFIRE_LOW ? 7 :
        w == LUMINITE_BRICK || w == CANDLES ? 12 : w == CRYSTAL ? 10 :
        w >= FURNACE_LIT && w < FURNACE_LIT + 4 ? 12 : w == GLOWCAP || w == BLACK_RUNES ? 7 :
        w == LUMINITE_ORE || w == WOKEN_DOOR || (w >= WOKEN_FACE && w < WOKEN_FACE + 4) ? 6 : 0;
    Light_SetBlock(code, pass, emit);
    s_kind[code] = (unsigned short)(c | pass << 4 | emit << 8);
    s_glow[code] = (unsigned char)is_glowing(w);
}

/* Ids of the bytes in the light region.  Its nine chunks each have a table of
   wide ids of their own, and FillRegion() merges these.  Together they can
   have more kinds than there are codes.  The chunk that is meshed goes first,
   so all of its blocks have a code.  What is left of the codes, and a few
   bytes that are items and never in the world, goes to its neighbours.
   After that, a neighbour's block takes the code of one that looks the same
   from the next chunk: see SameFromOutside().                              */
static unsigned short s_region[256];
#define REGION_ID(b)  ((int)s_region[b])
#define REGION_CODES  (WIDE_SLOTS + HOME_LIMIT - ITEM_SHEARS)
#define REGION_CODE(k) ((k) < WIDE_SLOTS ? WIDE_CODE + (k) : ITEM_SHEARS + (k) - WIDE_SLOTS)

/* 1 if block w can use this code outside of the chunk that is meshed.  There
   it only hides faces, holds or gives light, and joins a fence or a table.  */
static int SameFromOutside(int code, int kind, int w)
{
    int other = s_region[code];
    return s_kind[code] == kind && !is_lattice(w) && !is_lattice(other) &&
        !Shape_Links(FENCE, w) == !Shape_Links(FENCE, other) &&
        !Shape_Links(TABLE, w) == !Shape_Links(TABLE, other);
}

/* Code in the region for wide block w.  used is how many codes are taken.   */
static int RegionCode(int w, int* used)
{
    int i, kind;
    for (i = 0; i < *used; i++) if (s_region[REGION_CODE(i)] == w) return REGION_CODE(i);
    if (*used < WIDE_SLOTS)
    {
        i = REGION_CODE(*used);         /* a macro: no ++ inside            */
        (*used)++;
        s_region[i] = (unsigned short)w;
        SetClass(i, w);
        return i;
    }
    /* Code 0 is air, and never used for a block.  Look at w with it          */
    SetClass(0, w);
    kind = s_kind[0];
    SetClass(0, EMPTY);
    for (i = 1; i < ID_FLOOR; i++)
    {
        if (i >= ITEM_SHEARS && i < HOME_LIMIT && i >= REGION_CODE(*used)) continue;
        if (SameFromOutside(i, kind, w)) return i;
    }
    if (*used < REGION_CODES)
    {
        i = REGION_CODE(*used);         /* a macro: no ++ inside            */
        (*used)++;
        s_region[i] = (unsigned short)w;
        SetClass(i, w);
        return i;
    }
    s_dropped_quads++;                  /* no set of blocks gets here       */
    return STONE;
}

static void SetupClasses(void)
{
    int w;
    for (w = 0; w < 256; w++)
    {
        s_region[w] = (unsigned short)(IS_WIDE_CODE(w) ? EMPTY : w);
        SetClass(w, s_region[w]);
    }
    s_class[ID_FLOOR] = CLASS_OPAQUE;

    /* The cells that touch a face corner, as steps in the light region     */
    {
        static const int axis[3] = { LIGHT_SIDE, LIGHT_LAYER, 1 };
        int f, k;
        for (f = 0; f < 6; f++)
        {
            int n = (f < 2) ? 0 : (f < 4) ? 1 : 2;      /* normal axis      */
            int a = (n + 1) % 3, b = (n + 2) % 3;
            s_face_step[f] = cube_corner(f, 0)[n] * axis[n];
            for (k = 0; k < 4; k++)
            {
                s_corner_step[f][k][0] = cube_corner(f, k)[a] * axis[a];
                s_corner_step[f][k][1] = cube_corner(f, k)[b] * axis[b];
            }
        }
    }
}

/* 1 if all eight chunks around (p,q) have their blocks */
static int NeighboursReady(int p, int q)
{
    int dp, dq;
    for (dp = -1; dp <= 1; dp++)
        for (dq = -1; dq <= 1; dq++)
            if (!Chunk_FindReady(p + dp, q + dq)) return 0;
    return 1;
}

/* Copy the blocks of a chunk and its surroundings into the light region.
   Returns the number of rows, or 0 if blocks or memory are missing.       */
static int FillRegion(const Chunk* c, unsigned char** region, int* solid)
{
    static const int from[3] = { CHUNK_SIZE - LIGHT_PAD, 0, 0 };
    static const int count[3] = { LIGHT_PAD, CHUNK_SIZE, LIGHT_PAD };
    static const int to[3] = { -LIGHT_PAD, 0, CHUNK_SIZE };
    Chunk* nb[3][3];
    unsigned char* r;
    int a, b, x, y, rows = 1;

    *solid = 0;
    for (a = 0; a < 3; a++)
        for (b = 0; b < 3; b++)
        {
            nb[a][b] = Chunk_FindBlocks(c->p + a - 1, c->q + b - 1);
            if (!nb[a][b]) return 0;
            if (nb[a][b]->grid.top > rows) rows = nb[a][b]->grid.top;
            if (nb[a][b]->grid.solid > *solid) *solid = nb[a][b]->grid.solid;
        }
    r = Light_Region(rows);
    if (!r) return 0;

    memset(r, ID_FLOOR, LIGHT_LAYER);
    memset(r + LIGHT_LAYER, 0, (size_t)((rows + 1) * LIGHT_LAYER));
    for (a = 0; a < 3; a++)
        for (b = 0; b < 3; b++)
        {
            const BlockGrid* g = &nb[a][b]->grid;
            for (y = 0; y < g->top; y++)
                for (x = 0; x < count[a]; x++)
                    memcpy(r + LIGHT_IDX(y, to[a] + x, to[b]),
                        g->data + y * GRID_LAYER + (from[a] + x) * CHUNK_SIZE +
                        from[b], (size_t)count[b]);
        }
    /* Wide blocks: from the codes of each chunk to those of the region     */
    {
        int n, used = 0;
        for (n = 0; n < 9; n++)
        {
            /* The middle one first                                         */
            static const unsigned char order[9] = { 4, 0, 1, 2, 3, 5, 6, 7, 8 };
            const BlockGrid* g;
            unsigned char code[WIDE_SLOTS];
            int same = 1, i, z;
            a = order[n] / 3;
            b = order[n] % 3;
            g = &nb[a][b]->grid;
            if (!g->wides) continue;
            for (i = 0; i < g->wides; i++)
            {
                code[i] = (unsigned char)RegionCode(g->wide[i], &used);
                if (code[i] != WIDE_CODE + i) same = 0;
            }
            if (same) continue;
            for (y = 0; y < g->top; y++)
                for (x = 0; x < count[a]; x++)
                {
                    unsigned char* row = r + LIGHT_IDX(y, to[a] + x, to[b]);
                    for (z = 0; z < count[b]; z++)
                        if (IS_WIDE_CODE(row[z])) row[z] = code[row[z] - WIDE_CODE];
                }
        }
    }
    *region = r;
    return rows;
}

/* Keep the light of a nearby chunk for Chunks_Light() */
static void KeepLight(Chunk* c, const unsigned char* light, int rows)
{
    int x, y;
    if (c->light && c->light_rows != rows) { free(c->light); c->light = NULL; }
    if (!c->light) c->light = (unsigned char*)malloc((size_t)(rows * GRID_LAYER));
    if (!c->light) return;
    c->light_rows = rows;
    for (y = 0; y < rows; y++)
        for (x = 0; x < CHUNK_SIZE; x++)
            memcpy(c->light + y * GRID_LAYER + x * CHUNK_SIZE,
                light + LIGHT_IDX(y, x, 0), CHUNK_SIZE);
}

/* Sun and torch brightness (0 to 255 each) to a vertex colour */
static DWORD LightColor(int sun, int torch)
{
#if LIGHT_COMBINER
    return ((DWORD)torch << 24) | ((DWORD)sun << 16) | ((DWORD)sun << 8) | (DWORD)sun;
#else
    if (torch > sun) sun = torch;
    return 0xFF000000 | ((DWORD)sun << 16) | ((DWORD)sun << 8) | (DWORD)sun;
#endif
}

/* A coarse mesh leaves out what neither the sun nor a strong light reaches.
   Crystals, torches, and the walls next to them have to show from afar: without
   their faces there would be a hole.  The weak light of glowcaps and ore does
   not count, because caves are full of it, and it would cost 5 MB.         */
#define LIGHT_FAR    8
#define TOO_DARK(l)  (!((l) >> 4) && ((l) & 15) < LIGHT_FAR)

#define LIGHT_MIN  8        /* so that unlit caves are not pure black       */

/* 1 if four cells in a row, and everything around them, are solid, so that
   no face can be visible.  l points at the light of the first cell.       */
static int Buried(const unsigned char* l)
{
#define WORD_AT(step) (*(const DWORD*)(l + (step)))
    return (WORD_AT(0) & WORD_AT(-LIGHT_LAYER) & WORD_AT(LIGHT_LAYER) &
        WORD_AT(-LIGHT_SIDE) & WORD_AT(LIGHT_SIDE) &
        WORD_AT(-1) & WORD_AT(1)) == 0xFFFFFFFFu;
#undef WORD_AT
}

/* Vertex colours for the four corners of one face.  cell is the light of the
   cell in front of the face.                                              */
static void FaceColors(const unsigned char* cell, int face, int shade, DWORD* out)
{
    /* Corner darkening by the number of open cells around it              */
    static const int open_mul[5] = { 0, 120, 165, 210, 256 };
    int k;

    /* Faces in the open are all in full sun                               */
    {
        int a = s_corner_step[face][0][0], b = s_corner_step[face][0][1];
        if ((cell[0] & cell[a] & cell[-a] & cell[b] & cell[-b] &
            cell[a + b] & cell[a - b] & cell[b - a] & cell[-a - b]) == LIGHT_SKY &&
            (cell[0] | cell[a] | cell[-a] | cell[b] | cell[-b] |
            cell[a + b] | cell[a - b] | cell[b - a] | cell[-a - b]) == LIGHT_SKY)
        {
            out[0] = out[1] = out[2] = out[3] = LightColor(shade, LIGHT_MIN);
            return;
        }
    }

    for (k = 0; k < 4; k++)
    {
        int a = s_corner_step[face][k][0], b = s_corner_step[face][k][1];
        int l0 = cell[0], l1 = cell[a], l2 = cell[b], l3 = cell[a + b];
        int sun = l0 >> 4, torch = l0 & 15, n = 1, mul;

        if (l1 != LIGHT_SOLID) { sun += l1 >> 4; torch += l1 & 15; n++; }
        if (l2 != LIGHT_SOLID) { sun += l2 >> 4; torch += l2 & 15; n++; }
        /* A cell behind two solid ones does not touch the corner          */
        if (l3 != LIGHT_SOLID && (l1 != LIGHT_SOLID || l2 != LIGHT_SOLID))
        {
            sun += l3 >> 4; torch += l3 & 15; n++;
        }
        mul = open_mul[n] * shade;
        sun = (g_lightCurve[sun * 4 / n] * mul) >> 16;
        torch = torch ? (g_lightCurve[torch * 4 / n] * mul) >> 16 : 0;
        if (torch < LIGHT_MIN) torch = LIGHT_MIN;
        out[k] = LightColor(sun, torch);
    }
}

/* Torches on a wall lean against it.  b points at the torch in the region. */
static void PlaceTorch(const unsigned char* b, float* x, float* y, float* z)
{
    if (s_class[b[-LIGHT_LAYER]] == CLASS_OPAQUE) return;
    *y += 0.15f;
    if (s_class[b[-LIGHT_SIDE]] == CLASS_OPAQUE)     *x -= 0.38f;
    else if (s_class[b[LIGHT_SIDE]] == CLASS_OPAQUE) *x += 0.38f;
    else if (s_class[b[-1]] == CLASS_OPAQUE)         *z -= 0.38f;
    else if (s_class[b[1]] == CLASS_OPAQUE)          *z += 0.38f;
}

/* Flat light on one face of a block that is not a full cube                */
static DWORD CellColor(int l, int shade)
{
    int sun, torch;
    if (l == LIGHT_SOLID) l = 0;
    sun = g_lightCurve[(l >> 4) * 4] * shade / 255;
    torch = (l & 15) ? g_lightCurve[(l & 15) * 4] * shade / 255 : 0;
    return LightColor(sun, torch < LIGHT_MIN ? LIGHT_MIN : torch);
}

/* Returns the number of quads */
static int MeshShape(const unsigned char* b, const unsigned char* l, int raw, int w,
    float x, float y, float z, float* out)
{
    ShapeBox box[SHAPE_MAX];
    DWORD    colors[6];
    int      joins = 0, i, k, n, quads = 0;

    if (w == FENCE || w == TABLE)
        joins = (Shape_Links(w, REGION_ID(b[-LIGHT_SIDE])) ? 1 : 0) |
            (Shape_Links(w, REGION_ID(b[LIGHT_SIDE])) ? 2 : 0) |
            (Shape_Links(w, REGION_ID(b[-1])) ? 4 : 0) | (Shape_Links(w, REGION_ID(b[1])) ? 8 : 0);
    for (i = 0; i < 6; i++)
    {
        /* Slabs and stairs part two rooms: each face has the light of the
           side that it looks at                                            */
        int light = *l;
        if ((is_slab(w) || is_stairs(w)) && l[s_face_step[i]] != LIGHT_SOLID)
            light = l[s_face_step[i]];
        colors[i] = s_glow[raw] ? LightColor(0, cube_shade(i, w) / 2 + 128) :
            CellColor(light, cube_shade(i, w));
    }
    n = Shape_Boxes(w, joins, box);
    for (k = 0; k < n; k++)
    {
        /* Leave out what lies flat against a solid neighbour               */
        static const unsigned char axis[6] = { 0, 0, 1, 1, 2, 2 };
        static const unsigned char edge[6] = { 0, 16, 16, 0, 0, 16 };
        for (i = 0; i < 6; i++)
            if ((edge[i] ? box[k].hi : box[k].lo)[axis[i]] == edge[i] &&
                s_class[b[s_face_step[i]]] == CLASS_OPAQUE)
                box[k].faces &= (unsigned char)~(1 << i);
        quads += make_box(out + quads * QUAD_FLOATS, box[k].faces, x, y, z,
            box[k].lo, box[k].hi, box[k].tile, colors) / 4;
    }
    return quads;
}

/* Height of a water surface in sixteenths */
static int WaterHeight(int w, int above)
{
    if (is_water(above)) return 16;
    return 14 - 2 * (w - WATER);
}

static int MeshWater(const unsigned char* b, const unsigned char* l, int w,
    float x, float y, float z, float* out)
{
    static const unsigned short tile[6] = { 72, 72, 72, 72, 72, 72 };
    unsigned char lo[3] = { 0, 0, 0 }, hi[3] = { 16, 16, 16 };
    DWORD colors[6];
    int   h = WaterHeight(w, b[LIGHT_LAYER]), i, quads = 0;

    for (i = 0; i < 6; i++)
    {
        int step = s_face_step[i], nb = b[step], from = 0;
        int cls = s_class[nb];
        if (cls == CLASS_OPAQUE && !(i == 2 && h < 16)) continue;
        if (cls == CLASS_WATER)
        {
            /* Show the step down to shallower water */
            if (i == 2 || i == 3) continue;
            from = WaterHeight(nb, b[step + LIGHT_LAYER]);
            if (from >= h) continue;
        }
        lo[1] = (unsigned char)from;
        hi[1] = (unsigned char)h;
        colors[i] = CellColor(l[i == 2 && cls != CLASS_OPAQUE ? step : 0],
            i == 2 ? 255 : 210);
        quads += make_box(out + quads * QUAD_FLOATS, 1 << i, x, y, z, lo, hi,
            tile, colors) / 4;
    }
    return quads;
}

/* Make a level quad one block longer in Z.  end is where it ends now.       */
static void Stretch(float* quad, float end)
{
    int k;
    for (k = 0; k < 4; k++, quad += CRAFT_VERT_FLOATS)
        if (quad[2] > end - 0.25f) quad[2] += 1.0f;
}

/* Returns 0 if a neighbour or memory is missing, in which case nothing
   changes.                                                                */
static int Chunk_Rebuild(Chunk* c)
{
    unsigned char* region;
    const unsigned char* light;
    int    top, rows, solid;
    int    bx = c->p * CHUNK_SIZE;
    int    bz = c->q * CHUNK_SIZE;
    int    n_opaque = 0, n_cutout = 0, n_plant = 0, n_water = 0;   /* quads */
    int    x, y, z, spare = 0;
    int    fine = chunk_dist(c->p, c->q, s_pp, s_pq) <= FINE_RADIUS;

    if (!NeighboursReady(c->p, c->q)) return 0;
    rows = FillRegion(c, &region, &solid);
    if (!rows) return 0;
    light = Light_Bake(rows, solid);
    if (chunk_dist(c->p, c->q, s_pp, s_pq) <= LIGHT_RADIUS)
        KeepLight(c, light, rows);
    top = c->grid.top;
    c->top = top;

    for (y = 0; y < top; y++)
    {
        for (x = 0; x < CHUNK_SIZE; x++)
        {
            const unsigned char* b = region + LIGHT_IDX(y, x, 0);
            int    run_w = EMPTY, run_z = -2, run_n = 0;    /* merged ground */
            int    wet_w = EMPTY, wet_z = -2, wet_n = 0;    /* merged water  */
            DWORD  run_color = 0, wet_color = 0;
            float* run_quad = NULL;
            float* wet_quad = NULL;
            for (z = 0; z < CHUNK_SIZE; z++, b++)
            {
                const unsigned char* l;
                DWORD colors[24];
                int raw = *b;
                int w = REGION_ID(raw);
                int cls = s_class[raw];
                int nb[6];
                int faces = 0, inner = 1, i, quads;

                l = light + (b - region);
                if ((z & 3) == 0 &&
                    (*(const DWORD*)b == 0 || Buried(l)))
                {
                    /* Four cells of air or buried rock                     */
                    z += 3;
                    b += 3;
                    continue;
                }
                if (cls == CLASS_AIR) continue;
                if (w == STATUE) Mob_Statue(bx + x, y, bz + z);

                if (cls != CLASS_OPAQUE && TOO_DARK(*l))
                {
                    spare++;
                    if (!fine) continue;
                }

                if (w == TALL_GRASS && ((x * 7 + z * 13) & 2))
                {
                    spare++;
                    if (!fine) continue;
                }

                if (cls == CLASS_PLANT)
                {
                    float fx = (float)(bx + x), fy = (float)y, fz = (float)(bz + z);
                    DWORD color;
                    if (n_plant + n_water + 2 > PLANT_MAX_QUADS) { s_dropped_quads += 2; continue; }
                    if (w == TORCH || w == GLOWCAP || w == CANDLES)
                    {
                        if (w == TORCH) PlaceTorch(b, &fx, &fy, &fz);
                        color = LightColor(255, 255);
                    }
                    else
                    {
                        int torch = (*l & 15) ? g_lightCurve[(*l & 15) * 4] * 216 / 255 : 0;
                        color = LightColor(g_lightCurve[(*l >> 4) * 4] * 216 / 255,
                            torch < LIGHT_MIN ? LIGHT_MIN : torch);
                    }
                    make_plant(s_plant_stage + n_plant * QUAD_FLOATS,
                        fx, fy, fz, 0.5f, w, x * 31 + z * 97, color);
                    n_plant += 2;
                    continue;
                }

                if (cls == CLASS_SHAPE || cls == CLASS_WATER)
                {
                    static float tmp[SHAPE_MAX * 6 * QUAD_FLOATS];
                    float fx = (float)(bx + x), fy = (float)y, fz = (float)(bz + z);
                    int   room;
                    if (is_burning(w)) Fire_Add(bx + x, y, bz + z);
                    if (cls == CLASS_SHAPE)
                    {
                        quads = MeshShape(b, l, raw, w, fx, fy, fz, tmp);
                        room = n_opaque + n_cutout + quads <= STAGE_MAX_QUADS;
                        if (room) n_cutout += quads;
                        if (room) memcpy(s_stage + (STAGE_MAX_QUADS - n_cutout) * QUAD_FLOATS,
                            tmp, quads * QUAD_FLOATS * sizeof(float));
                    }
                    else
                    {
                        quads = MeshWater(b, l, w, fx, fy, fz, tmp);
                        if (!fine && quads == 1 && s_class[b[LIGHT_LAYER]] != CLASS_OPAQUE &&
                            tmp[1] == tmp[CRAFT_VERT_FLOATS + 1])
                        {
                            /* Open water: only its surface                 */
                            DWORD color = ((const DWORD*)tmp)[3];
                            if (w == wet_w && color == wet_color && z == wet_z + 1 &&
                                wet_n < MERGE_MAX)
                            {
                                Stretch(wet_quad, fz - 0.5f);
                                wet_z = z;
                                wet_n++;
                                spare++;
                                continue;
                            }
                            wet_w = w; wet_color = color; wet_z = z; wet_n = 1;
                            wet_quad = s_plant_stage +
                                (PLANT_MAX_QUADS - n_water - 1) * QUAD_FLOATS;
                        }
                        room = n_plant + n_water + quads <= PLANT_MAX_QUADS;
                        if (room) n_water += quads;
                        if (room) memcpy(s_plant_stage + (PLANT_MAX_QUADS - n_water) * QUAD_FLOATS,
                            tmp, quads * QUAD_FLOATS * sizeof(float));
                    }
                    if (!room) s_dropped_quads += quads;
                    continue;
                }

                for (i = 0; i < 6; i++)
                {
                    nb[i] = b[s_face_step[i]];
                    if (s_class[nb[i]] == CLASS_OPAQUE) continue;
                    if (nb[i] == raw && is_lattice(w)) continue;    /* one pane */
                    if (i == 2)
                    {
                        int over = REGION_ID(nb[i]);
                        if (is_slab(over) || is_stairs(over)) continue;  /* covered */
                    }
                    if (!s_glow[raw] && TOO_DARK(l[s_face_step[i]]))
                    {
                        spare++;
                        if (!fine) { inner = 0; continue; }
                    }
                    if (is_leaves(w) && is_leaves(nb[i]))
                    {
                        spare++;
                        if (!fine) continue;
                    }
                    if (nb[i] != raw) inner = 0;
                    faces |= 1 << i;
                }
                if (!faces) continue;

                /* Leaves deep inside a tree are never seen                 */
                if (is_leaves(w) && inner) continue;

                quads = 0;
                if (!fine && (faces & FACE_TOP) && cls == CLASS_OPAQUE)
                {
                    DWORD top[4];
                    FaceColors(l + s_face_step[2], 2, cube_shade(2, w), top);
                    if (top[0] == top[1] && top[0] == top[2] && top[0] == top[3])
                    {
                        if (w == run_w && top[0] == run_color && z == run_z + 1 &&
                            run_n < MERGE_MAX)
                        {
                            /* Stretch the quad of the block before this one */
                            Stretch(run_quad, (float)(bz + z) - 0.5f);
                            run_z = z;
                            run_n++;
                            faces &= ~FACE_TOP;
                            spare++;
                            if (!faces) continue;
                        }
                        else
                        {
                            run_w = w; run_color = top[0]; run_z = z; run_n = 1;
                            run_quad = s_stage + (n_opaque + ((faces & FACE_LEFT) != 0) +
                                ((faces & FACE_RIGHT) != 0)) * QUAD_FLOATS;
                        }
                    }
                }
                for (i = 0; i < 6; i++)
                {
                    if (!(faces & (1 << i))) continue;
                    FaceColors(l + s_face_step[i], i, cube_shade(i, w),
                        colors + quads * 4);
                    if (s_glow[raw])
                    {
                        int k, v = cube_shade(i, w) / 2 + 128;
                        for (k = 0; k < 4; k++) colors[quads * 4 + k] = LightColor(0, v);
                    }
                    quads++;
                }
                if (n_opaque + n_cutout + quads > STAGE_MAX_QUADS)
                {
                    s_dropped_quads += quads;
                    continue;
                }
                if (cls == CLASS_OPAQUE)
                {
                    make_cube(s_stage + n_opaque * QUAD_FLOATS, faces,
                        (float)(bx + x), (float)y, (float)(bz + z), 0.5f, w, colors);
                    n_opaque += quads;
                }
                else
                {
                    n_cutout += quads;
                    make_cube(s_stage + (STAGE_MAX_QUADS - n_cutout) * QUAD_FLOATS,
                        faces,
                        (float)(bx + x), (float)y, (float)(bz + z), 0.5f, w, colors);
                }
            }
        }
    }

    /* Upload */
    if (c->vb) { c->vb->Release(); c->vb = NULL; }
    c->n_opaque = c->n_cutout = c->n_plant = c->n_water = 0;
    c->fine = fine;
    c->spare = spare;
    c->dirty = 0;
    c->urgent = 0;
    s_stats.rebuilds++;

    if (n_opaque + n_cutout + n_plant + n_water > 0)
    {
        const UINT quad = 4 * CRAFT_VERT_STRIDE;
        BYTE* pData = NULL;
        if (FAILED(g_pd3dDevice->CreateVertexBuffer(
            (UINT)(n_opaque + n_cutout + n_plant + n_water) * quad, 0, 0, 0, &c->vb)))
        {
            c->vb = NULL;
            return 1;
        }
        if (SUCCEEDED(c->vb->Lock(0, 0, &pData, 0)))
        {
            memcpy(pData, s_stage, n_opaque * quad);
            pData += n_opaque * quad;
            memcpy(pData, s_stage + (STAGE_MAX_QUADS - n_cutout) * QUAD_FLOATS,
                n_cutout * quad);
            pData += n_cutout * quad;
            memcpy(pData, s_plant_stage, n_plant * quad);
            pData += n_plant * quad;
            memcpy(pData, s_plant_stage + (PLANT_MAX_QUADS - n_water) * QUAD_FLOATS,
                n_water * quad);
            c->vb->Unlock();
            c->n_opaque = n_opaque * 4;
            c->n_cutout = n_cutout * 4;
            c->n_plant = n_plant * 4;
            c->n_water = n_water * 4;
        }
    }
    return 1;
}

/* =========================================================================
   Chunk creation
========================================================================= */

static void WorldCallback(int x, int y, int z, int w, void* arg)
{
    grid_set((BlockGrid*)arg, x, y, z, w);
}

/* Apply v1.1 edits, if any are left, to a chunk that just became ready    */
static void Chunk_Migrate(Chunk* c)
{
    if (!db_has_blocks() || !Chunk_Unpack(c)) return;
    if (db_take_blocks(&c->grid, c->p, c->q)) c->modified = c->edited = 1;
    c->top = c->grid.top;
}

/* Claim the slot for (p,q).  Starts a disk read if the player has edited
   the chunk; otherwise Chunk_Generate() fills it.  Returns NULL if there is
   no memory.                                                              */
static Chunk* Chunk_Begin(int p, int q)
{
    Chunk* c = CHUNK_SLOT(p, q);

    if (c->active) Chunk_Free(c);
    c->p = p;
    c->q = q;
    c->lost = 0;
    c->read = ChunkCache_BeginRead(p, q);
    /* No memory for the read: try again in a later frame                   */
    if (!c->read && ChunkCache_Has(p, q)) return NULL;
    if (!c->read && !grid_alloc(&c->grid, p * CHUNK_SIZE, q * CHUNK_SIZE))
        return NULL;
    c->active = 1;
    c->dirty = 1;
    return c;
}

/* Check on a disk read.  Returns 1 if it finished.                        */
static int Chunk_PollRead(Chunk* c)
{
    int r = ChunkCache_PollRead(c->read, &c->packed, &c->packed_size, &c->top);
    if (r == 0) return 0;
    c->read = NULL;
    if (r > 0)
    {
        c->gen_x = CHUNK_SIZE;
        c->edited = 1;      /* only edited chunks are on disk               */
        Chunk_Migrate(c);
        return 1;
    }
    if (r == -1) c->lost = s_lost = 1;
    if (!grid_alloc(&c->grid, c->p * CHUNK_SIZE, c->q * CHUNK_SIZE))
    {
        c->active = 0;      /* no memory: start over in a later frame      */
    }
    return 1;
}

static void Chunk_Generate(Chunk* c, int columns)
{
    int end = c->gen_x + columns;
    if (end > CHUNK_SIZE) end = CHUNK_SIZE;
    /* Edits from v1.1 belong on the terrain that they were made on         */
    world_generation(db_chunk_has_blocks(c->p, c->q) ?
        WORLD_GEN_FIRST : s_generation);
    create_world_columns(c->p, c->q, c->gen_x, end, s_survival_world,
        WorldCallback, &c->grid);
    world_generation(s_generation);         /* for the map and the weather */
    c->gen_x = end;
    c->top = c->grid.top;
    if (CHUNK_READY(c)) Chunk_Migrate(c);
}

/* =========================================================================
   Frustum culling -- positive vertex AABB test
========================================================================= */

static int ChunkVisible(float planes[6][4], const Chunk* c)
{
    /* Blocks are centred on integer coordinates                           */
    float x0 = (float)(c->p * CHUNK_SIZE) - 0.5f;
    float z0 = (float)(c->q * CHUNK_SIZE) - 0.5f;
    float x1 = x0 + (float)CHUNK_SIZE;
    float z1 = z0 + (float)CHUNK_SIZE;
    float y0 = (float)WORLD_Y_MIN - 0.5f;
    float y1 = (float)c->top - 0.5f;
    int i;

    for (i = 0; i < 6; i++)
    {
        float* pl = planes[i];
        float  px = pl[0] >= 0.0f ? x1 : x0;
        float  py = pl[1] >= 0.0f ? y1 : y0;
        float  pz = pl[2] >= 0.0f ? z1 : z0;
        if (pl[0] * px + pl[1] * py + pl[2] * pz + pl[3] < 0.0f)
            return 0;
    }
    return 1;
}

/* =========================================================================
   NV2A texture swizzle (Morton / Z-order curve)
   Ported directly from PrometheOS drawing.cpp.
   Xbox D3DPOOL_DEFAULT textures require swizzled data in lockedRect.pBits.
   src = linear RGBA, dst = swizzled output (lockedRect.pBits).
   depth = bytes per pixel (4), width/height = power-of-2 surface dims.
========================================================================= */

static void SwizzleTexture(const void* src, UINT depth,
    UINT width, UINT height, void* dest)
{
    UINT y;
    for (y = 0; y < height; y++)
    {
        UINT sy = 0;
        UINT x;
        if (y < width)
        {
            int bit;
            for (bit = 0; bit < 16; bit++)
                sy |= ((y >> bit) & 1) << (2 * bit);
            sy <<= 1;
        }
        else
        {
            UINT y_mask = y % width;
            int bit;
            for (bit = 0; bit < 16; bit++)
                sy |= ((y_mask >> bit) & 1) << (2 * bit);
            sy <<= 1;
            sy += (y / width) * width * width;
        }
        {
            const BYTE* s = (const BYTE*)src + y * width * depth;
            for (x = 0; x < width; x++)
            {
                UINT sx = 0;
                BYTE* d;
                UINT i;
                if (x < height * 2)
                {
                    int bit;
                    for (bit = 0; bit < 16; bit++)
                        sx |= ((x >> bit) & 1) << (2 * bit);
                }
                else
                {
                    int x_mask = x % (2 * height);
                    int bit;
                    for (bit = 0; bit < 16; bit++)
                        sx |= ((x_mask >> bit) & 1) << (2 * bit);
                    sx += (x / (2 * height)) * 2 * height * height;
                }
                d = (BYTE*)dest + (sx + sy) * depth;
                for (i = 0; i < depth; ++i)
                    *d++ = *s++;
            }
        }
    }
}

/* =========================================================================
   Block atlas
   texture.png is 256x512 with 16x16 tiles and no gaps.  The loader rebuilds
   it as a 512x1024 texture of 16 bits with an 8 px clamped gutter around each tile and
   3 extra mip levels.  See cube.h for the layout.
========================================================================= */

static unsigned char* ReadWholeFile(const char* path, DWORD* size)
{
    HANDLE         hf;
    DWORD          n, got = 0;
    unsigned char* p;

    hf = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return NULL;
    n = GetFileSize(hf, NULL);
    p = (n && n != 0xFFFFFFFF) ? (unsigned char*)malloc(n) : NULL;
    if (p && (!ReadFile(hf, p, n, &got, NULL) || got != n))
    {
        free(p);
        p = NULL;
    }
    CloseHandle(hf);
    *size = n;
    return p;
}

/* Give transparent pixels the colour of their opaque neighbours, so that
   filtering does not draw dark outlines around leaves and plants.         */
static void DilateTile(unsigned char t[16][16][4])
{
    unsigned char solid[16][16];
    int pass, x, y, i;

    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++)
            solid[y][x] = t[y][x][3] >= 128;

    for (pass = 0; pass < 16; pass++)
    {
        unsigned char next[16][16];
        int changed = 0;
        memcpy(next, solid, sizeof(next));
        for (y = 0; y < 16; y++)
        {
            for (x = 0; x < 16; x++)
            {
                static const int ox[4] = { -1, 1, 0, 0 };
                static const int oy[4] = { 0, 0, -1, 1 };
                int sum[3] = { 0, 0, 0 }, n = 0;
                if (solid[y][x]) continue;
                for (i = 0; i < 4; i++)
                {
                    int nx = x + ox[i], ny = y + oy[i];
                    if (nx < 0 || ny < 0 || nx > 15 || ny > 15) continue;
                    if (!solid[ny][nx]) continue;
                    sum[0] += t[ny][nx][0];
                    sum[1] += t[ny][nx][1];
                    sum[2] += t[ny][nx][2];
                    n++;
                }
                if (!n) continue;
                for (i = 0; i < 3; i++) t[y][x][i] = (unsigned char)(sum[i] / n);
                next[y][x] = 1;
                changed = 1;
            }
        }
        memcpy(solid, next, sizeof(solid));
        if (!changed) break;
    }
}

/* Halve a tile in place.  Alpha is thresholded per level at the value that
   keeps the same share of opaque pixels, so leaves do not thin out.       */
static void HalveTile(unsigned char t[16][16][4], int size, int opaque_256)
{
    int half = size / 2;
    int hist[256];
    int x, y, i, want, count, cut;

    for (y = 0; y < half; y++)
        for (x = 0; x < half; x++)
            for (i = 0; i < 4; i++)
                t[y][x][i] = (unsigned char)((
                    t[y * 2][x * 2][i] + t[y * 2][x * 2 + 1][i] +
                    t[y * 2 + 1][x * 2][i] + t[y * 2 + 1][x * 2 + 1][i] + 2) / 4);

    memset(hist, 0, sizeof(hist));
    for (y = 0; y < half; y++)
        for (x = 0; x < half; x++)
            hist[t[y][x][3]]++;
    want = (opaque_256 * half * half + 128) / 256;
    count = 0;
    for (cut = 255; cut > 0; cut--)
    {
        count += hist[cut];
        if (count >= want) break;
    }
    if (want == 0) cut = 256;
    if (cut < 1) cut = 1;
    for (y = 0; y < half; y++)
        for (x = 0; x < half; x++)
            t[y][x][3] = (t[y][x][3] >= cut) ? 255 : 0;
}

#define VERSION_AT  ((256 * 256 + 240) * 4)

static HRESULT LoadAtlas(const char* path, IDirect3DTexture8** ppTex)
{
    IDirect3DTexture8* pTex = NULL;
    unsigned char* file, * rgba = NULL;
    unsigned char* level[ATLAS_LEVELS];
    unsigned char  t[16][16][4];
    DWORD          size = 0;
    unsigned       w = 0, h = 0, err;
    int            tile, x, y, k;
    HRESULT        hr = E_FAIL;

    *ppTex = NULL;
    file = ReadWholeFile(path, &size);
    if (file)
    {
        err = lodepng_decode32(&rgba, &w, &h, file, (size_t)size);
        free(file);
        /* The first pixel of tile 255 names the version of the tiles       */
        if (err || !rgba || w != 256 || h != TILES || rgba[VERSION_AT] != 88 ||
            rgba[VERSION_AT + 1] != 66 || rgba[VERSION_AT + 2] < ATLAS_VERSION)
        {
            if (rgba) free(rgba);
            rgba = NULL;
        }
    }
    if (!rgba)
    {
        /* Missing or from an older build: use the copy in the XBE          */
        Trace("texture.png is missing or too old, using the built-in tiles");
        if (lodepng_decode32(&rgba, &w, &h, ATLAS_PNG, sizeof(ATLAS_PNG)) || !rgba)
            return E_FAIL;
    }

    memset(level, 0, sizeof(level));
    memset(g_tile_mask, 0, sizeof(g_tile_mask));
    for (k = 0; k < ATLAS_LEVELS; k++)
    {
        int n = ATLAS_SIZE >> k;
        level[k] = (unsigned char*)calloc((size_t)(n * n * 2), 2);
        if (!level[k]) goto done;
    }

    for (tile = 0; tile < TILES; tile++)
    {
        int opaque = 0, sum[3] = { 0, 0, 0 };
        int tx = (tile & 15) * 16, ty = (tile >> 4) * 16;

        /* The PNG is top-down, and tile rows count from the bottom.
           Magenta marks transparent pixels.  Store B,G,R,A.               */
        for (y = 0; y < 16; y++)
        {
            for (x = 0; x < 16; x++)
            {
                const unsigned char* s =
                    rgba + ((TILES - 1 - (ty + y)) * 256 + tx + x) * 4;
                int clear = s[3] < 128 || (s[0] > 200 && s[1] < 30 && s[2] > 200);
                t[y][x][0] = clear ? 0 : s[2];
                t[y][x][1] = clear ? 0 : s[1];
                t[y][x][2] = clear ? 0 : s[0];
                t[y][x][3] = clear ? 0 : 255;
                opaque += !clear;
                if (!clear) g_tile_mask[tile][y] |= (unsigned short)(1 << x);
                if (!clear) { sum[0] += s[0]; sum[1] += s[1]; sum[2] += s[2]; }
            }
        }
        if (!opaque) continue;
        g_tile_color[tile] = 0xFF000000 | ((sum[0] / opaque) << 16) | ((sum[1] / opaque) << 8) | (sum[2] / opaque);
        if (opaque < 256) DilateTile(t);

        for (k = 0; k < ATLAS_LEVELS; k++)
        {
            int ts = ATLAS_TILE >> k, cell = ATLAS_CELL >> k;
            int gut = ATLAS_GUTTER >> k, stride = ATLAS_SIZE >> k;
            unsigned short* dst = (unsigned short*)level[k] +
                (tile >> 4) * cell * stride + (tile & 15) * cell;
            for (y = 0; y < cell; y++)
            {
                int sy = y - gut;
                if (sy < 0) sy = 0;
                if (sy > ts - 1) sy = ts - 1;
                for (x = 0; x < cell; x++)
                {
                    int sx = x - gut;
                    if (sx < 0) sx = 0;
                    if (sx > ts - 1) sx = ts - 1;
                    /* A1R5G5B5.  The eye does not miss the other bits in
                       textures like these, and it is half the memory.     */
                    dst[y * stride + x] = (unsigned short)(
                        (t[sy][sx][3] >= 128 ? 0x8000 : 0) |
                        (((t[sy][sx][2] * 31 + 127) / 255) << 10) |
                        (((t[sy][sx][1] * 31 + 127) / 255) << 5) |
                        ((t[sy][sx][0] * 31 + 127) / 255));
                }
            }
            if (k + 1 < ATLAS_LEVELS) HalveTile(t, ts, opaque);
        }
    }

    hr = D3DXCreateTexture(g_pd3dDevice, ATLAS_SIZE, ATLAS_SIZE * 2,
        ATLAS_LEVELS, 0, D3DFMT_A1R5G5B5, D3DPOOL_DEFAULT, &pTex);
    if (FAILED(hr)) goto done;
    for (k = 0; k < ATLAS_LEVELS; k++)
    {
        D3DLOCKED_RECT lr;
        UINT n = (UINT)(ATLAS_SIZE >> k);
        hr = pTex->LockRect((UINT)k, &lr, NULL, 0);
        if (FAILED(hr)) { pTex->Release(); pTex = NULL; goto done; }
        SwizzleTexture(level[k], 2, n, n * 2, lr.pBits);
        pTex->UnlockRect((UINT)k);
    }
    *ppTex = pTex;

done:
    for (k = 0; k < ATLAS_LEVELS; k++)
        if (level[k]) free(level[k]);
    free(rgba);
    return hr;
}

/* =========================================================================
   Public API
========================================================================= */

HRESULT Chunks_Init(void)
{
    memset(s_chunks, 0, sizeof(s_chunks));

    s_stage = (float*)malloc(STAGE_MAX_QUADS * QUAD_FLOATS * sizeof(float));
    s_plant_stage = (float*)malloc(PLANT_MAX_QUADS * QUAD_FLOATS * sizeof(float));

    if (!s_stage || !s_plant_stage || !Light_Init())
        return E_OUTOFMEMORY;

    if (FAILED(LoadAtlas("D:\\tex\\texture.png", &s_pAtlas))) return E_FAIL;
    if (!Voxel_Build()) Trace("no memory for the item models");
    return S_OK;
}

void Chunks_SetWorld(int seed, int survival, int generation)
{
    world_raise_first(generation >= WORLD_GEN_LANDS);
    s_generation = generation;
    world_seed(seed);
    world_generation(generation);
    s_survival_world = survival;
    SetupClasses();
}

static void FreeAll(void)
{
    int i;
    for (i = 0; i < CHUNK_SLOTS; i++)
        if (s_list[i].active) Chunk_Free(&s_list[i]);
}

void Chunks_ClearLoadedNoSave(void)
{
    s_discarding_chunks = 1;
    FreeAll();
    s_discarding_chunks = 0;
    s_world_on = 0;
}

void Chunks_Shutdown(void)
{
    FreeAll();
    ChunkCache_Shutdown();

    Voxel_Free();
    if (s_pAtlas) { s_pAtlas->Release(); s_pAtlas = NULL; }
    if (s_stage) { free(s_stage); s_stage = NULL; }
    if (s_plant_stage) { free(s_plant_stage); s_plant_stage = NULL; }
    Light_Shutdown();
}

int Chunks_FlushOne(void)
{
    int i;
    for (i = 0; i < CHUNK_SLOTS; i++)
    {
        Chunk* c = &s_list[i];
        if (!c->active || !c->modified || !CHUNK_READY(c)) continue;
        Chunk_Store(c);
        return !c->modified;    /* 0 on a write error, so callers stop     */
    }
    return 0;
}

int Chunks_TakeReadError(void)
{
    int lost = s_lost;
    s_lost = 0;
    return lost;
}

void Chunks_FlushAll(void)
{
    while (Chunks_FlushOne()) {}
}

static int SetBlock(int x, int y, int z, int w, int now)
{
    int    cp = chunked(x);
    int    cq = chunked(z);
    Chunk* c = Chunk_FindBlocks(cp, cq);
    int    p, q;

    if (!c || !grid_set(&c->grid, x, y, z, w)) return 0;
    c->modified = c->edited = 1;
    c->top = c->grid.top;

    /* Light can change up to 15 blocks away.  Chunks that touch the block
       are rebuilt in this frame, and the rest by the streamer.            */
    for (p = chunked(x - LIGHT_PAD); p <= chunked(x + LIGHT_PAD); p++)
        for (q = chunked(z - LIGHT_PAD); q <= chunked(z + LIGHT_PAD); q++)
        {
            Chunk* n = Chunk_FindReady(p, q);
            if (!n) continue;
            n->dirty = 1;
            if (now && p >= chunked(x - 1) && p <= chunked(x + 1) &&
                q >= chunked(z - 1) && q <= chunked(z + 1)) n->urgent = 1;
        }
    return 1;
}

int Chunks_SetBlock(int x, int y, int z, int w)
{
    return SetBlock(x, y, z, w, 1);
}

int Chunks_SetBlockLater(int x, int y, int z, int w)
{
    return SetBlock(x, y, z, w, 0);
}

int Chunks_IsEdited(int x, int z)
{
    const Chunk* c = Chunk_FindReady(chunked(x), chunked(z));
    return c && c->edited;
}

/* Light at a block: sun and torch, 0 to 15 each.  Open sky if the chunk has
   no stored light.                                                        */
void Chunks_Light(int x, int y, int z, int* sun, int* torch)
{
    Chunk* c = Chunk_FindReady(chunked(x), chunked(z));
    int    l = LIGHT_SKY;
    if (c && c->light && y >= 0 && y < c->light_rows)
        l = c->light[y * GRID_LAYER + (x - c->p * CHUNK_SIZE) * CHUNK_SIZE +
            (z - c->q * CHUNK_SIZE)];
    if (l == LIGHT_SOLID) l = 0;
    *sun = l >> 4;
    *torch = l & 15;
}

static void EvictFar(int pp, int pq, int radius)
{
    int i;
    for (i = 0; i < CHUNK_SLOTS; i++)
        if (s_list[i].active &&
            chunk_dist(s_list[i].p, s_list[i].q, pp, pq) > radius)
            Chunk_Free(&s_list[i]);
}

#define STEP_IDLE   0       /* nothing to do                                */
#define STEP_WORKED 1
#define STEP_DISK   2       /* only waiting for the loader                  */

/* Do one unit of streaming work: the nearest chunk that needs blocks or a
   mesh.                                                                   */
static int StreamStep(int pp, int pq, int render_r)
{
    Chunk* best = NULL;
    int best_d = 0x7fffffff, best_p = 0, best_q = 0, best_mesh = 0;
    int create_r = render_r + 1, waiting = 0;
    int dp, dq;

    for (dp = -create_r; dp <= create_r; dp++)
    {
        for (dq = -create_r; dq <= create_r; dq++)
        {
            int d = dp * dp + dq * dq;
            int p = pp + dp, q = pq + dq;
            int mesh = 0;
            Chunk* c = Chunk_Find(p, q);
            if (c && c->read)
            {
                if (Chunk_PollRead(c)) return STEP_WORKED;
                waiting = 1;
                continue;
            }
            if (d >= best_d) continue;
            if (c && CHUNK_READY(c))
            {
                if (!c->dirty || ABS(dp) > render_r || ABS(dq) > render_r) continue;
                if (!NeighboursReady(p, q)) continue;
                mesh = 1;
            }
            best = c; best_d = d; best_p = p; best_q = q; best_mesh = mesh;
        }
    }
    if (best_d == 0x7fffffff) return waiting ? STEP_DISK : STEP_IDLE;
    if (best_mesh) return Chunk_Rebuild(best) ? STEP_WORKED : STEP_IDLE;
    if (!best) return Chunk_Begin(best_p, best_q) ? STEP_WORKED : STEP_IDLE;
    Chunk_Generate(best, GEN_COLUMNS_PER_STEP);
    return STEP_WORKED;
}

/* 1 if (p,q) is next to a chunk that is still to be meshed, or is one, and so
   has to stay unpacked                                                    */
static int WaitingForMesh(int p, int q, int pp, int pq, int render_r)
{
    int dp, dq;
    for (dp = -1; dp <= 1; dp++)
        for (dq = -1; dq <= 1; dq++)
        {
            Chunk* c;
            if (chunk_dist(p + dp, q + dq, pp, pq) > render_r) continue;
            c = Chunk_Find(p + dp, q + dq);
            if (!c || c->dirty) return 1;
        }
    return 0;
}

/* Pack the farthest chunk that nobody needs unpacked.  Returns 0 if there is
   none.                                                                   */
static int PackOne(int pp, int pq, int render_r)
{
    Chunk* best = NULL;
    int i, best_d = KEEP_RADIUS;

    for (i = 0; i < CHUNK_SLOTS; i++)
    {
        Chunk* c = &s_list[i];
        int d;
        if (!c->active || !c->grid.data || !CHUNK_READY(c)) continue;
        d = chunk_dist(c->p, c->q, pp, pq);
        if (d <= best_d) continue;
        if (WaitingForMesh(c->p, c->q, pp, pq, render_r)) continue;
        best = c;
        best_d = d;
    }
    return best ? Chunk_Pack(best) : 0;
}

/* Bake light for a chunk that came close without being meshed again, and
   drop the light of chunks that moved away                                */
static int LightOne(int pp, int pq)
{
    int i, d;
    for (i = 0; i < CHUNK_SLOTS; i++)
    {
        Chunk* c = &s_list[i];
        if (!c->active || !CHUNK_READY(c)) continue;
        d = chunk_dist(c->p, c->q, pp, pq);
        if (d > LIGHT_RADIUS + 1 && c->light)
        {
            free(c->light);
            c->light = NULL;
        }
        if (d <= LIGHT_RADIUS && !c->light && !c->dirty && NeighboursReady(c->p, c->q))
        {
            unsigned char* region;
            int solid, rows = FillRegion(c, &region, &solid);
            if (!rows) return 0;
            KeepLight(c, Light_Bake(rows, solid), rows);
            return c->light != NULL;
        }
    }
    return 0;
}

static int WorkStep(int pp, int pq, int render_r)
{
    int r;
    if (grid_live() > UNPACKED_SOFT && PackOne(pp, pq, render_r))
        return STEP_WORKED;
    r = StreamStep(pp, pq, render_r);
    if (r != STEP_WORKED && LightOne(pp, pq)) r = STEP_WORKED;
    if (r != STEP_WORKED && PackOne(pp, pq, render_r)) r = STEP_WORKED;
    return r;
}

/* Run the streamer until everything around the player is done.  Calls
   progress_cb a few times per second, because each call waits for a vsync. */
static void StreamAll(void (*progress_cb)(int done, int total))
{
    int   total = (2 * s_render_r + 1) * (2 * s_render_r + 1);
    int   dp, dq, step, done;
    DWORD last = GetTickCount();

    while ((step = WorkStep(s_pp, s_pq, s_render_r)) != STEP_IDLE)
    {
        if (step == STEP_DISK) Sleep(1);
        if (!progress_cb || GetTickCount() - last < 100) continue;
        done = 0;
        for (dp = -s_render_r; dp <= s_render_r; dp++)
            for (dq = -s_render_r; dq <= s_render_r; dq++)
            {
                Chunk* c = Chunk_Find(s_pp + dp, s_pq + dq);
                if (c && !c->dirty) done++;
            }
        progress_cb(done, total);
        last = GetTickCount();
    }
    if (progress_cb) progress_cb(1, 1);
}

static void SetCentre(float px, float pz, int render_r)
{
    int i;
    s_pp = chunked(FastRound(px));
    s_pq = chunked(FastRound(pz));
    s_render_r = render_r;
    s_world_on = 1;
    for (i = 0; i < CHUNK_SLOTS; i++)
    {
        /* Refine chunks that came close, and go back one chunk later than
           that, so that an edge does not flip back and forth               */
        Chunk* c = &s_list[i];
        int    d;
        if (!c->active || c->dirty) continue;
        d = chunk_dist(c->p, c->q, s_pp, s_pq);
        if (d > render_r)
        {
            /* Out of view.  Keep the blocks, which are small when packed,
               but not the mesh.  The margin is for a player who walks back
               and forth over the edge of a chunk                          */
            float ax = fabsf(px - (float)(c->p * CHUNK_SIZE + CHUNK_SIZE / 2));
            float az = fabsf(pz - (float)(c->q * CHUNK_SIZE + CHUNK_SIZE / 2));
            if ((ax > az ? ax : az) < (float)(render_r * CHUNK_SIZE + CHUNK_SIZE / 2) + 8.0f)
                continue;
            if (c->vb) { c->vb->Release(); c->vb = NULL; }
            c->n_opaque = c->n_cutout = c->n_plant = c->n_water = 0;
            c->dirty = 1;
            continue;
        }
        if (!c->spare) continue;
        if (c->fine ? d > FINE_RADIUS + 1 : d <= FINE_RADIUS) c->dirty = 1;
    }
    EvictFar(s_pp, s_pq, render_r + 2);
}

void Chunks_LoadAround(float px, float pz, int render_r,
    void (*progress_cb)(int done, int total))
{
    SetCentre(px, pz, render_r);
    StreamAll(progress_cb);
}

void Chunks_Update(float px, float pz, int render_r)
{
    LARGE_INTEGER freq, start, now;
    float ms;
    int   i;

    SetCentre(px, pz, render_r);

    /* Player edits: rebuild every affected chunk in the same frame, so no
       gap shows between neighbours                                        */
    for (i = 0; i < CHUNK_SLOTS; i++)
        if (s_list[i].active && s_list[i].urgent)
        {
            s_list[i].urgent = 0;
            Chunk_Rebuild(&s_list[i]);
        }

    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
    do
    {
        i = WorkStep(s_pp, s_pq, render_r);
        QueryPerformanceCounter(&now);
        ms = (float)(now.QuadPart - start.QuadPart) * 1000.0f /
            (float)freq.QuadPart;
    } while (i == STEP_WORKED && ms < STREAM_BUDGET_MS);
    s_stats.stream_ms = ms;
}

void Chunks_RebuildAll(void)
{
    if (s_world_on) StreamAll(NULL);
}

/* Called when a visibility setting changes                                */
void Chunks_MarkAllDirty(void)
{
    int i;
    SetupClasses();
    for (i = 0; i < CHUNK_SLOTS; i++)
        if (s_list[i].active) s_list[i].dirty = 1;
}

/* =========================================================================
   Drawing
========================================================================= */

/* Colour of full daylight at this time of day.  Nights are dark and a little
   blue, which also makes torchlight look warm.                            */
static DWORD DayColor(float daylight)
{
    float r = 0.20f + daylight * 0.80f;
    float g = 0.23f + daylight * 0.77f;
    float b = 0.34f + daylight * 0.66f;
    return D3DCOLOR_XRGB((BYTE)(r * 255.0f), (BYTE)(g * 255.0f), (BYTE)(b * 255.0f));
}

/* World geometry: texture * (sunlight * time of day + torchlight).
   Sunlight is the vertex colour and torchlight is the vertex alpha.       */
static void SetWorldStates(float daylight)
{
    int i;
    g_pd3dDevice->SetRenderState(D3DRS_TEXTUREFACTOR, DayColor(daylight));
#if LIGHT_COMBINER
    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetTexture(1, NULL);
    g_pd3dDevice->SetTexture(2, s_pAtlas);

    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);

    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_ADD);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG2,
        D3DTA_DIFFUSE | D3DTA_ALPHAREPLICATE);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);

    g_pd3dDevice->SetTextureStageState(2, D3DTSS_TEXCOORDINDEX, 0);
    g_pd3dDevice->SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(2, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(2, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_pd3dDevice->SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(2, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(3, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_pd3dDevice->SetTextureStageState(3, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
#else
    g_pd3dDevice->SetTexture(0, s_pAtlas);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
#endif
    for (i = 0; i < 3; i += 2)
    {
        g_pd3dDevice->SetTextureStageState(i, D3DTSS_MAGFILTER, ATLAS_MAGFILTER);
        g_pd3dDevice->SetTextureStageState(i, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
        g_pd3dDevice->SetTextureStageState(i, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
    }
}

/* Everything else in the game uses stage 0 only */
static void ClearWorldStates(void)
{
    int i;
    for (i = 1; i < 3; i++)
    {
        g_pd3dDevice->SetTextureStageState(i, D3DTSS_COLOROP, D3DTOP_DISABLE);
        g_pd3dDevice->SetTextureStageState(i, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    }
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetTexture(2, NULL);
}

/* Light colour at a position, for objects that are not part of the world */
DWORD Chunks_LightColor(int x, int y, int z, float daylight)
{
    DWORD day = DayColor(daylight);
    int   sun, torch, c[3], i;
    Chunks_Light(x, y, z, &sun, &torch);
    sun = g_lightCurve[sun * 4];
    torch = torch ? g_lightCurve[torch * 4] : LIGHT_MIN * 2;
    for (i = 0; i < 3; i++)
    {
        c[i] = (int)((day >> (16 - i * 8)) & 0xFF) * sun / 255 + torch;
        if (c[i] > 255) c[i] = 255;
    }
    return D3DCOLOR_XRGB(c[0], c[1], c[2]);
}

static Chunk* s_vis[CHUNK_SLOTS];       /* visible chunks, nearest first    */
static int    s_nvis = 0;
static float s_view_planes[6][4];
static float s_view_eye[3];

int Chunks_SphereVisible(float x, float y, float z, float r, float range)
{
    float dx = x - s_view_eye[0], dz = z - s_view_eye[2];
    int   i;
    if (dx * dx + dz * dz > range * range) return 0;
    for (i = 0; i < 6; i++)
    {
        const float* p = s_view_planes[i];
        /* The planes are not normalized                                   */
        float len = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
        if (p[0] * x + p[1] * y + p[2] * z + p[3] < -r * len) return 0;
    }
    return 1;
}

void Chunks_Draw(float x, float y, float z,
    float rx, float ry, float fov, float daylight, int render_r)
{
    float     view[16], proj[16], vp[16];
    float     planes[6][4];
    D3DMATRIX m;
    Chunk**   vis = s_vis;
    float     dist[CHUNK_SLOTS];
    int       pp = chunked(FastRound(x));
    int       pq = chunked(FastRound(z));
    int       i, j, n = 0;

    set_matrix_view(view, x, y, z, rx, ry);
    set_matrix_proj(proj, (int)g_dwDisplayW, (int)g_dwDisplayH, fov,
        0.1f, (float)(render_r * CHUNK_SIZE + 64));
    mat_multiply(vp, proj, view);
    frustum_planes(planes, vp);
    memcpy(s_view_planes, planes, sizeof(s_view_planes));
    s_view_eye[0] = x; s_view_eye[1] = y; s_view_eye[2] = z;

    /* Keep view and projection separate, so that fog gets a real eye-space
       distance                                                            */
    memset(&m, 0, sizeof(m));
    m._11 = m._22 = m._33 = m._44 = 1.0f;
    g_pd3dDevice->SetTransform(D3DTS_WORLD, &m);
    memcpy(&m, view, sizeof(m));
    g_pd3dDevice->SetTransform(D3DTS_VIEW, &m);
    memcpy(&m, proj, sizeof(m));
    g_pd3dDevice->SetTransform(D3DTS_PROJECTION, &m);

    /* Visible chunks, nearest first, so the depth test rejects hidden
       pixels early.  Chunks waiting for a rebuild keep their old mesh.     */
    for (i = 0; i < CHUNK_SLOTS; i++)
    {
        Chunk* c = &s_list[i];
        float  cx, cz, d;
        if (!c->active || !c->vb) continue;
        if (chunk_dist(c->p, c->q, pp, pq) > render_r) continue;
        if (!ChunkVisible(planes, c)) continue;
        cx = ((float)c->p + 0.5f) * (float)CHUNK_SIZE - x;
        cz = ((float)c->q + 0.5f) * (float)CHUNK_SIZE - z;
        d = cx * cx + cz * cz;
        for (j = n; j > 0 && dist[j - 1] > d; j--)
        {
            dist[j] = dist[j - 1];
            vis[j] = vis[j - 1];
        }
        dist[j] = d;
        vis[j] = c;
        n++;
    }

    g_pd3dDevice->SetVertexShader(CRAFT_FVF);
    SetWorldStates(daylight);

    /* Set every state the world needs.  Menu and font code leaves culling
       off, for example.                                                   */
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHAREF, 0x7F);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);

    /* --- Opaque --- */
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    for (i = 0; i < n; i++)
    {
        if (!vis[i]->n_opaque) continue;
        g_pd3dDevice->SetStreamSource(0, vis[i]->vb, CRAFT_VERT_STRIDE);
        g_pd3dDevice->DrawPrimitive(D3DPT_QUADLIST, 0,
            (UINT)(vis[i]->n_opaque / 4));
    }

    /* --- Glass and leaves --- */
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    for (i = 0; i < n; i++)
    {
        if (!vis[i]->n_cutout) continue;
        g_pd3dDevice->SetStreamSource(0, vis[i]->vb, CRAFT_VERT_STRIDE);
        g_pd3dDevice->DrawPrimitive(D3DPT_QUADLIST, (UINT)vis[i]->n_opaque,
            (UINT)(vis[i]->n_cutout / 4));
    }

    /* --- Plants --- */
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    for (i = 0; i < n; i++)
    {
        if (!vis[i]->n_plant) continue;
        g_pd3dDevice->SetStreamSource(0, vis[i]->vb, CRAFT_VERT_STRIDE);
        g_pd3dDevice->DrawPrimitive(D3DPT_QUADLIST,
            (UINT)(vis[i]->n_opaque + vis[i]->n_cutout),
            (UINT)(vis[i]->n_plant / 4));
    }
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);

    s_nvis = n;
    s_stats.drawn_chunks = n;
    ClearWorldStates();
}

void Chunks_DrawWater(float daylight)
{
    int i, any = 0;

    for (i = 0; i < s_nvis; i++) any |= s_vis[i]->n_water;
    if (!any) return;

    g_pd3dDevice->SetVertexShader(CRAFT_FVF);
    SetWorldStates(daylight);
    /* The alpha of the texture factor is the opacity of the water          */
    g_pd3dDevice->SetRenderState(D3DRS_TEXTUREFACTOR,
        (DayColor(daylight) & 0x00FFFFFF) | 0xB8000000);
    g_pd3dDevice->SetTextureStageState(LIGHT_COMBINER ? 2 : 1,
        D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

    /* Farthest first */
    for (i = s_nvis - 1; i >= 0; i--)
    {
        const Chunk* c = s_vis[i];
        if (!c->n_water || !c->vb) continue;
        g_pd3dDevice->SetStreamSource(0, c->vb, CRAFT_VERT_STRIDE);
        g_pd3dDevice->DrawPrimitive(D3DPT_QUADLIST,
            (UINT)(c->n_opaque + c->n_cutout + c->n_plant), (UINT)(c->n_water / 4));
    }
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    ClearWorldStates();
}

IDirect3DTexture8* Chunks_GetAtlas(void) { return s_pAtlas; }

const ChunkStats* Chunks_GetStats(void)
{
    int i;
    s_stats.loaded = 0;
    s_stats.quads = 0;
    s_stats.unpacked = grid_live();
    s_stats.packed_bytes = 0;
    for (i = 0; i < CHUNK_SLOTS; i++)
        if (s_list[i].active)
        {
            s_stats.loaded++;
            if (s_list[i].packed) s_stats.packed_bytes += s_list[i].packed_size;
            s_stats.quads += (s_list[i].n_opaque + s_list[i].n_cutout +
                s_list[i].n_plant + s_list[i].n_water) / 4;
        }
    s_stats.dropped_quads = s_dropped_quads;
    return &s_stats;
}
