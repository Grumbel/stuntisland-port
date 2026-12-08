/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

/* The static island is a node tree in STUNT.EXE's stack segment.
 * Loaded at segment 1000h, SS is 3E3Ah and the bytes sit at image
 * offset 2E3A0h. [bp+0] is twice the node type (jmp [bx+2e2e]).
 * A terrain patch's near pointers are offsets in the renderer data
 * segment (318bh, image 218B0h). The int16 at record +4, +6, +8 and
 * the tree's translation words are 10-foot units, the high half of a
 * world coordinate. Scenery is a RES model at the accumulated
 * translation, with no per-instance rotation. */

#include "island.h"

#include "mesh.h"
#include "mz.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IMAGE_CAP (512 * 1024)
#define VERT_MAX 2000000

static float *scenery_rank[MESH_PAINTER_RANKS];
static int scenery_rank_count[MESH_PAINTER_RANKS];
static int scenery_rank_cap[MESH_PAINTER_RANKS];
static float *terrain;
static int terrain_count;
static int terrain_cap;
static float *visible;
static int visible_cap;

typedef struct {
    int16_t nx, ny, nz;
    uint32_t d;
    int begin;
    int count;
} Patch;

static Patch *patches;
static int patch_count;
static int patch_cap;

static int ensure_buf(float **buf, int *count, int *cap, int extra)
{
    if (extra < 0 || *count > VERT_MAX - extra)
        return 0;
    if (*count + extra <= *cap)
        return 1;
    int next = *cap ? *cap * 2 : 4096;
    while (next < *count + extra && next < VERT_MAX)
        next *= 2;
    if (next > VERT_MAX)
        next = VERT_MAX;
    if (next < *count + extra)
        return 0;
    float *grown = realloc(*buf, (size_t)next * 6 * sizeof(float));
    if (!grown)
        return 0;
    *buf = grown;
    *cap = next;
    return 1;
}

static void put(float *buf, int *count, float x, float y, float z, float r, float g, float b)
{
    float *v = &buf[*count * 6];
    v[0] = x;
    v[1] = y;
    v[2] = z;
    v[3] = r;
    v[4] = g;
    v[5] = b;
    (*count)++;
}

