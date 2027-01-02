/*---------------------------------------------------------------------------
    XbCraft - mobdef.cpp
    Species loading.  See mobdef.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <d3dx8.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"
#include "mobdef.h"
#include "render.h"
#include "stream.h"
#include "trace.h"

#define DEF_EMPTY    0
#define DEF_LOADING  1
#define DEF_READY    2
#define DEF_FAILED   3

#define MOB_FILE_MAX (256 * 1024)
#define MOB_FVF      (D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1)

static const char* const s_path[MOB_TYPES] = {
    "D:\\mobs\\pig.mob",   "D:\\mobs\\sheep.mob",   "D:\\mobs\\chicken.mob",
    "D:\\mobs\\ghoul.mob", "D:\\mobs\\crawler.mob", "D:\\mobs\\spitter.mob",
    "D:\\mobs\\knocker.mob", "D:\\mobs\\chimeback.mob",
    "D:\\mobs\\mossback.mob", "D:\\mobs\\sentinel.mob"
};

typedef struct {
    StreamJob      job;
    unsigned char* file;
    DWORD          size;
} Load;

static MobDef s_def[MOB_TYPES];
static Load   s_load[MOB_TYPES];

/* Loader thread */
static int ReadJob(StreamJob* job)
{
    int    type = (int)(size_t)job->user;
    Load*  l = &s_load[type];
    HANDLE hf;
    DWORD  got = 0;

    hf = CreateFileA(s_path[type], GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    l->size = GetFileSize(hf, NULL);
    if (l->size >= sizeof(MobHeader) && l->size <= MOB_FILE_MAX)
        l->file = (unsigned char*)malloc(l->size);
    if (l->file && (!ReadFile(hf, l->file, l->size, &got, NULL) || got != l->size))
    {
        free(l->file);
        l->file = NULL;
    }
    CloseHandle(hf);
    return l->file != NULL;
}

static void StartLoad(int type)
{
    Load* l = &s_load[type];
    memset(l, 0, sizeof(*l));
    l->job.run = ReadJob;
    l->job.user = (void*)(size_t)type;
    l->job.priority = STREAM_PRI_CHUNK;
    s_def[type].state = DEF_LOADING;
    Stream_Submit(&l->job);
}

/* 1 if n items of the given size at ofs lie inside the file */
static int Fits(DWORD size, DWORD ofs, DWORD n, DWORD item)
{
    return ofs <= size && n * item <= size - ofs;
}

static int Valid(const unsigned char* f, DWORD size)
{
    const MobHeader* h = (const MobHeader*)f;
    const MobPart*   p;
    const MobClip*   c;
    const MobKey*    k;
    DWORD need = 0;
    int   i;

    if (h->magic != MOB_MAGIC || h->version != MOB_VERSION ||
        h->header_size != sizeof(MobHeader) || h->file_size != size)
        return 0;
    if (h->part_count < 1 || h->part_count > MOB_MAX_PARTS ||
        h->drop_count > 3 || h->tex_format != MOB_TEX_P8 ||
        h->tex_size > 256 || h->tex_levels < 1 || h->tex_levels > 6)
        return 0;
    for (i = 0; i < h->tex_levels; i++)
        need += (DWORD)(h->tex_size >> i) * (DWORD)(h->tex_size >> i);
    if (h->tex_bytes != need ||
        !Fits(size, h->parts_ofs, h->part_count, sizeof(MobPart)) ||
        !Fits(size, h->clips_ofs, MOB_CLIPS, sizeof(MobClip)) ||
        !Fits(size, h->keys_ofs, h->key_count, sizeof(MobKey)) ||
        !Fits(size, h->verts_ofs, h->vert_count, sizeof(MobVertex)) ||
        !Fits(size, h->palette_ofs, 256, 4) ||
        !Fits(size, h->tex_ofs, h->tex_bytes, 1))
        return 0;
    p = (const MobPart*)(f + h->parts_ofs);
    for (i = 0; i < h->part_count; i++)
        if (p[i].parent >= i || p[i].first_vert + p[i].vert_count > h->vert_count)
            return 0;
    c = (const MobClip*)(f + h->clips_ofs);
    for (i = 0; i < MOB_CLIPS; i++)
        if (!c[i].ms || c[i].first_key + c[i].key_count > h->key_count) return 0;
    k = (const MobKey*)(f + h->keys_ofs);
    for (i = 0; i < h->key_count; i++)
        if (k[i].part >= h->part_count) return 0;
    return 1;
}

static void Drop(MobDef* d)
{
    if (d->vb) d->vb->Release();
    if (d->tex) d->tex->Release();
#if MOB_P8
    if (d->pal) d->pal->Release();
#endif
    if (d->data) free(d->data);
    memset(d, 0, sizeof(*d));
}

static int MakeTexture(MobDef* d, const unsigned char* f)
{
    const MobHeader*     h = &d->h;
    const unsigned char* src = f + h->tex_ofs;
    const DWORD*         pal = (const DWORD*)(f + h->palette_ofs);
    D3DLOCKED_RECT       lr;
    DWORD                n;
    int                  i;

#if MOB_P8
    {
        D3DCOLOR* dst;
        if (FAILED(g_pd3dDevice->CreatePalette(D3DPALETTE_256, &d->pal))) return 0;
        if (FAILED(d->pal->Lock(&dst, 0))) return 0;
        memcpy(dst, pal, 256 * 4);
        d->pal->Unlock();
    }
#endif
    if (FAILED(D3DXCreateTexture(g_pd3dDevice, h->tex_size, h->tex_size,
        h->tex_levels, 0, MOB_P8 ? D3DFMT_P8 : D3DFMT_A8R8G8B8,
        D3DPOOL_DEFAULT, &d->tex))) return 0;

    /* The file holds swizzled texels, so each level is one copy           */
    for (i = 0; i < h->tex_levels; i++)
    {
        n = (DWORD)(h->tex_size >> i) * (DWORD)(h->tex_size >> i);
        if (FAILED(d->tex->LockRect((UINT)i, &lr, NULL, 0))) return 0;
#if MOB_P8
        memcpy(lr.pBits, src, n);
#else
        {
            DWORD j;
            for (j = 0; j < n; j++) ((DWORD*)lr.pBits)[j] = pal[src[j]];
        }
#endif
        d->tex->UnlockRect((UINT)i);
        src += n;
    }
    return 1;
}

/* Main thread: turn the file into GPU objects and keep the animation data  */
static int Build(MobDef* d, const unsigned char* f, DWORD size)
{
    const MobHeader* h = (const MobHeader*)f;
    BYTE* p;
    DWORD parts, clips, keys;
    int   c, i;

    if (!Valid(f, size)) return 0;
    d->h = *h;
    parts = h->part_count * sizeof(MobPart);
    clips = MOB_CLIPS * sizeof(MobClip);
    keys = h->key_count * sizeof(MobKey);
    d->data = (unsigned char*)malloc(parts + clips + keys);
    if (!d->data) return 0;
    memcpy(d->data, f + h->parts_ofs, parts);
    memcpy(d->data + parts, f + h->clips_ofs, clips);
    memcpy(d->data + parts + clips, f + h->keys_ofs, keys);
    d->part = (const MobPart*)d->data;
    d->clip = (const MobClip*)(d->data + parts);
    d->key = (const MobKey*)(d->data + parts + clips);

    for (c = 0; c < MOB_CLIPS; c++)
        for (i = 0; i < d->clip[c].key_count; i++)
        {
            int n = d->clip[c].first_key + i;
            unsigned short* t = d->track[c][d->key[n].part];
            if (!t[1]) t[0] = (unsigned short)n;
            t[1]++;
        }

    if (FAILED(g_pd3dDevice->CreateVertexBuffer(
        h->vert_count * sizeof(MobVertex), 0, MOB_FVF, D3DPOOL_DEFAULT, &d->vb)))
        return 0;
    if (FAILED(d->vb->Lock(0, 0, &p, 0))) return 0;
    memcpy(p, f + h->verts_ofs, h->vert_count * sizeof(MobVertex));
    d->vb->Unlock();
    return MakeTexture(d, f);
}

static void Finish(int type, int ok)
{
    MobDef* d = &s_def[type];
    Load*   l = &s_load[type];

    if (ok > 0) ok = Build(d, l->file, l->size);
    if (l->file) { free(l->file); l->file = NULL; }
    if (ok > 0)
    {
        d->state = DEF_READY;
        d->used = GetTickCount();
    }
    else
    {
        Drop(d);
        d->state = DEF_FAILED;
        TraceN("mob file missing or damaged, type", type);
    }
}

const MobDef* Mobdef_Get(int type)
{
    MobDef* d = &s_def[type];
    if (d->state == DEF_EMPTY) StartLoad(type);
    if (d->state != DEF_READY) return NULL;
    d->used = GetTickCount();
    return d;
}

const MobDef* Mobdef_LoadNow(int type)
{
    MobDef* d = &s_def[type];
    if (d->state == DEF_EMPTY) StartLoad(type);
    if (d->state == DEF_LOADING) Finish(type, Stream_Wait(&s_load[type].job));
    return Mobdef_Get(type);
}

void Mobdef_Update(const int* live)
{
    int i, loaded = 0, oldest = -1;
    for (i = 0; i < MOB_TYPES; i++)
    {
        MobDef* d = &s_def[i];
        if (d->state == DEF_LOADING)
        {
            int r = Stream_Result(&s_load[i].job);
            if (r) { Finish(i, r); return; }        /* one per frame       */
        }
        if (d->state != DEF_READY) continue;
        loaded++;
        if (live[i]) d->used = GetTickCount();
        else if (oldest < 0 || (int)(d->used - s_def[oldest].used) < 0) oldest = i;
    }
    /* Give a species that was only just loaded time to spawn              */
    if (loaded > MOBDEF_KEEP && oldest >= 0 &&
        GetTickCount() - s_def[oldest].used > 10000)
        Drop(&s_def[oldest]);
}

void Mobdef_Shutdown(void)
{
    int i;
    for (i = 0; i < MOB_TYPES; i++)
    {
        if (s_def[i].state == DEF_LOADING) Stream_Cancel(&s_load[i].job);
        if (s_load[i].file) { free(s_load[i].file); s_load[i].file = NULL; }
        Drop(&s_def[i]);
    }
}

int Mobdef_Failed(void)
{
    int i, n = 0;
    for (i = 0; i < MOB_TYPES; i++) n += s_def[i].state == DEF_FAILED;
    return n;
}

int Mobdef_Loaded(void)
{
    int i, n = 0;
    for (i = 0; i < MOB_TYPES; i++) n += s_def[i].state == DEF_READY;
    return n;
}
