// The functions of ASimJPTerrain that are next to its constructor, which needs the one of TTerrainInterface (#66).
#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPTerrain.h"

void ASimJPTerrain::SetKernel(Toshi::TKernelInterface*)
{
}

void ASimJPTerrain::LoadTerrainTextures()
{
}

bool ASimJPTerrain::Serialise(Toshi::TFile* file)
{
	return GetHeightField()->Serialise(file);
}

bool ASimJPTerrain::Deserialise(Toshi::TFile* file)
{
	GetHeightField()->Deserialise(file);
	return false;
}

void ASimJPTerrain::GenerateIslaNublar()
{
}

void ASimJPTerrain::GenerateCustom(unsigned int, float, float, float, float, int, int, int, int, int, float, float,
                                   float)
{
}

void ASimJPTerrain::Copy(ASimJPHeightFieldGeneration* source)
{
	static_cast<ASimJPHeightField*>(GetHeightField())->Copy(source);
}
