#pragma once

#include <span>

// How the vertices of a terrain mesh (16 x 16 elements) make triangles. The terrain decides the order of the vertices.
namespace jpog
{

struct TerrainStrip // a triangle strip
{
	std::span<const unsigned short> aIndices;
	unsigned int uiNumVertices; // the highest index
};

struct TerrainGridVertex
{
	float x;
	float z;
};
// The positions of the vertices in a mesh, 0 to 16.
std::span<const TerrainGridVertex> GetTerrainGrid();

// The whole mesh at a level of detail, 0 (the finest) to 3. For when all four neighbours have the same.
TerrainStrip GetTerrainStrip(unsigned int lod);
// The quarter of the mesh on a side, without gaps to a neighbour that has the same or a coarser level of detail.
TerrainStrip GetTerrainSideStrip(unsigned int lod, unsigned int neighbourLod, unsigned int side);

} // namespace jpog
