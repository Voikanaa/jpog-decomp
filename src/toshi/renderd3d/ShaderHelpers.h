#pragma once

// What the shader DLLs (Shaders/D3D) have in common.

#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/ShaderAssembler.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderAdapter.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"
#include "toshi/renderd3d/TTextureResourceHAL.h"

#include <bit>
#include <cstdint>
#include <vector>

namespace jpog
{

constexpr unsigned long NO_SHADER = 0xFFFFFFFF;

// The engine's headers have the abstract classes (TSysShader, TSpriteMesh, ...), but each shader DLL registers its own.
class AbstractClass : public Toshi::TClass
{
public:
	AbstractClass(const char* name, Toshi::TClass& parent)
	    : TClass(name, &parent, CreateNothing, CreateNothingInPlace, DoNothing, DoNothing, 0x10000)
	{
	}

private:
	static Toshi::TObject* TSTDCALL CreateNothing() { return nullptr; }
	static Toshi::TObject* TSTDCALL CreateNothingInPlace(void*) { return nullptr; }
	static void TSTDCALL DoNothing() {}
};

// The sun and the air that a shader has functions for but doesn't use: it takes those of the render context.
// Make it when it is first used, because it needs the renderer's constants.
struct UnusedSky
{
	Toshi::TSun oSun{1.45f, Toshi::TMath::PI * 0.25f};
	Toshi::TAtmosphere oAtmosphere{0.5f, 0.5f, 7.5f, 0.5f, -0.25f};
	float fReflectance = 8.1f;
};

// Only until the end of the statement, as the shader is assembled there.
inline const DWORD* GetTokens(const std::vector<std::uint32_t>& shader)
{
	static_assert(sizeof(DWORD) == sizeof(std::uint32_t));
	return reinterpret_cast<const DWORD*>(shader.data());
}

inline unsigned int GetVertexShaderUsage(Toshi::TRenderInterface* renderer)
{
	return renderer->GetCurrentDevice()->SupportsHardwareTransfomations() ? 0 : D3DUSAGE_SOFTWAREPROCESSING;
}

inline unsigned long CreatePixelShader(IDirect3DDevice8* device, const char* source)
{
	DWORD shader;
	return SUCCEEDED(device->CreatePixelShader(GetTokens(AssembleShader(source)), &shader)) ? shader : NO_SHADER;
}

inline void DeletePixelShader(IDirect3DDevice8* device, unsigned long& shader)
{
	if (shader != NO_SHADER)
		device->DeletePixelShader(shader);
	shader = NO_SHADER;
}

inline const D3DMATRIX* ToD3D(const Toshi::TMatrix44& matrix)
{
	return reinterpret_cast<const D3DMATRIX*>(&matrix);
}

// What the graphics card can do; all zero without Direct3D.
inline D3DCAPS8 GetCaps(Toshi::TRenderD3DInterface& renderer)
{
	D3DCAPS8 caps = {};
	if (IDirect3DDevice8* device = renderer.GetD3DDevice())
		device->GetDeviceCaps(&caps);
	else if (IDirect3D8* d3d = renderer.GetD3DInterface())
		d3d->GetDeviceCaps(0, D3DDEVTYPE_HAL, &caps);
	return caps;
}

// `a` first, then `b`. D3DX adds in another order than TMatrix44, which changes the last bit.
inline Toshi::TMatrix44 MultiplyLikeD3DX(const Toshi::TMatrix44& a, const Toshi::TMatrix44& b)
{
	Toshi::TMatrix44 result;
	for (unsigned int row = 0; row < 4; ++row)
	{
		for (unsigned int column = 0; column < 4; ++column)
		{
			const float sum02 = a(row, 0) * b(0, column) + a(row, 2) * b(2, column);
			const float sum13 = a(row, 1) * b(1, column) + a(row, 3) * b(3, column);
			result(row, column) = sum02 + sum13;
		}
	}
	return result;
}

// Shaders want the columns of a matrix.
inline void SetMatrix(IDirect3DDevice8* device, DWORD firstRegister, const Toshi::TMatrix44& matrix)
{
	Toshi::TMatrix44 transposed;
	transposed.Transpose(matrix);
	device->SetVertexShaderConstant(firstRegister, &transposed, 4);
}

inline void SetConstant(IDirect3DDevice8* device, DWORD index, const Toshi::TVector4& value)
{
	device->SetVertexShaderConstant(index, &value, 1);
}

inline DWORD GetBits(float value)
{
	return std::bit_cast<DWORD>(value);
}

inline DWORD GetFogColour(const Toshi::TRenderContext& context)
{
	const auto channel = [](float value) { return static_cast<DWORD>(static_cast<std::int64_t>(value * 255.0f)); };
	const Toshi::TVector4& colour = context.GetFogColour();
	return 0xFF000000 | channel(colour.x) << 16 | channel(colour.y) << 8 | channel(colour.z);
}

inline void SetFog(IDirect3DDevice8* device, const Toshi::TRenderContext& context, float start, float end)
{
	device->SetRenderState(D3DRS_FOGENABLE, TRUE);
	device->SetRenderState(D3DRS_FOGCOLOR, GetFogColour(context));
	device->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
	device->SetRenderState(D3DRS_FOGSTART, GetBits(start));
	device->SetRenderState(D3DRS_FOGEND, GetBits(end));
}

// For vertex shaders that compute the fog, from 1 (none) to 0.
inline void SetVertexShaderFog(IDirect3DDevice8* device, const Toshi::TRenderContext& context)
{
	device->SetRenderState(D3DRS_FOGENABLE, TRUE);
	device->SetRenderState(D3DRS_FOGCOLOR, GetFogColour(context));
	device->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
	device->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
	device->SetRenderState(D3DRS_RANGEFOGENABLE, FALSE);
	device->SetRenderState(D3DRS_FOGSTART, GetBits(1.0f));
	device->SetRenderState(D3DRS_FOGEND, GetBits(0.0f));
}

// The texture times the vertex colour.
inline void SetFirstTextureStage(IDirect3DDevice8* device, DWORD colour1, DWORD colour2)
{
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, colour1);
	device->SetTextureStageState(0, D3DTSS_COLORARG2, colour2);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
}

