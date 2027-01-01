#pragma once

// A renderer of ours for the tests, and fakes of the resources that TRenderD3DInterface.dll and the
// shader DLLs provide. The fakes work with the original TRenderInterface too, whose layout is ours.
// They write what is done to them to s_aLog. The line shader is the real one, which needs no Direct3D.

#include "toshi/render/TIndexPoolResource.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TSpriteShader.h"
#include "toshi/render/TSysMesh.h"
#include "toshi/render/TTextureResource.h"
#include "toshi/render/TVertexPoolResource.h"

#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace jpog::test
{

inline std::vector<std::string> s_aLog;

template <class T> Toshi::TObject* TSTDCALL CreateFake()
{
	return new T();
}

template <class T> Toshi::TObject* TSTDCALL CreateFakeInPlace(void* memory)
{
	return new (memory) T();
}

inline void TSTDCALL InitialiseNothing()
{
}

// Registers a fake under the name of the class it stands for.
template <class T> struct FakeClass : Toshi::TClass
{
	FakeClass(const char* name, Toshi::TClass& parent)
	    : TClass(name, &parent, &CreateFake<T>, &CreateFakeInPlace<T>, &InitialiseNothing, &InitialiseNothing, 0x10000)
	{
	}
};

class FakeSkinMaterial : public Toshi::TSkinMaterial
{
public:
	bool Create(int blendMode) override
	{
		s_aLog.push_back("Create " + std::to_string(blendMode));
		m_iBlendMode = blendMode;
		return true;
	}
	void InitAlphaMaterial() override { s_aLog.push_back("InitAlphaMaterial"); }
};

class FakeSpriteMaterial : public Toshi::TSpriteMaterial
{
public:
	void SetBlendMode(int mode) override
	{
		s_aLog.push_back("SetBlendMode " + std::to_string(mode));
		TSpriteMaterial::SetBlendMode(mode);
	}
};

class FakeSysMaterial : public Toshi::TSysMaterial
{
public:
	void OnDestroy() override
	{
		TSysMaterial::OnDestroy();
		s_aLog.push_back("Destroy TSysMaterial");
	}
};

struct SysVertex
{
	float x, y, z;
	unsigned int uiColour;
	float u, v;
};
static_assert(sizeof(SysVertex) == Toshi::TSysMesh::VERTEX_SIZE);

// Keeps what the game writes to it.
class FakeSysMesh : public Toshi::TSysMesh
{
public:
	using TSysMesh::Create;
	bool Create(unsigned int, unsigned short maxVertices, unsigned short maxIndices) override
	{
		m_uiMaxVertices = maxVertices;
		m_uiMaxIndices = maxIndices;
		m_aVertices.resize(maxVertices);
		m_aIndices.resize(maxIndices);
		return true;
	}
	bool Lock(LockBuffer* buffer) override
	{
		buffer->oVertices.apStreams[0] = m_aVertices.data();
		buffer->oIndices.pIndices = m_aIndices.data();
		return true;
	}
	void Unlock(unsigned short numVertices, unsigned short numIndices) override
	{
		m_uiNumVertices = numVertices;
		m_uiNumIndices = numIndices;
	}
	bool Validate() override { return true; }
	void Invalidate() override {}
	bool Render() override
	{
		s_apRendered.push_back(this);
		return true;
	}
	void SetZBias(int) override {}

	static inline std::vector<FakeSysMesh*> s_apRendered;

	std::vector<SysVertex> m_aVertices;
	std::vector<unsigned short> m_aIndices;
	unsigned int m_uiNumVertices = 0;
	unsigned int m_uiNumIndices = 0;
};

inline FakeClass<FakeSysMaterial> s_oSysMaterialClass("TFakeSysMaterial", Toshi::TMaterial::m_sClass);
inline FakeClass<FakeSysMesh> s_oSysMeshClass("TFakeSysMesh", Toshi::TMesh::m_sClass);
inline FakeClass<FakeSkinMaterial> s_oSkinMaterialClass("TFakeSkinMaterial", Toshi::TMaterial::m_sClass);
inline FakeClass<FakeSpriteMaterial> s_oSpriteMaterialClass("TFakeSpriteMaterial", Toshi::TMaterial::m_sClass);

// A shader that logs when it is flushed and makes its materials as its children.
template <class Shader, class Material> class FakeShaderOf : public Shader
{
public:
	void Flush() override
	{
		s_aLog.push_back(std::string("Flush ") + this->GetName() +
		                 (Toshi::TRenderInterface_GetFlushShaderSorted() ? " sorted" : ""));
	}
	void Render(Toshi::TRenderPacket*) override {}

protected:
	Material* CreateFakeMaterial(const Toshi::TClass& type, const char* name)
	{
		s_aLog.push_back(std::string("CreateMaterial ") + (name == nullptr ? "(null)" : name));
		return static_cast<Material*>(this->GetRenderer()->CreateResource(&type, name, this));
	}
};

class FakeSkinShader : public FakeShaderOf<Toshi::TSkinShader, Toshi::TSkinMaterial>
{
public:
	Toshi::TSkinMaterial* CreateMaterial(const char* name) override
	{
		return CreateFakeMaterial(s_oSkinMaterialClass, name);
	}
	void SetSunTheta(float) override {}
	void SetSunIntensity(float) override {}
	void SetBetaRayMult(float) override {}
	void SetBetaMieMult(float) override {}
	void SetInscatteringMult(float) override {}
	void SetHG(float) override {}
	void SetReflectance(float) override {}
	float GetSunTheta() override { return {}; }
	float GetSunIntensity() override { return {}; }
	float GetBetaRayMult() override { return {}; }
	float GetBetaMieMult() override { return {}; }
	float GetInscatteringMult() override { return {}; }
	float GetHG() override { return {}; }
	float GetReflectance() override { return {}; }
	void EnableRenderEnvMap(bool) override {}
	bool IsHighEndSkinning() override { return {}; }
	void EnableHighEndSkinning(bool) override {}
	bool IsCapableHighEndSkinning() override { return {}; }
	bool IsLightScattering() override { return {}; }
	void SetLightScattering(bool) override {}
	bool IsAlphaBlendMaterial() override { return {}; }
	void SetAlphaBlendMaterial(bool) override {}
	Toshi::TSkinMesh* CreateMesh(const char*) override { return {}; }
	unsigned int SetTextureStages(int a, int b, int c, int d) override
	{
		s_aLog.push_back("SetTextureStages " + std::to_string(a) + " " + std::to_string(b) + " " + std::to_string(c) +
		                 " " + std::to_string(d));
		return 7;
	}
	unsigned int SetTextureAlphas(unsigned char a, unsigned char b, unsigned char c, unsigned char d) override
	{
		s_aLog.push_back("SetTextureAlphas " + std::to_string(a) + " " + std::to_string(b) + " " + std::to_string(c) +
		                 " " + std::to_string(d));
		return 11;
	}
	void SetTextureAlphasDirect(unsigned int alphas) override
	{
		s_aLog.push_back("SetTextureAlphasDirect " + std::to_string(alphas));
	}
	bool IsCapableScattering() override { return {}; }
	bool IsEnableRenderEnvMap() override { return {}; }
	float GetAlpha() const { return m_fAlpha; }
	unsigned int GetStages() const { return m_uiTextureStages; }
};

class FakeSysShader : public FakeShaderOf<Toshi::TSysShader, Toshi::TSysMaterial>
{
public:
	bool IsLightScattering() override { return {}; }
	void SetLightScattering(bool) override {}
	Toshi::TSysMaterial* CreateMaterial(const char* name) override
	{
		return CreateFakeMaterial(s_oSysMaterialClass, name);
	}
	Toshi::TSysMesh* CreateMesh(const char* name) override
	{
		return static_cast<Toshi::TSysMesh*>(GetRenderer()->CreateResource(&s_oSysMeshClass, name, this));
	}
};

class FakeSpriteShader : public FakeShaderOf<Toshi::TSpriteShader, Toshi::TSpriteMaterial>
{
public:
	Toshi::TSpriteMaterial* CreateMaterial(const char* name) override
	{
		return CreateFakeMaterial(s_oSpriteMaterialClass, name);
	}
	bool Create() override { return TShader::Create(); }
	Toshi::TSpriteMesh* CreateMesh(int, int&) override { return {}; }
	Toshi::TSpriteMesh* CreateMesh(const char*) override { return {}; }
	void SetAlphaTestEnabled(bool) override {}
	void SetAlphaBlendEnabled(bool) override {}
	void SetDepthWriteEnabled(bool) override {}
	void SetDepthReadEnabled(bool) override {}
	void SetClipEnabled(bool) override {}
	void SetAlphaTest(CompareFunction, float) override {}
	void SetAlphaBlendMode(BlendMode, BlendMode) override {}
	void SetAlphaBlendOp(BlendOp) override {}
	void SetDepthTest(CompareFunction) override {}
	void SetClip(Toshi::TVector2, Toshi::TVector2) override {}
	void RenderString(const Toshi::TWString&, const Toshi::TVector2&) override {}
	void RenderString(const Toshi::TWString&, const Toshi::TVector2&, const Toshi::TVector2&, float, float) override {}
	void BeginMeshGeneration() override {}
	void EndMeshGeneration() override {}
};

class FakeTexture : public Toshi::TTextureResource
{
public:
	int GetWidth() override { return m_iWidth; }
	int GetHeight() override { return m_iHeight; }
	using TTextureResource::Create;
	bool Create(const char*, unsigned int) override { return true; }
	bool Create(void*, unsigned int, unsigned int, unsigned int, unsigned int) override { return true; }

	// The pixels, if a test gives it some.
	bool Lock(LOCKSTATE& state) override
	{
		state = {m_iPitch, m_aPixels.data()};
		m_iLocks += !m_aPixels.empty();
		return !m_aPixels.empty();
	}
	void Unlock() override { --m_iLocks; }

	int m_iWidth = 0;
	int m_iHeight = 0;
	int m_iPitch = 0;
	int m_iLocks = 0;
	std::vector<unsigned char> m_aPixels;
	std::vector<unsigned char> m_aData; // what it was made from
};

inline FakeClass<FakeTexture> s_oTextureClass("TFakeTexture", Toshi::TTextureResource::m_sClass);

class FakeTextureFactory : public Toshi::TTextureFactory
{
public:
	Toshi::TTextureResource* CreateTextureFromFile(const char* name, unsigned int) override
	{
		return s_bHasFiles
		           ? Create("CreateTextureFromFile", name, static_cast<unsigned int>(std::strlen(name)), 0, 0, {})
		           : nullptr;
	}
	Toshi::TTextureResource* CreateTextureFromMemory(void* data, unsigned int size, unsigned int flags,
	                                                 unsigned int width, unsigned int height) override
	{
		return Create("CreateTextureFromMemory", data, size, width, height, {flags});
	}
	Toshi::TTextureResource* CreateEx(void* data, unsigned int size, unsigned int width, unsigned int height,
	                                  unsigned int levels, Toshi::TTEXTURERESOURCEFORMAT format,
	                                  unsigned int flags) override
	{
		Toshi::TTextureResource* texture =
		    Create("CreateEx", data, size, width, height, {levels, static_cast<unsigned int>(format), flags});
		if (format == Toshi::TEXTUREFORMAT_A1R5G5B5) // the game can change it
		{
			auto& fake = static_cast<FakeTexture&>(*texture);
			fake.m_aPixels = fake.m_aData;
			fake.m_iPitch = static_cast<int>(width) * 2;
		}
		return texture;
	}

	static inline bool s_bHasFiles = false; // with their names as what they were made from

private:
	using TResource::Create;
	Toshi::TTextureResource* Create(const char* what, const void* data, unsigned int size, unsigned int width,
	                                unsigned int height, std::initializer_list<unsigned int> others)
	{
		unsigned int checksum = size;
		for (unsigned int i = 0; i + 4 <= size; i += 4)
		{
			unsigned int word;
			std::memcpy(&word, static_cast<const unsigned char*>(data) + i, 4);
			checksum = (checksum << 5 | checksum >> 27) ^ word;
		}
		std::string line = what;
		for (const unsigned int value : {checksum, size, width, height})
			line += " " + std::to_string(value);
		for (const unsigned int value : others)
			line += " " + std::to_string(value);
		s_aLog.push_back(line);
		auto* texture = static_cast<FakeTexture*>(GetRenderer()->CreateResource(&s_oTextureClass, nullptr, this));
		texture->m_iWidth = static_cast<int>(width);
		texture->m_iHeight = static_cast<int>(height);
		texture->m_aData.assign(static_cast<const unsigned char*>(data),
		                        static_cast<const unsigned char*>(data) + size);
		return texture;
	}
};

class FakeVertexFactory : public Toshi::TVertexFactoryResourceInterface
{
public:
	Toshi::TVertexPoolResourceInterface* CreatePool(unsigned short, unsigned int) override { return nullptr; }
};

class FakeIndexFactory : public Toshi::TIndexFactoryResourceInterface
{
public:
	Toshi::TIndexPoolResourceInterface* CreatePool(unsigned short, unsigned int) override { return nullptr; }
};

class FakeScene : public Toshi::TNullResource
{
};

inline FakeClass<FakeSkinShader> s_oSkinShaderClass("TSkinShaderHAL", Toshi::TShader::m_sClass);
inline FakeClass<FakeTextureFactory> s_oTextureFactoryClass("TTextureFactoryHAL", Toshi::TTextureFactory::m_sClass);
inline FakeClass<FakeVertexFactory> s_oVertexFactoryClass("TVertexFactoryResource",
                                                          Toshi::TVertexFactoryResourceInterface::m_sClass);
inline FakeClass<FakeIndexFactory> s_oIndexFactoryClass("TIndexFactoryResource",
                                                        Toshi::TIndexFactoryResourceInterface::m_sClass);
inline FakeClass<FakeSpriteShader> s_oSpriteShaderClass("TSpriteShaderHAL", Toshi::TShader::m_sClass);
inline FakeClass<FakeScene> s_oSceneClass("TScene", Toshi::TResource::m_sClass);

class FakeRenderContext : public Toshi::TRenderContext
{
public:
	using TRenderContext::TRenderContext;
	void Update() override {}
};

class FakeRenderer : public Toshi::TRenderInterface
{
public:
	~FakeRenderer() override { DestroyAllResources(); }

	bool CreateDisplay(const DisplayParams* params) override { return TRenderInterface::CreateDisplay(params); }
	bool DestroyDisplay() override { return TRenderInterface::DestroyDisplay(); }
	bool Update(float deltaTime) override { return TRenderInterface::Update(deltaTime); }
	bool BeginScene() override { return TRenderInterface::BeginScene(); }
	bool EndScene() override { return TRenderInterface::EndScene(); }
	Toshi::TRenderAdapter::Mode::Device* GetCurrentDevice() const override { return nullptr; }
	const DisplayParams* GetCurrentDisplayParams() const override { return s_pDisplay; }
	Toshi::TRenderContext* CreateRenderContext() override { return new FakeRenderContext(*this); }
	Toshi::TRenderCapture* CreateCapture() override { return s_pCapture; }
	void DestroyCapture(Toshi::TRenderCapture*) override {}
	Toshi::TModel* CreateModel(const char*, bool) override { return nullptr; }

	bool CreateSystemResources() override
	{
		// The class registered last is the one found, so these hide the real ones, which need Direct3D.
		static FakeClass<FakeTextureFactory> s_oTextures("TTextureFactoryHAL", Toshi::TTextureFactory::m_sClass);
		static FakeClass<FakeSkinShader> s_oSkinShader("TSkinShaderHAL", Toshi::TShader::m_sClass);
		static FakeClass<FakeSpriteShader> s_oSpriteShader("TSpriteShaderHAL", Toshi::TShader::m_sClass);
		static FakeClass<FakeSysShader> s_oSysShader("TSysShaderHAL", Toshi::TShader::m_sClass);
		return TRenderInterface::CreateSystemResources();
	}
	static inline const DisplayParams* s_pDisplay = nullptr;
	static inline Toshi::TRenderCapture* s_pCapture = nullptr;

	using TRenderInterface::DestroyShaders;
	using TRenderInterface::DestroySystemResources;
};

} // namespace jpog::test
