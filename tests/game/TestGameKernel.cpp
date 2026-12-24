#include "game/TestGameKernel.h"

#include "game/GameKernel.h"

namespace
{

Toshi::TKernelInterface* s_pKernel = nullptr;

} // namespace

Toshi::TKernelInterface* jpog::GetGameKernel()
{
	return s_pKernel;
}

TestGameKernel::TestGameKernel() : m_pKernel(new Toshi::TKernelInterface(0, nullptr, false))
{
	s_pKernel = m_pKernel;
}

TestGameKernel::~TestGameKernel()
{
	s_pKernel = nullptr;
	delete m_pKernel;
}
