#pragma once

#include "toshi/render/TSceneObject.h"

// Models in the scene graph (TRenderInterface.dll): a TGFXFileObject holds the model, and its instances
// draw it.
namespace jpog
{
struct RendererPasses;
}

namespace Toshi
{

class TGFXFileInstanceObject;
class TModel;
class TModelInstance;

class TGFXFileObject : public TSceneObject
{
	JPOG_DECLARE_SCENE_CLASS()

	TGFXFileObject();
	~TGFXFileObject() override;

	void OnDestroy() override;
	bool Update(TScene& scene) override;
	bool Render(TScene& scene) override;
	virtual bool Create(char* path); // a `.tmd` file
	using TResource::Create;

	// Without a parent, the instance becomes a child of this object.
	TGFXFileInstanceObject* CreateInstance(const char* name, TResource* parent);
	TModel* GetModel();

private:
	TModel* m_pModel;
};

JPOG_ASSERT_SIZE(TGFXFileObject, 0x38);

// Its position is that of its TTransformObject, which it makes itself and becomes a child of.
class TGFXFileInstanceObject : public TSceneObject
{
	friend struct jpog::RendererPasses; // in the original a part of the game's ARenderer
	JPOG_DECLARE_SCENE_CLASS()

	TGFXFileInstanceObject();
	~TGFXFileInstanceObject() override;

	void DestroyResource() override; // with the transform
	void OnDestroy() override;
	bool Update(TScene& scene) override;
	bool Render(TScene& scene) override;
	virtual bool Create(TGFXFileObject* file);
	using TResource::Create;

	TGFXFileObject* GetGFXFile();
	TModelInstance* GetModelInstance();
	TTransformObject* GetTransformObject();

	bool IsVisibile();
	bool SetVisible(bool visible); // returns the old value
	// Fades the model out between two distances from the camera; it isn't drawn beyond the second. If they
	// are equal, the first Render sets them to the camera's near and far planes. The distances also
	// choose the LOD.
	void SetFade(float start, float end);
	bool GetDistanceAlphaFadeState();
	bool EnableDistanceAlphaFade(bool enable); // returns the old value

	// See TSkinShader::SetTextureStages and SetTextureAlphas. The `A` versions take arrays of four.
	void SetTextureStages(signed char stage0, signed char stage1, signed char stage2, signed char stage3);
	void SetTextureStagesA(signed char* stages);
	void GetTextureStages(signed char* stages);
	void SetTextureAlphas(unsigned char alpha0, unsigned char alpha1, unsigned char alpha2, unsigned char alpha3);
	void SetTextureAlphasA(unsigned char* alphas);
	void GetTextureAlphas(unsigned char* alphas);

	static void TSTDCALL ForceLowLOD(bool force); // has no effect

private:
	enum : unsigned int // our names
	{
		FLAG_VISIBLE_MODEL = 1,
		FLAG_DISTANCE_FADE = 2,
	};

	TGFXFileObject* m_pFile;
	TModelInstance* m_pModelInstance;
	TTransformObject* m_pTransform;
	unsigned int m_uiModelFlags;
	signed char m_aTextureStages[4];
	unsigned char m_aTextureAlphas[4];
	float m_fFadeStart;
	float m_fFadeEnd;

	TRENDER_DATA static bool sm_bForceLowLOD;
};

JPOG_ASSERT_SIZE(TGFXFileInstanceObject, 0x54);

} // namespace Toshi
