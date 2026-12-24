#pragma once

#include "gui/GuiStandIns.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/input/TInputDevice.h"

namespace jpog::test
{

inline constexpr int UP = 0x20072;
inline constexpr int RIGHT = 0x20075;
inline constexpr int DOWN = 0x20077;
inline constexpr int LEFT = 0x20074;
inline constexpr int SELECT = 0x2003D;
inline constexpr int BACK = 0x20012;
inline constexpr int POINTER_BUTTON = 0x30001;
inline constexpr int POINTER_BUTTON_2 = 0x30002;
inline constexpr int WHEEL_UP = 0x30009;
inline constexpr int WHEEL_DOWN = 0x3000A;
inline constexpr int STICKS[] = {0x10019, 0x1001B, 0x20001, 0x10010};

class Device : public Toshi::TInputDevice
{
public:
	bool Acquire() override { return true; }
	bool Unacquire() override { return true; }
	void Release() override {}
	void Update(float) override {}
	int ProcessEvents(InputEmitter&, float) override { return 0; }
	int GetButtonCount() override { return 0; }
	int GetAxisCount() override { return 0; }
	bool GetDoodadProperties(int, DoodadProperties&) const override { return false; }
	bool StartRepeat(int doodad, float delay, float interval) override
	{
		Log("repeat %x %a %a\n", doodad, delay, interval);
		return true;
	}
	bool IsDown(int) const override { return false; }
	int GetAxisInt(int, int) const override { return 0; }
	float GetAxisFloat(int, int) const override { return 0.0f; }
};

// The player's input, and what the screen shows after it.
class Player
{
public:
	Player(Toshi::TGUIScreen& screen, DisplayContext& context) : m_oScreen(screen), m_oContext(context) {}

	void Press(int doodad)
	{
		for (const auto type : {Toshi::TInputInterface::EVENT_BUTTON_DOWN, Toshi::TInputInterface::EVENT_BUTTON_REPEAT,
		                        Toshi::TInputInterface::EVENT_BUTTON_UP})
		{
			Toshi::TInputInterface::InputEvent event(&m_oDevice, doodad, type);
			Log("button %x %d: %d\n", doodad, static_cast<int>(type), m_oScreen.NotifyInputEvent(&event));
		}
	}
	void Click(int x, int y, int doodad = POINTER_BUTTON)
	{
		Log("click at %d %d\n", x, y);
		MovePointer(x, y);
		Press(doodad);
	}
	void MovePointer(int x, int y)
	{
		constexpr int POINTER = 0x3000B;
		Toshi::TInputInterface::InputEvent event(&m_oDevice, POINTER, Toshi::TInputInterface::EVENT_AXIS_ABSOLUTE, x,
		                                         y);
		m_oScreen.NotifyInputEvent(&event);
	}
	void MoveStick(int doodad, float x, float y)
	{
		Toshi::TInputInterface::InputEvent event(&m_oDevice, doodad, Toshi::TInputInterface::EVENT_AXIS_ABSOLUTE, x, y);
		Log("stick %x %a %a: %d\n", doodad, x, y, m_oScreen.NotifyInputEvent(&event));
	}
	void Paint()
	{
		m_fTime += 0.71f;
		m_oContext.SetCurrentTime(m_fTime);
		m_oScreen.RestartPaint();
		for (int i = 0; i < 100 && m_oScreen.IsPaintContinued(); ++i)
			m_oScreen.ContinuePaint();
	}

private:
	Toshi::TGUIScreen& m_oScreen;
	DisplayContext& m_oContext;
	Device m_oDevice;
	float m_fTime = 0.0f;
};

} // namespace jpog::test
