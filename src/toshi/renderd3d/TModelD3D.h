#pragma once

#include "common/layout.h"
#include "toshi/render/TModel.h"

namespace Toshi
{

// A model whose meshes are drawn by the skin shader (TRenderD3DInterface.dll).
class TModelD3D : public TModel
{
public:
	TModelD3D();
	~TModelD3D() override;

	bool Create(const char* path, bool load) override;
	void Delete() override;
	bool Load(const char* path) override;
	void Unload() override;

protected:
	bool LoadTMDHAL(TFile* file) override; // the meshes
};

JPOG_ASSERT_SIZE(TModelD3D, 0x90);

} // namespace Toshi
