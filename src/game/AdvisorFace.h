#pragma once

#include "game/UnitLink.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"

namespace jpog
{

// Shows the picture of an advisor in a dialog whose style has a place for it: the parameter "FACE".
inline void SetAdvisorFace(PGUIDialog& dialog, const char* picture)
{
	const Toshi::TGUIStyle* style = dialog.GetStyle();
	if (!style || style->GetParameterCount() <= 0)
		return;
	const int face = style->FindParameter(Toshi::TSystem::GetCStringPool()->Get("FACE"));
	if (face >= 0)
		dialog.SetParameter(face, FindTextureSection(Toshi::TSystem::GetCStringPool()->Get(picture)));
}

} // namespace jpog
