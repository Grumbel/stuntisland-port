/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#ifndef STUNT_ISLAND_H
#define STUNT_ISLAND_H

#include "mesh.h"

/* The static island stored in STUNT.EXE. Vertices are absolute Y-up
 * feet, six floats each (position, then color). */

/* 0 when the island was loaded. -1 when the file is missing, with no
 * message. Any other nonzero value means the image did not unpack or
 * has no world tree. An unpack error is printed. */
int island_load_exe(const char *exe_path);

/* Scenery models for one painter rank. Rank 0 is the model surface.
 * A later rank lies on an earlier polygon. The count is the number
 * of vertices. The pointer is stable until the next load. */
const float *island_scenery(int rank, int *count);
const MeshBillboard *island_billboards(int *count);

/* Terrain on the camera's side of each patch plane. eye is absolute
 * Y-up feet, the same space as a film pose. The pointer is valid
 * until the next call. */
const float *island_terrain(float eye_x, float eye_y, float eye_z, int *count);

#endif
