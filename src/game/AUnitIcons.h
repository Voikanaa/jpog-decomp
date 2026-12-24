#pragma once

#include "game/AUnitProxy.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

class ASaveData;
class AUnit;

// The icon over a unit, in a thought bubble.
struct AUnitIconNode : public Toshi::TNodeList<AUnitIconNode>::TNode
{
	enum FLAGS : unsigned int // our names
	{
		FLAG_VISIBLE = 0x1,
		FLAG_ONLY_IN_INFO_MODE = 0x2,
		FLAG_ANIMATED = 0x4,
		FLAG_GROWN_BUBBLE = 0x10, // the bubble grows out of its lower edge
	};

	Toshi::TManagedPtr<AUnitProxy> m_pUnit; // our names
	unsigned int m_uiFlags = 0;
	int m_iX = 0; // the middle, in pixels
	int m_iY = 0;
	unsigned int m_uiIcon = 0; // an index in AUnitIcons::sm_szIconNames
	float m_fSize = 0.0f;      // 1 when it is fully shown
};

// Never used by the game: an icon that changes.
struct AUnitAnimIconNode : public AUnitIconNode
{
	float m_fFrameTime = 1.0f / 30.0f; // our names
	float m_fFrameTimeLeft = 1.0f / 30.0f;
	Toshi::TGUIColour m_oColour;
	unsigned char m_uiFrame = 0;
	int m_iAnim = 0;
};

// Draws the icons over the units, which show what they want (SimJP.exe).
class AUnitIcons : public Toshi::TObject
{
public:
	enum EIconAnims : int
	{
		ICON_ANIM_NONE, // our names
		ICON_ANIM_COUNT
	};
	struct AUnitIconAnim
	{
		unsigned char m_uiFrameCount; // our names
		const unsigned int* m_pFrames;
	};

	AUnitIcons();
	AUnitIcons(const AUnitIcons&) = delete;
	AUnitIcons& operator=(const AUnitIcons&) = delete;
	~AUnitIcons() override;
	Toshi::TClass& GetClass() const override;

	virtual bool Serialise(ASaveData& data);   // writes nothing
	virtual bool Deserialise(ASaveData& data); // skips what older versions wrote
	bool Create();

	// All are static, so there can only be one AUnitIcons.
	static void TSTDCALL CreateIcons();
	static void TSTDCALL DestroyIcons();
	static bool TSTDCALL UpdateIcons();
	static bool TSTDCALL RenderIcons(AUnitIcons* icons, Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event);
	// Shows the icons of all units, not only of those that need something urgently.
	static void TSTDCALL SetShowInfoMode(bool isOn);
	static bool TSTDCALL GetShowInfoMode();

	// For the unit with this id.
	bool AddIcon(unsigned int unit, bool isOnlyInInfoMode);
	AUnitAnimIconNode& AddAnimIcon(unsigned int unit, unsigned int flags);
	void RemoveIcon(unsigned int unit);
	AUnitIconNode* FindIcon(unsigned int unit); // or null
	bool AddIcon(AUnit* unit, bool isOnlyInInfoMode);
	void RemoveIcon(AUnit* unit);
	bool UpdateIcon(AUnit* unit, bool isOnlyInInfoMode);

	bool SetIconShowInfoMode(AUnitIconNode& icon, bool isOnlyInInfoMode);
	bool IsAnimated(AUnitIconNode& icon);
	bool SetIconAnim(AUnitAnimIconNode& icon, EIconAnims anim);
	bool SetAnimColor(AUnitAnimIconNode& icon, Toshi::TGUIColour& colour);
	bool SetAnimSpeed(AUnitAnimIconNode& icon, float framesPerSecond);

	static Toshi::TClass m_sClass;

private:
	static constexpr int ICON_COUNT = 21;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool SetupDefaultAnims();

	static const char* sm_szIconNames[ICON_COUNT];
	static unsigned int sm_fFlags;
	static Toshi::TGUITextureSection* sm_aUnitIconTextures[ICON_COUNT];
	static Toshi::TListener<AUnitIcons, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> sm_oGUIPaintListener;
	static AUnitIconAnim sm_aUnitIconAnims[ICON_ANIM_COUNT];
	static Toshi::TNodeList<AUnitIconNode> sm_oUnitIconsAnimating;
	static Toshi::TNodeList<AUnitIconNode> sm_oUnitIcons;
};
