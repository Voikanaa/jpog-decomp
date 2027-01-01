#pragma once

namespace jpog
{

// A vertex of the system shader's meshes (TSysMesh::VERTEX_SIZE).
struct TerrainDecalVertex
{
	float x;
	float y;
	float z;
	unsigned int uiColour; // 0xAARRGGBB
	float u;
	float v;
};

static_assert(sizeof(TerrainDecalVertex) == 24);

} // namespace jpog
