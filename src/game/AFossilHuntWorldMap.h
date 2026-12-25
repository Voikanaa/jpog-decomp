#pragma once

#include "game/AFossilHuntRegionMap.h"
#include "toshi/kernel/TEvent.h"

class AFossilHuntGround;

// The hunting grounds of the world (SimJP.exe).
class AFossilHuntWorldMap : public AFossilHuntRegionMap
{
	JPOG_DECLARE_GAME_WIDGET()

public:
	AFossilHuntWorldMap();
	~AFossilHuntWorldMap() override;

	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	AFossilHuntWorldMap* Clone() const override;
	bool OnButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override; // opens a menu
	bool OnPaint(Toshi::TGUIDisplayContext* context) override;
	void Layout(short width, short height) override;
	void OnUpdate(float deltaTime) override;

	static const char* caszIconTextureNames[4]; // by IconType

protected:
	AFossilHuntWorldMap(const AFossilHuntWorldMap& other);

private:
	enum IconType : int // our names, after those of the pictures
	{
		ICON_DISABLED,
		ICON_CAN_UNLOCK,
		ICON_CANT_UNLOCK,
		ICON_UNLOCKED,
		ICON_COUNT
	};

	IconType GetIconTypeForGround(AFossilHuntGround* ground);

	Toshi::TGUITextureSection* m_pLeftHalf = nullptr;
	Toshi::TGUITextureSection* m_pRightHalf = nullptr;
	Toshi::TGUITextureSection* m_apIcons[ICON_COUNT] = {};
};
