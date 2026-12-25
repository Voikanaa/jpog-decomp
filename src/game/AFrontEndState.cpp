#include "game/AFrontEndState.h"

#include "game/AGameState.h"
#include "game/StateLink.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AFrontEndState, ARootState)

int AFrontEndState::sm_iFERefCount = 0;

AFrontEndState::AFrontEndState() = default;
AFrontEndState::~AFrontEndState() = default;

void AFrontEndState::OnInsertion()
{
	ARootState::OnInsertion();
	if (sm_iFERefCount++ == 0)
		jpog::LoadFrontEndController();
}

void AFrontEndState::OnRemoval()
{
	if (--sm_iFERefCount == 0)
		jpog::UnloadFrontEndController();
	ARootState::OnRemoval();
}

bool AFrontEndState::ParentAllowed(ARootState& parent)
{
	return !parent.IsA(AGameState::m_sClass);
}
