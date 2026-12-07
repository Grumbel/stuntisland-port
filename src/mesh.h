/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#ifndef STUNT_MESH_H
#define STUNT_MESH_H

/* Shape meshes from the game's RES archives. A shape id is the archive
 * id in the high byte and the resource index in the low byte. */

typedef struct {
    float *xyzrgb;
    int verts;
} Mesh;

/* res_dir is the directory that contains PLANES.RES. Missing files are
 * skipped. Returns 0 when the directory was opened. */
int mesh_load(const char *res_dir);
const Mesh *mesh_shape(unsigned shape);

#endif