// And the ones after it.
inline void DisableTextureStage(IDirect3DDevice8* device, DWORD stage)
{
	device->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_DISABLE);
	device->SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

inline void SetTextureStages(IDirect3DDevice8* device)
{
	SetFirstTextureStage(device, D3DTA_TEXTURE, D3DTA_CURRENT);
	DisableTextureStage(device, 1);
}

// How the materials of the system and the sprite shader draw over what is there.
enum BlendMode : int
{
	BLENDMODE_NONE, // blends too, but writes the depth
	BLENDMODE_ALPHA,
	BLENDMODE_MULTIPLY,
	BLENDMODE_ADD,
	BLENDMODE_OPAQUE = 6, // only for sprites
};

constexpr unsigned int FLAG_TWO_SIDED = 0x1;

inline void SetBlending(IDirect3DDevice8* device, D3DBLEND source, D3DBLEND destination, bool writeDepth)
{
	device->SetRenderState(D3DRS_SRCBLEND, source);
	device->SetRenderState(D3DRS_DESTBLEND, destination);
	device->SetRenderState(D3DRS_ZWRITEENABLE, writeDepth);
}

inline void BindTexture(Toshi::TRenderD3DInterface& renderer, Toshi::TTextureResource* resource)
{
	auto* texture = static_cast<Toshi::TTextureResourceHAL*>(resource);
	texture->Validate();
	if (IDirect3DTexture8* d3dTexture = texture->GetD3DTexture())
	{
		renderer.GetD3DDevice()->SetTexture(0, d3dTexture);
		renderer.SetTextureAddressMode(0, texture->GetAddressMode());
	}
}

inline void SetMaterialStates(IDirect3DDevice8* device, unsigned int flags, int blendMode)
{
	if ((flags & FLAG_TWO_SIDED) != 0)
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	switch (blendMode)
	{
	case BLENDMODE_NONE:
		SetBlending(device, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, true);
		break;
	case BLENDMODE_ALPHA:
		SetBlending(device, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, false);
		break;
	case BLENDMODE_MULTIPLY:
		SetBlending(device, D3DBLEND_ZERO, D3DBLEND_SRCCOLOR, false);
		break;
	case BLENDMODE_ADD:
		SetBlending(device, D3DBLEND_SRCALPHA, D3DBLEND_ONE, false);
		break;
	default:
		break;
	}
}

inline void ResetMaterialStates(Toshi::TRenderD3DInterface& renderer, unsigned int flags)
{
	IDirect3DDevice8* device = renderer.GetD3DDevice();
	device->SetTexture(0, nullptr);
	if ((flags & FLAG_TWO_SIDED) != 0)
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	renderer.SetTextureAddressMode(0, 0);
	device->SetTexture(0, nullptr);
	device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

} // namespace jpog
