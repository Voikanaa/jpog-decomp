#pragma once

#include "game/ADinopediaDialog.h"
#include "game/PushButtonListener.h"

namespace Toshi
{
class TGUITextureSection;
class TGUIWidget;
} // namespace Toshi

namespace jpog
{
struct PopularityPage;
}

// Which species visitors like most, with a page for each number of stars (SimJP.exe). Two pictures go through the
// carnivores and the herbivores of the page.
class ADinopediaPopularityDialog : public ADinopediaDialog
{
	JPOG_DECLARE_GAME_CLASS()

	friend struct jpog::PopularityPage;

public:
	ADinopediaPopularityDialog();
	~ADinopediaPopularityDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;
	DINOPEDIA_TYPE GetType() const override;
	void HandleUp() override;
	void HandleDown() override;
	void NextPage() override;
	void PrevPage() override;
	void UpdatePage() override;

	static bool TSTDCALL OnScrollDown(ADinopediaPopularityDialog* dialog, PGUIPushButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnScrollUp(ADinopediaPopularityDialog* dialog, PGUIPushButton* button,
	                                Toshi::TGUIActionEvent* event);

private:
	static constexpr int MAX_SPECIES = 7; // of a page, for each diet
	static constexpr int STAR_COUNT = 5;
	static constexpr int PICTURE_COUNT = 25;

	enum // our names
	{
		CARNIVORES,
		HERBIVORES
	};

	// The species that the pictures of each page show in turn; each list ends with -1 unless it is full.
	static const int s_aRotationLoop[][2][MAX_SPECIES];
	static int s_iCurHerb; // that the pictures show
	static int s_iCurCarn;
	static float s_fRoationCount; // seconds since they changed
	static const float s_cfRotationChange;

	jpog::PushButtonListener<ADinopediaPopularityDialog> m_oScrollUpListener;
	jpog::PushButtonListener<ADinopediaPopularityDialog> m_oScrollDownListener;
	Toshi::TGUIWidget* m_pCarnivorePicture = nullptr;
	Toshi::TGUIWidget* m_pHerbivorePicture = nullptr;
	Toshi::TGUIWidget* m_apCarnivores[MAX_SPECIES] = {}; // names; the dialog has only three
	Toshi::TGUIWidget* m_apHerbivores[MAX_SPECIES] = {};
	Toshi::TGUIWidget* m_apStars[STAR_COUNT] = {};
	Toshi::TGUIWidget* m_pDescription = nullptr;
	Toshi::TGUIWidget* m_pCarnivoreHeading = nullptr;
	Toshi::TGUIWidget* m_pHerbivoreHeading = nullptr;
	Toshi::TGUIWidget* m_pScrollUp = nullptr;
	Toshi::TGUIWidget* m_pScrollDown = nullptr;
	Toshi::TGUITextureSection* m_apPictures[PICTURE_COUNT] = {};
	int m_iPage = -1;
	int m_iPageCount;
};
