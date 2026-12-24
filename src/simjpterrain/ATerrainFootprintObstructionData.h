#pragma once

// Which quarters of the cells under a building are blocked: [x][z], two for each cell along each side.
struct ATerrainFootprintObstructionData
{
	unsigned char m_aucObstructed[16][16];
};
