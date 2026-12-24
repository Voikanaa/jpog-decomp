// The icons over the units.

#include "game/AUnitIcons.h"
#include "game/AUnitManager.h"
#include "game/TestGameKernel.h"
#include "game/TestParkState.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"
#include "gui/TestGui.h"

#include <doctest/doctest.h>
#include <sstream>
#include <string>

using namespace jpog::test;

namespace
{

// Its icon is five pixels to the right of where it stands.
class IconUnit : public TestUnit
{
public:
	Toshi::TClass& GetClass() const override { return TestUnit::GetClass(); }
	bool GetIconType(unsigned int& icon, Toshi::TVector3& position, int& x, int&, AUnitIconNode&) override
	{
		icon = 1;
		position = m_vPosition;
		x = 5;
		return m_bHasIcon;
	}

	Toshi::TVector3 m_vPosition;
	bool m_bHasIcon = true;
};

struct Fixture
{
	Fixture() : folder("jpog_unit_icons_tests"), gui(folder)
	{
		for (const char* name : {"thought_bubble", "icon_bubble_hunger"})
		{
			const bool isBubble = name[0] == 't';
			gui.m_pInterface->AddTextureSection(new Toshi::TGUITextureSection(
			    0, Name(name), 0, 0, isBubble ? 40 : 21, isBubble ? 30 : 16, 0, false, false, false));
		}
		g_pGuiInterface = gui.m_pInterface;
		g_pGuiScreen = gui.m_pScreen;
		UnitManagerAccess::CreateManagers(manager);
		manager.GetUnitIcons()->Create();
	}
	~Fixture() { AUnitIcons::SetShowInfoMode(false); }

	std::string Paint()
	{
		std::istringstream log(gui.Paint(0.0f));
		std::string pictures;
		for (std::string line; std::getline(log, line);)
		{
			if (line.find(" picture") == 0)
				pictures += line.substr(0, line.find(" at ")) + "\n"; // without the time
		}
		return pictures;
	}

	TemporaryFolder folder;
	TestGameKernel kernel;
	TestGui gui;
	AUnitManager manager;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "AUnitIcons: an icon for each unit")
{
	AUnitIcons& icons = *manager.GetUnitIcons();
	WriteUnit(folder, "raptor.ini", "Unit { TClass = TestUnit; }\n");
	SetGameFolder(folder.Get());
	AUnit* unit = manager.CreateUnit("raptor", Toshi::TVector3(0.0f, 0.0f, 0.0f), Toshi::TVector3(1.0f, 0.0f, 0.0f));
	REQUIRE(unit != nullptr);
	CHECK(icons.FindIcon(unit->GetUID()) == nullptr);
	CHECK(icons.AddIcon(unit, true));
	AUnitIconNode* icon = icons.FindIcon(unit->GetUID());
	REQUIRE(icon != nullptr);
	CHECK(icon->m_uiFlags == AUnitIconNode::FLAG_ONLY_IN_INFO_MODE);
	CHECK_FALSE(icons.IsAnimated(*icon));
	CHECK(icons.SetIconShowInfoMode(*icon, false));
	CHECK(icon->m_uiFlags == 0);

	icon->m_fSize = 1.0f;
	CHECK(icons.UpdateIcon(unit, true)); // the same one again
	CHECK(icons.FindIcon(unit->GetUID()) == icon);
	CHECK(icon->m_fSize == 0.0f);

	AUnitAnimIconNode& animated = icons.AddAnimIcon(unit->GetUID(), 0x8);
	CHECK(icons.FindIcon(unit->GetUID()) == &animated);
	CHECK(icons.IsAnimated(animated));
	CHECK(animated.m_uiFlags == 0xC);
	CHECK(icons.SetAnimSpeed(animated, 4.0f));
	CHECK(animated.m_fFrameTime == 0.25f);
	CHECK(icons.SetIconAnim(animated, AUnitIcons::ICON_ANIM_NONE));
	CHECK(animated.m_uiIcon == 0);
	icons.RemoveIcon(unit);
	CHECK(icons.FindIcon(unit->GetUID()) == nullptr);
	manager.DestroyAllUnits();
}

TEST_CASE_FIXTURE(Fixture, "AUnitIcons: painted in a bubble that grows")
{
	AUnitIcons& icons = *manager.GetUnitIcons();
	IconUnit unit;
	unit.m_vPosition = Toshi::TVector3(10.0f, 20.0f, 0.0f);
	unit.SetUID(1000);
	unit.SetFlag(AUnit::FLAG_AESTHETICS);
	Toshi::TManagedPtr<AUnitProxy> proxy;
	manager.UnitStoreByUID(unit, proxy);
	proxy->SetUnit(&unit);
	icons.AddIcon(1000u, false);
	AUnitIconNode& icon = *icons.FindIcon(1000);

	// The icon is there at once if there is enough time, but the test's time stands still.
	CHECK(AUnitIcons::UpdateIcons());
	CHECK(icon.m_iX == 105);
	CHECK(icon.m_iY == 200);
	CHECK(icon.m_uiIcon == 1);
	CHECK(icon.m_uiFlags == (AUnitIconNode::FLAG_VISIBLE | AUnitIconNode::FLAG_GROWN_BUBBLE));

	// Half of it: 20 of 40 pixels around the middle, and 15 of 30 up from 15 below it. 0.5 * 0.7 * 255 = 89 = 0x59.
	icon.m_fSize = 0.5f;
	CHECK(Paint() == " picture thought_bubble 59ffffff 95 200 20 15 3 3\n");
	// All of it, and the picture.
	icon.m_fSize = 1.0f;
	CHECK(Paint() == " picture thought_bubble b2ffffff 85 185 40 30 3 3\n"
	                 " picture icon_bubble_hunger b2ffffff 93 186 21 16 0 0\n");
	// To the left of the screen the picture has no bubble.
	icon.m_iX = -1;
	CHECK(Paint() == " picture icon_bubble_hunger b2ffffff -13 186 21 16 0 0\n");
	g_bUnitIconsShown = false;
	CHECK(Paint().empty());
	g_bUnitIconsShown = true;

	// It fades out if only the info mode shows it.
	icons.SetIconShowInfoMode(icon, true);
	AUnitIcons::UpdateIcons();
	CHECK(icon.m_uiFlags == (AUnitIconNode::FLAG_VISIBLE | AUnitIconNode::FLAG_ONLY_IN_INFO_MODE));
	icon.m_fSize = 0.5f;
	CHECK(Paint() == " picture thought_bubble 59ffffff 85 185 40 30 3 3\n"
	                 " picture icon_bubble_hunger 59ffffff 93 186 21 16 0 0\n");
	AUnitIcons::SetShowInfoMode(true);
	CHECK(AUnitIcons::GetShowInfoMode());
	AUnitIcons::UpdateIcons();
	CHECK((icon.m_uiFlags & AUnitIconNode::FLAG_GROWN_BUBBLE) != 0);

	unit.m_bHasIcon = false;
	AUnitIcons::UpdateIcons();
	CHECK(icon.m_fSize == 0.0f);
	CHECK(Paint().empty());
	proxy->SetUnit(nullptr);
}
