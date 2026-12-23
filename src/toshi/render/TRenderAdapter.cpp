#include "toshi/render/TRenderAdapter.h"

namespace Toshi
{

TRenderAdapter::Mode::Device::Device() = default;
TRenderAdapter::Mode::Device::Device(const Device& other) = default;
TRenderAdapter::Mode::Device::~Device() = default;
TRenderAdapter::Mode::Device& TRenderAdapter::Mode::Device::operator=(const Device& other) = default;

TRenderAdapter::Mode::Mode() = default;
TRenderAdapter::Mode::Mode(const Mode& other) = default;
TRenderAdapter::Mode::~Mode() = default;
TRenderAdapter::Mode& TRenderAdapter::Mode::operator=(const Mode& other) = default;

TRenderAdapter::TRenderAdapter() = default;
TRenderAdapter::~TRenderAdapter() = default;

TNodeList<TRenderAdapter::Mode>* TRenderAdapter::GetModeList()
{
	return &m_oModes;
}

} // namespace Toshi
