/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#ifndef STUNT_MESH_H
#define STUNT_MESH_H

#include <stdint.h>

/* Shape meshes from the game's RES archives. A shape id is the archive
 * id in the high byte and the model index in the low byte. Model 0 is
 * the archive directory and model 1 is the name table. Model N (N >= 2)
 * is RS member N-2. */

typedef struct {
    float *xyzrgb;
    int verts;
} Mesh;

/* res_dir is the directory that contains PLANES.RES. Missing files are
 * skipped. Returns 0 when the directory was opened. */
int mesh_load(const char *res_dir);
const Mesh *mesh_shape(unsigned shape);

typedef struct {
    uint16_t propeller_speed;
    uint16_t propeller_angle;
    uint16_t gear_angle;
    uint16_t object_parameter;
} MeshRuntime;

/* Animated geometry is valid until the next runtime lookup of this shape. */
const Mesh *mesh_shape_at(unsigned shape, MeshRuntime runtime);

/* Palette index from SPRITES.RES. Returns 0 when that table is absent
 * or the index is outside it, and leaves rgb unchanged. */
int mesh_color(int index, float rgb[3]);

/* World-down Y added to a scenery model's origin. The model header
 * stores the word at file offset 4 and the shift at file byte 6.
 * Zero when the shape is not a mesh. */
int32_t mesh_y_bias(unsigned shape);

#endif