static uint16_t u16_at(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static int16_t s16_at(const uint8_t *p)
{
    return (int16_t)u16_at(p);
}

typedef struct {
    const uint8_t *base;
    size_t size;
    const uint8_t *image;
    size_t image_size;
    size_t vertex_base;
    uint8_t *seen;
    int32_t tx, ty, tz;
    int depth;
} Walk;

static void walk(Walk *w, unsigned off);

static void walk_child(Walk *w, unsigned child)
{
    /* Offset 0 is the root. A child of 0 means there is no child. */
    if (child)
        walk(w, child);
}

static void emit_terrain(Walk *w, unsigned off)
{
    if (off + 0x14 > w->size)
        return;
    int color = u16_at(w->base + off + 0x0e);
    int count = u16_at(w->base + off + 0x10);
    if (color == 0 || count < 3 || count > 12)
        return;
    if (off + 0x12 + (unsigned)count * 2 > w->size)
        return;
    float xyz[12][3];
    for (int i = 0; i < count; i++) {
        /* 3ce3 loads the pointer from SS, then reads the record with
         * DS = the renderer segment. Offset 0 is the first vertex. */
        unsigned ptr = u16_at(w->base + off + 0x12 + (unsigned)i * 2);
        size_t at = w->vertex_base + ptr;
        if (at + 10 > w->image_size)
            return;
        int vx = s16_at(w->image + at + 4);
        int vy = s16_at(w->image + at + 6);
        int vz = s16_at(w->image + at + 8);
        xyz[i][0] = (float)vx * 10.f + 100000.f;
        xyz[i][1] = (float)-vy * 10.f;
        xyz[i][2] = (float)vz * 10.f + 100000.f;
    }
    float rgb[3] = {0.55f, 0.62f, 0.48f};
    mesh_color(color & 0xff, rgb);
    int begin = terrain_count;
    int tris = count - 2;
    if (!ensure_buf(&terrain, &terrain_count, &terrain_cap, tris * 3))
        return;
    for (int i = 1; i < count - 1; i++) {
        const int tri[3] = {0, i, i + 1};
        for (int k = 0; k < 3; k++)
            put(terrain, &terrain_count, xyz[tri[k]][0], xyz[tri[k]][1], xyz[tri[k]][2],
                rgb[0], rgb[1], rgb[2]);
    }
    if (patch_count >= patch_cap) {
        int next = patch_cap ? patch_cap * 2 : 64;
        Patch *grown = realloc(patches, (size_t)next * sizeof(Patch));
        if (!grown)
            return;
        patches = grown;
        patch_cap = next;
    }
    /* 7986 draws the patch only when normal·eye_high − d < 0. */
    Patch *patch = &patches[patch_count++];
    patch->nx = s16_at(w->base + off + 4);
    patch->ny = s16_at(w->base + off + 6);
    patch->nz = s16_at(w->base + off + 8);
    patch->d = (uint32_t)u16_at(w->base + off + 0x0a) |
               ((uint32_t)u16_at(w->base + off + 0x0c) << 16);
    patch->begin = begin;
    patch->count = terrain_count - begin;
}

static MeshBillboard *scenery_billboards;
static int scenery_billboard_count;
static int scenery_billboard_cap;

static void emit_model(Walk *w, unsigned shape)
{
    const Mesh *mesh = mesh_shape(shape);
    if (!mesh)
        return;
    int64_t world_y = ((int64_t)w->ty << 16) + mesh_y_bias(shape);
    float ox = (float)w->tx * 10.f + 100000.f;
    float oy = -(float)world_y / 6553.6f;
    float oz = (float)w->tz * 10.f + 100000.f;
    int begin = 0;
    for (int rank = 0; rank < MESH_PAINTER_RANKS; rank++) {
        int n = mesh->rank_verts[rank];
        if (!n)
            continue;
        if (!ensure_buf(&scenery_rank[rank], &scenery_rank_count[rank],
                        &scenery_rank_cap[rank], n))
            return;
        for (int i = 0; i < n; i++) {
            const float *s = &mesh->xyzrgb[(begin + i) * 6];
            put(scenery_rank[rank], &scenery_rank_count[rank],
                s[0] + ox, s[1] + oy, s[2] + oz, s[3], s[4], s[5]);
        }
        begin += n;
    }
    if (scenery_billboard_count + mesh->billboard_count > scenery_billboard_cap) {
        int next = scenery_billboard_cap * 2 + mesh->billboard_count;
        MeshBillboard *grown = realloc(scenery_billboards, (size_t)next * sizeof *grown);
        if (!grown)
            return;
        scenery_billboards = grown;
        scenery_billboard_cap = next;
    }
    for (int i = 0; i < mesh->billboard_count; i++) {
        MeshBillboard sprite = mesh->billboards[i];
        sprite.x += ox;
        sprite.y += oy;
        sprite.z += oz;
        scenery_billboards[scenery_billboard_count++] = sprite;
    }
}

static void walk(Walk *w, unsigned off)
{
    if ((off & 1) || off + 2 > w->size || w->seen[off] || w->depth >= 128)
        return;
    w->seen[off] = 1;
    unsigned type = u16_at(w->base + off);
    w->depth++;
    switch (type) {
    case 0:
        if (off + 10 <= w->size) {
            int32_t sx = w->tx, sy = w->ty, sz = w->tz;
            w->tx += s16_at(w->base + off + 2);
            w->ty += s16_at(w->base + off + 4);
            w->tz += s16_at(w->base + off + 6);
            walk_child(w, u16_at(w->base + off + 8));
            w->tx = sx;
            w->ty = sy;
            w->tz = sz;
        }
        break;
    case 2:
        /* LOD sphere. The coarse model id is at +2. Always take the
         * detailed child so a model is not drawn twice. */
        if (off + 10 <= w->size)
            walk_child(w, u16_at(w->base + off + 8));
        break;
    case 4:
        if (off + 6 <= w->size) {
            walk_child(w, u16_at(w->base + off + 2));
            walk_child(w, u16_at(w->base + off + 4));
        }
        break;
    case 6:
    case 8:
    case 16:
    case 18:
        if (off + 6 <= w->size) {
            walk_child(w, u16_at(w->base + off + 2));
            walk_child(w, u16_at(w->base + off + 4));
        }
        break;
    case 10:
        if (off + 4 <= w->size) {
            unsigned shape = u16_at(w->base + off + 2);
            if (shape)
                emit_model(w, shape);
        }
        break;
    case 12:
        if (off + 16 <= w->size) {
            walk_child(w, u16_at(w->base + off + 0x0c));
            walk_child(w, u16_at(w->base + off + 0x0e));
        }
        break;
    case 14:
        emit_terrain(w, off);
        if (off + 4 <= w->size)
            walk_child(w, u16_at(w->base + off + 2));
        break;
    case 20: {
        unsigned p = off + 2;
        while (p + 6 <= w->size) {
            unsigned child = u16_at(w->base + p);
            if (child)
                walk(w, child);
            if (u16_at(w->base + p + 4) == 0) {
                walk_child(w, u16_at(w->base + p + 2));
                break;
            }
            p += 2;
        }
        break;
    }
    case 22:
        if (off + 8 <= w->size) {
            int32_t sx = w->tx, sz = w->tz;
            w->tx += s16_at(w->base + off + 2);
            w->tz += s16_at(w->base + off + 4);
            walk_child(w, u16_at(w->base + off + 6));
            w->tx = sx;
            w->tz = sz;
        }
        break;
    default:
        break;
    }
    w->depth--;
}

/* 1f59:3ce3 begins mov ax, <renderer DS> / mov ds, ax / lodsw es: / push ax / mov di, 4450h. */
static size_t find_vertex_base(const uint8_t *image, size_t size)
{
    const uint8_t sig[] = {0x8e, 0xd8, 0x26, 0xad, 0x50, 0xbf, 0x50, 0x44};
    for (size_t i = 3; i + sizeof sig <= size; i++) {
        if (image[i - 3] != 0xb8 || memcmp(image + i, sig, sizeof sig) != 0)
            continue;
        unsigned seg = (unsigned)image[i - 2] | ((unsigned)image[i - 1] << 8);
        if (seg < 0x1000)
            return (size_t)-1;
        return (size_t)(seg - 0x1000) * 16;
    }
    return (size_t)-1;
}

static size_t find_world(const uint8_t *image, size_t size, uint16_t ss)
{
    if (ss >= 0x1000) {
        size_t off = (size_t)(ss - 0x1000) * 16;
        if (off + 2 <= size && image[off] == 0x04 && image[off + 1] == 0x00)
            return off;
    }
    const uint8_t sig[] = {0x04, 0x00, 0x06, 0x00, 0x22, 0x06};
    for (size_t i = 0; i + sizeof sig <= size; i++) {
        if (memcmp(image + i, sig, sizeof sig) == 0)
            return i;
    }
    return (size_t)-1;
}

int island_load_exe(const char *exe_path)
{
    FILE *file = fopen(exe_path, "rb");
    if (!file)
        return -1;
    if (fseek(file, 0, SEEK_END)) {
        fclose(file);
        return 1;
    }
    long length = ftell(file);
    if (length <= 0 || length > 20000000) {
        fclose(file);
        return 1;
    }
    rewind(file);
    uint8_t *packed = malloc((size_t)length);
    if (!packed || fread(packed, 1, (size_t)length, file) != (size_t)length) {
        free(packed);
        fclose(file);
        return 1;
    }
    fclose(file);

    uint8_t *image = malloc(IMAGE_CAP);
    if (!image) {
        free(packed);
        return 1;
    }
    MzEntry entry;
    const char *err = mz_load_lz91(packed, (size_t)length, 0x1000, image, IMAGE_CAP, &entry);
    free(packed);
    if (err) {
        fprintf(stderr, "stunt-film: %s\n", err);
        free(image);
        return 1;
    }
    size_t world = find_world(image, entry.image_size, entry.ss);
    size_t vertex_base = find_vertex_base(image, entry.image_size);
    if (world == (size_t)-1 || vertex_base == (size_t)-1 ||
        world + 2 > entry.image_size || vertex_base >= entry.image_size ||
        u16_at(image + world) != 0x0004) {
        free(image);
        return 1;
    }
    size_t span = entry.image_size - world;
    uint8_t *seen = calloc(span, 1);
    if (!seen) {
        free(image);
        return 1;
    }
    free(scenery_billboards);
    scenery_billboards = NULL;
    scenery_billboard_count = scenery_billboard_cap = 0;
    for (int rank = 0; rank < MESH_PAINTER_RANKS; rank++) {
        free(scenery_rank[rank]);
        scenery_rank[rank] = NULL;
        scenery_rank_count[rank] = 0;
        scenery_rank_cap[rank] = 0;
    }
    free(terrain);
    free(visible);
    free(patches);
    terrain = visible = NULL;
    terrain_count = 0;
    terrain_cap = visible_cap = 0;
    patches = NULL;
    patch_count = patch_cap = 0;
    Walk walk_state = {
        .base = image + world,
        .size = span,
        .image = image,
        .image_size = entry.image_size,
        .vertex_base = vertex_base,
        .seen = seen,
    };
    walk(&walk_state, 0);
    free(seen);
    free(image);
    int scenery_n = 0;
    for (int rank = 0; rank < MESH_PAINTER_RANKS; rank++)
        scenery_n += scenery_rank_count[rank];
    return (scenery_n || scenery_billboard_count || terrain_count) ? 0 : 1;
}

const float *island_scenery(int rank, int *count)
{
    if (rank < 0 || rank >= MESH_PAINTER_RANKS) {
        if (count)
            *count = 0;
        return NULL;
    }
    if (count)
        *count = scenery_rank_count[rank];
    return scenery_rank[rank];
}

const MeshBillboard *island_billboards(int *count)
{
    *count = scenery_billboard_count;
    return scenery_billboards;
}

/* floor(v) without libm, for a value that fits in an int. */
static int floor_int(double v)
{
    int i = (int)v;
    if ((double)i > v)
        i--;
    return i;
}

/* The eye high word is the 10-foot half of a world coordinate. */
static int high_horiz(float feet)
{
    return floor_int(((double)feet - 100000.0) / 10.0);
}

static int high_alt(float feet)
{
    return floor_int(-(double)feet / 10.0);
}

const float *island_terrain(float eye_x, float eye_y, float eye_z, int *count)
{
    int ex = high_horiz(eye_x);
    int ey = high_alt(eye_y);
    int ez = high_horiz(eye_z);
    int n = 0;
    for (int i = 0; i < patch_count; i++) {
        Patch *p = &patches[i];
        uint32_t acc = (uint32_t)(int32_t)(p->nx * (int16_t)ex);
        acc += (uint32_t)(int32_t)(p->ny * (int16_t)ey);
        acc += (uint32_t)(int32_t)(p->nz * (int16_t)ez);
        uint32_t rel = acc - p->d;
        if ((int32_t)rel >= 0)
            continue;
        if (!ensure_buf(&visible, &n, &visible_cap, p->count))
            break;
        memcpy(visible + n * 6, terrain + p->begin * 6,
               (size_t)p->count * 6 * sizeof(float));
        n += p->count;
    }
    if (count)
        *count = n;
    return visible;
}
