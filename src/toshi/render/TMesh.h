#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TResource.h"

namespace Toshi
{

class TMaterial;

// Something to draw with a shader and a material (TRenderInterface.dll).
class TMesh : public TResource
{
public:
	TMesh();
	TMesh(const TMesh& other);
	~TMesh() override;

	TClass& GetClass() const override;
	virtual bool Render() = 0;

	TMaterial* GetMaterial();
	TShader* GetShader();

	TRENDER_DATA static TClass m_sClass;

protected:
	void SetMaterial(TMaterial* material);
	void SetShader(TShader* shader);

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TMaterial* m_pMaterial;
	TShader* m_pShader;
};

JPOG_ASSERT_SIZE(TMesh, 0x38);

} // namespace Toshi
