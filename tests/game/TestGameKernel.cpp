#include "game/TestGameKernel.h"

#include "game/ARenderer.h"
#include "game/GameKernel.h"
#include "toshi/kernel/TScheduler.h"

namespace Toshi
{

struct TestSchedulerTime
{
	static void Set(TScheduler& scheduler, float time) { scheduler.m_fCurrentTimeDelta = time; }
};

} // namespace Toshi

namespace
{

Toshi::TKernelInterface* s_pKernel = nullptr;

} // namespace

Toshi::TKernelInterface* jpog::GetGameKernel()
{
	return s_pKernel;
}

Toshi::TEmitter<ARenderer, ARenderer::PreRenderEvent>& jpog::GetPreRenderEmitter()
{
	static Toshi::TEmitter<ARenderer, ARenderer::PreRenderEvent> s_oEmitter(nullptr);
	return s_oEmitter;
}

void jpog::test::DrawPicture(float time)
{
	Toshi::TestSchedulerTime::Set(*GetGameKernel()->GetScheduler(), time);
	ARenderer::PreRenderEvent event;
	GetPreRenderEmitter().Throw(&event);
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
