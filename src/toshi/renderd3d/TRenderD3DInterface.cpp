#include "toshi/renderd3d/TRenderD3DInterface.h"

#include "toshi/kernel/strings/TCString.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TRenderContextD3D.h"

#include <algorithm>
#include <iterator>

namespace Toshi
{

IDirect3D8* TRenderD3DInterface::GetD3DInterface()
{
	return m_pD3D;
}

IDirect3DDevice8* TRenderD3DInterface::GetD3DDevice()
{
	return m_pDevice;
}

void TSTDCALL TRenderD3DInterface::TD3DAssert(long result, const char* what)
{
	if (SUCCEEDED(result))
		return;
	// The original also has the name and the description of the error, from D3DX.
	TCString message;
	message.Format("> %s (D3D Error: 0x%08lX)\n", what != nullptr ? what : "D3D Error",
	               static_cast<unsigned long>(result));
	message.Print();
	OutputDebugStringA(message.GetString(0));
}

void TRenderD3DInterface::RenderIndexPrimitive(PRIMITIVETYPE type, unsigned int numVertices, unsigned int numPrimitives,
                                               const unsigned short* indices, const void* vertices,
                                               unsigned short stride)
{
	// Position, then colour.
	constexpr DWORD declaration[] = {0x20000000, 0x40020000, 0x40040005, 0xFFFFFFFF};
	static DWORD s_uiVertexShader = static_cast<DWORD>(-1);
	if (s_uiVertexShader == static_cast<DWORD>(-1))
	{
		const bool software = !GetCurrentDevice()->SupportsHardwareTransfomations();
		m_pDevice->CreateVertexShader(declaration, nullptr, &s_uiVertexShader,
		                              software ? D3DUSAGE_SOFTWAREPROCESSING : 0);
		if (s_uiVertexShader == static_cast<DWORD>(-1))
			return;
	}
	auto* context = static_cast<TRenderContextD3D*>(GetCurrentRenderContext());
	m_pDevice->SetTransform(D3DTS_VIEW, reinterpret_cast<const D3DMATRIX*>(&TMatrix44::IDENTITY));
	m_pDevice->SetTransform(D3DTS_PROJECTION, reinterpret_cast<const D3DMATRIX*>(&context->GetViewProjectionMatrix()));
	m_pDevice->SetTransform(D3D8TS_WORLD, reinterpret_cast<const D3DMATRIX*>(&context->GetModelViewMatrix()));
	m_pDevice->SetVertexShader(s_uiVertexShader);
	// The engine counts the types from 0.
	m_pDevice->DrawIndexedPrimitiveUP(static_cast<D3DPRIMITIVETYPE>(type + 1), 0, numVertices, numPrimitives, indices,
	                                  D3DFMT_INDEX16, vertices, stride);
}

void TRenderD3DInterface::Clear(unsigned int, unsigned int, unsigned int, unsigned int, unsigned int flags,
                                unsigned char red, unsigned char green, unsigned char blue, float depth,
                                unsigned int stencil)
{
	DWORD d3dFlags = 0;
	if ((flags & CLEAR_COLOUR) != 0)
		d3dFlags |= D3DCLEAR_TARGET;
	if ((flags & CLEAR_DEPTH) != 0)
	{
		d3dFlags |= D3DCLEAR_ZBUFFER;
		depth = std::clamp(depth, 0.0f, 1.0f);
	}
	if ((flags & CLEAR_STENCIL) != 0)
		d3dFlags |= D3DCLEAR_STENCIL;
	m_pDevice->Clear(0, nullptr, d3dFlags, D3DCOLOR_XRGB(red, green, blue), depth, stencil);
}

void TRenderD3DInterface::SetDefaultRenderStates()
{
	m_pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	m_pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	m_pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
	m_pDevice->SetTextureStageState(0, D3D8TSS_MINFILTER, D3DTEXF_LINEAR);
	m_pDevice->SetTextureStageState(0, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR);
	m_pDevice->SetTextureStageState(0, D3D8TSS_MIPFILTER, D3DTEXF_LINEAR);
}

void TRenderD3DInterface::SetTextureAddressMode(unsigned int stage, unsigned int mode)
{
	constexpr DWORD modes[] = {D3DTADDRESS_WRAP, D3DTADDRESS_MIRROR, D3DTADDRESS_CLAMP, D3DTADDRESS_BORDER};
	if (mode >= std::size(modes))
		return;
	m_pDevice->SetTextureStageState(stage, D3D8TSS_ADDRESSU, modes[mode]);
	m_pDevice->SetTextureStageState(stage, D3D8TSS_ADDRESSV, modes[mode]);
}

void TRenderD3DInterface::SetTextureColorStage(unsigned int stage, unsigned int argument1, unsigned int operation,
                                               unsigned int argument2)
{
	m_pDevice->SetTextureStageState(stage, D3DTSS_COLOROP, operation);
	m_pDevice->SetTextureStageState(stage, D3DTSS_COLORARG1, argument1);
	m_pDevice->SetTextureStageState(stage, D3DTSS_COLORARG2, argument2);
}

void TRenderD3DInterface::SetTextureAlphaStage(unsigned int stage, unsigned int argument1, unsigned int operation,
                                               unsigned int argument2)
{
	m_pDevice->SetTextureStageState(stage, D3DTSS_ALPHAOP, operation);
	m_pDevice->SetTextureStageState(stage, D3DTSS_ALPHAARG1, argument1);
	m_pDevice->SetTextureStageState(stage, D3DTSS_ALPHAARG2, argument2);
}

} // namespace Toshi
