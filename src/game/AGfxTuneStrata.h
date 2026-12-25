#pragma once

#include "common/layout.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"

// A tool of the developers (SimJP.exe): changes where the terrain's sand, grass and rock begin while the game runs.
class AGfxTuneStrata : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AGfxTuneStrata();
	AGfxTuneStrata(const AGfxTuneStrata&) = delete;
	AGfxTuneStrata& operator=(const AGfxTuneStrata&) = delete;
	~AGfxTuneStrata() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;

protected:
	void IncVal(float amount); // of the selected value; those of colours count in steps of 1/255

private:
	Toshi::TCString* m_pNames;
	unsigned int m_uiSelected = 0; // the original leaves it undefined until OnActivate
};

JPOG_ASSERT_SIZE(AGfxTuneStrata, 0x68);
