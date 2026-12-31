// Which part of its texture each corner of a mesh belongs to. One texture often holds the pictures of several things side by side. The smaller copies
// of it mix dots that lie together, so near a part's edge they have its neighbour's colour. The shader keeps away from that edge.
#pragma once

#include "mesh_programs.h"

// The whole texture, or one that repeats: there is no edge to keep away from. Otherwise a byte each for left, top, right and bottom, 255 is all of it.
#define WHOLE_TEXTURE 0xFFFF0000u

// Fills MeshVertex.part for some triangles that use one texture, and only the vertices from `first` on. Triangles that share a place in the texture
// are one part.
void find_texture_parts(MeshVertex *all_vertices, uint32_t first, uint32_t vertex_count, const uint32_t *corners, uint32_t corner_count);
