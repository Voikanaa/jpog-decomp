#pragma once

#include "game/ADinopediaDialog.h"

namespace Toshi
{
class TGUIWidget;
} // namespace Toshi

// A page of the Dinopedia with up to four points (SimJP.exe).
class ADinopediaPointsDialog : public ADinopediaDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaPointsDialog();
	explicit ADinopediaPointsDialog(const char* name);
	~ADinopediaPointsDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;

protected:
	static constexpr int POINT_COUNT = 4;

	Toshi::TGUIWidget* m_pHeading = nullptr; // the original leaves them undefined until OnActivate
	Toshi::TGUIWidget* m_pIntroText = nullptr;
	Toshi::TGUIWidget* m_apPoints[POINT_COUNT] = {}; // the pictures
	Toshi::TGUIWidget* m_apPointTexts[POINT_COUNT] = {};
};

// What the park is about.
class ADinopediaVisionDialog : public ADinopediaPointsDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaVisionDialog();
	~ADinopediaVisionDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};
