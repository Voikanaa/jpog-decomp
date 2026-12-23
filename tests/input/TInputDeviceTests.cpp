#include "support/Differential.h"
#include "support/OriginalModule.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/input/TInputInterface.h"

#include <cstddef>
#include <cstring>
#include <doctest/doctest.h>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

using InputEvent = TInputInterface::InputEvent;
using InputEmitter = TInputDevice::InputEmitter;

// What the fake devices report. Global, because the original's functions work on objects that only
// borrow the fakes' vtables.
struct DeviceState
{
	std::map<int, bool> down;
	std::map<int, bool> wasDown;
	std::map<std::pair<int, int>, float> axes;
	std::vector<std::string> calls;
	bool acquires = true;

	bool IsDown(int doodad) const
	{
		const auto it = down.find(doodad);
		return it != down.end() && it->second;
	}
	bool WasDown(int doodad) const
	{
		const auto it = wasDown.find(doodad);
		return it != wasDown.end() && it->second;
	}
	void Press(int doodad, bool pressed)
	{
		wasDown[doodad] = IsDown(doodad);
		down[doodad] = pressed;
	}
};
DeviceState g_oState;

template <class Device> class FakeDevice : public Device
{
public:
	bool Acquire() override
	{
		g_oState.calls.push_back("Acquire");
		return g_oState.acquires;
	}
	bool Unacquire() override
	{
		g_oState.calls.push_back("Unacquire");
		return g_oState.acquires;
	}
	void Release() override { g_oState.calls.push_back("Release"); }
	void Update(float) override { g_oState.calls.push_back("Update"); }
	int ProcessEvents(InputEmitter&, float) override
	{
		g_oState.calls.push_back("ProcessEvents");
		return 3;
	}
	int GetButtonCount() override { return 0; }
	int GetAxisCount() override { return 0; }
	int GetAxisInt(int, int) const override { return 0; }
	float GetAxisFloat(int doodad, int axis) const override
	{
		const auto it = g_oState.axes.find({doodad, axis});
		return it == g_oState.axes.end() ? 0.0f : it->second;
	}

	using Device::m_bIsAcquired;
	using Device::ProcessRepeats;
};

class FakeController : public FakeDevice<TInputDeviceController>
{
public:
	// The stick buttons are the base's, the rest is DirectInput's.
	bool IsDown(int doodad) const override { return TInputDeviceController::IsDown(doodad) || g_oState.IsDown(doodad); }
	using TInputDeviceController::ProcessVirtualButtons;
	using TInputDeviceController::UpdateVirtualButtons;
};

class FakeKeyboard : public FakeDevice<TInputDeviceKeyboard>
{
public:
	bool IsDown(int doodad) const override { return g_oState.IsDown(doodad); }
	bool IsShiftDown() const override { return false; }
	bool IsControlDown() const override { return false; }
	bool IsAltDown() const override { return false; }
	bool WasDown(int doodad) const override { return g_oState.WasDown(doodad); }
	unsigned short TranslateDoodadToCharacter(int) const override { return 0; }
	using TInputDeviceKeyboard::ProcessVirtualButtons;
	using TInputDeviceKeyboard::UpdateVirtualButtons;
};

class FakeMouse : public FakeDevice<TInputDeviceMouse>
{
public:
	bool IsDown(int doodad) const override { return g_oState.IsDown(doodad); }
};

class FakeInterface : public TInputInterface
{
public:
	bool Initialise() override { return TInputInterface::Initialise(); }
	bool Deinitialise() override { return TInputInterface::Deinitialise(); }
};

struct EventRecord
{
	int doodad;
	int type;
	int axisCount;
	float x;
	float y;

	bool operator==(const EventRecord&) const = default;
};

// Collects the events thrown into an emitter.
class EventLog
{
public:
	EventLog() : m_oEmitter(nullptr) { m_oListener.Connect(&m_oEmitter, this, OnEvent, 0); }
	~EventLog() { m_oListener.Disconnect(); }

	InputEmitter& Emitter() { return m_oEmitter; }
	std::vector<EventRecord> Take() { return std::exchange(m_oEvents, {}); }

private:
	static bool TSTDCALL OnEvent(EventLog* log, TInputInterface*, InputEvent* event)
	{
		const int axes = event->GetAxisCount();
		log->m_oEvents.push_back({event->GetDoodad(), event->GetEventType(), axes,
		                          axes > 0 ? event->GetMagnitudeFloat(0) : 0.0f,
		                          axes > 1 ? event->GetMagnitudeFloat(1) : 0.0f});
		return true;
	}

	InputEmitter m_oEmitter;
	TListener<EventLog, TInputInterface, InputEvent> m_oListener;
	std::vector<EventRecord> m_oEvents;
};

} // namespace

// ---------------------------------------------------------------------------------------------
// Unit tests (all platforms)
// ---------------------------------------------------------------------------------------------

TEST_SUITE("TInputDevice")
{
	TEST_CASE("a held button repeats after the delay and stops when it is released")
	{
		g_oState = {};
		FakeKeyboard keyboard;
		EventLog log;
		g_oState.down[TInputDeviceKeyboard::KEY_SPACE] = true;
		CHECK(keyboard.StartRepeat(TInputDeviceKeyboard::KEY_SPACE, 0.5f, 0.25f));
		CHECK(keyboard.ProcessRepeats(log.Emitter(), 0.25f) == 0);
		CHECK(keyboard.ProcessRepeats(log.Emitter(), 0.25f) == 1);
		CHECK(keyboard.ProcessRepeats(log.Emitter(), 0.25f) == 1);
		CHECK(log.Take().size() == 2);
		g_oState.down.clear();
		CHECK(keyboard.ProcessRepeats(log.Emitter(), 1.0f) == 0);
		g_oState.down[TInputDeviceKeyboard::KEY_SPACE] = true;
		CHECK(keyboard.ProcessRepeats(log.Emitter(), 1.0f) == 0);
	}

	TEST_CASE("latches")
	{
		FakeMouse mouse;
		CHECK_FALSE(mouse.IsLatched(1));
		CHECK(mouse.Latch(1));
		CHECK(mouse.Latch(1));
		CHECK(mouse.Latch(2));
		mouse.Unlatch(1);
		CHECK_FALSE(mouse.IsLatched(1));
		CHECK(mouse.IsLatched(2));
		mouse.UnlatchAll(0);
		CHECK_FALSE(mouse.IsLatched(2));
	}

	TEST_CASE("keys act as a stick, and either Shift key as Shift")
	{
		g_oState = {};
		FakeKeyboard keyboard;
		EventLog log;
		keyboard.SetVirtStickDoodads(0, 101, 102, 103, 104);
		g_oState.Press(101, true);
		g_oState.Press(104, true);
		g_oState.Press(TInputDeviceKeyboard::KEY_RIGHT_SHIFT, true);
		keyboard.UpdateVirtualButtons();
		CHECK(keyboard.ProcessVirtualButtons(log.Emitter(), 0.0f) == 2);
		const std::vector<EventRecord> events = log.Take();
		REQUIRE(events.size() == 2);
		CHECK(events[0] == EventRecord{TInputDeviceKeyboard::VIRTUAL_STICK, 3, 2, 1.0f, -1.0f});
		CHECK(events[1] == EventRecord{TInputDeviceKeyboard::KEY_SHIFT, 0, 0, 0.0f, 0.0f});
	}

	TEST_CASE("the interface owns its devices")
	{
		g_oState = {};
		FakeInterface input;
		auto* first = new FakeMouse();
		auto* second = new FakeKeyboard();
		input.AddDevice(first);
		input.AddDevice(second);
		CHECK(input.GetDevices().Count() == 2);
		CHECK(input.GetDevices().Begin() == first);
		CHECK(first->Next() == second);
		CHECK(second->GetInputInterface() == &input);
		input.RemoveDevice(first);
		CHECK(first->GetInputInterface() == nullptr);
		CHECK(input.GetDevices().Begin() == second);
		delete first;
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

// ---------------------------------------------------------------------------------------------
// Differential tests
// ---------------------------------------------------------------------------------------------

namespace
{

bool InputMissing()
{
	return !OriginalModule::TInputInterface().IsLoaded();
}

template <typename Fn> Fn OriginalInput(const char* mangledName)
{
	const Fn fn = OriginalModule::TInputInterface().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

// An object built by the original's constructor (and heap), whose virtual calls go to a fake's.
template <class Fake> class OriginalObject
{
public:
	OriginalObject(const char* constructor, const char* destructor)
	    : m_fnDestructor(OriginalInput<Method<void>>(destructor))
	{
		std::memset(m_aMemory, 0, sizeof(m_aMemory));
		OriginalInput<Method<void*>>(constructor)(m_aMemory);
		std::memcpy(&m_pVTable, m_aMemory, sizeof(m_pVTable));
		const Fake fake;
		std::memcpy(m_aMemory, &fake, sizeof(void*));
	}
	~OriginalObject()
	{
		std::memcpy(m_aMemory, &m_pVTable, sizeof(m_pVTable));
		m_fnDestructor(m_aMemory);
	}

	void* Get() { return m_aMemory; }
	Fake* AsFake() { return reinterpret_cast<Fake*>(m_aMemory); }

private:
	static_assert(sizeof(Fake) <= 0x100);

	Method<void> m_fnDestructor;
	void* m_pVTable;
	alignas(8) unsigned char m_aMemory[0x100];
};

constexpr const char* kProcessRepeats =
    "?ProcessRepeats@TInputDevice@Toshi@@IAEHAAV?$TEmitter@VTInputInterface@Toshi@@VInputEvent@12@@2@M@Z";

using ProcessFunction = Method<int, InputEmitter*, float>;

template <class Properties> bool SameProperties(const Properties& a, const Properties& b)
{
	return a.m_iAxisCount == b.m_iAxisCount && a.m_bAbsoluteAxis == b.m_bAbsoluteAxis;
}

} // namespace

TEST_SUITE("TInputInterface vs original" * doctest::skip(InputMissing()))
{
	TEST_CASE("classes")
	{
		const std::pair<const char*, const TClass*> classes[] = {
		    {"?m_sClass@TInputInterface@Toshi@@2VTClass@2@A", &TInputInterface::m_sClass},
		    {"?m_sClass@TInputDevice@Toshi@@2VTClass@2@A", &TInputDevice::m_sClass},
		    {"?m_sClass@TInputDeviceController@Toshi@@2VTClass@2@A", &TInputDeviceController::m_sClass},
		    {"?m_sClass@TInputDeviceKeyboard@Toshi@@2VTClass@2@A", &TInputDeviceKeyboard::m_sClass},
		    {"?m_sClass@TInputDeviceMouse@Toshi@@2VTClass@2@A", &TInputDeviceMouse::m_sClass},
		};
		for (const auto& [name, ours] : classes)
		{
			const auto* original = OriginalInput<const TClass*>(name);
			CHECK(std::string(original->GetName()) == ours->GetName());
			CHECK(std::string(original->GetParent()->GetName()) == ours->GetParent()->GetName());
			CHECK(original->GetVersion() == ours->GetVersion());
		}
	}

	TEST_CASE("InputEvent")
	{
		const auto fromInts = OriginalInput<Method<void, TInputDevice*, int, int, int, int>>(
		    "??0InputEvent@TInputInterface@Toshi@@QAE@PAVTInputDevice@2@HW4EventType@12@HH@Z");
		const auto fromFloats = OriginalInput<Method<void, TInputDevice*, int, int, float, float>>(
		    "??0InputEvent@TInputInterface@Toshi@@QAE@PAVTInputDevice@2@HW4EventType@12@MM@Z");
		const auto getInt =
		    OriginalInput<Method<int, int>>("?GetMagnitudeInt@InputEvent@TInputInterface@Toshi@@QBEHH@Z");
		const auto getFloat =
		    OriginalInput<Method<float, int>>("?GetMagnitudeFloat@InputEvent@TInputInterface@Toshi@@QBEMH@Z");
		const auto assign =
		    OriginalInput<Method<void*, const void*>>("??4InputEvent@TInputInterface@Toshi@@QAEAAV012@ABV012@@Z");

		const auto compare = [&](const InputEvent& original, const InputEvent& ours)
		{
			CHECK(original.GetDoodad() == ours.GetDoodad());
			CHECK(original.GetEventType() == ours.GetEventType());
			CHECK(original.GetSource() == ours.GetSource());
			CHECK(original.GetAxisCount() == ours.GetAxisCount());
			CHECK(original.IsMagnitudeFloat() == ours.IsMagnitudeFloat());
			for (int axis = 0; axis < 2; ++axis)
			{
				CHECK(getInt(&ours, axis) == ours.GetMagnitudeInt(axis));
				CHECK(Same(getFloat(&ours, axis), ours.GetMagnitudeFloat(axis)));
				CHECK(Same(original.GetMagnitudeFloat(axis), ours.GetMagnitudeFloat(axis)));
			}
		};
		FakeMouse mouse;
		const InputEvent blank(nullptr, 0, TInputInterface::EVENT_BUTTON_DOWN);
		for (const float magnitude : {-1.0f, -0.51f, -0.5f, -0.1f, 0.0f, 0.49f, 0.5f, 0.50001f, 2.0f})
		{
			InputEvent original(blank);
			fromFloats(&original, &mouse, 0x3000C, 4, magnitude, -magnitude);
			compare(original, InputEvent(&mouse, 0x3000C, TInputInterface::EVENT_AXIS_RELATIVE, magnitude, -magnitude));
		}
		InputEvent original(blank);
		fromInts(&original, &mouse, 0x3000B, 4, -7, 123456789);
		compare(original, InputEvent(&mouse, 0x3000B, TInputInterface::EVENT_AXIS_RELATIVE, -7, 123456789));

		// All of the event is copied, up to its end.
		unsigned char source[sizeof(InputEvent) + 4];
		unsigned char target[sizeof(source)] = {};
		std::memset(source, 0x5A, sizeof(source));
		assign(target, source);
		CHECK(std::memcmp(source, target, sizeof(InputEvent)) == 0);
		CHECK(target[sizeof(InputEvent)] == 0);
	}

	TEST_CASE("repeats and latches")
	{
		g_oState = {};
		OriginalObject<FakeKeyboard> original("??0TInputDeviceKeyboard@Toshi@@QAE@XZ",
		                                      "??1TInputDeviceKeyboard@Toshi@@UAE@XZ");
		FakeKeyboard ours;
		EventLog originalLog;
		EventLog ourLog;
		const auto start =
		    OriginalInput<Method<bool, int, float, float>>("?StartRepeat@TInputDevice@Toshi@@UAE_NHMM@Z");
		const auto stop = OriginalInput<Method<void, int>>("?StopRepeat@TInputDevice@Toshi@@UAEXH@Z");
		const auto stopAll = OriginalInput<Method<void>>("?StopAllRepeats@TInputDevice@Toshi@@UAEXXZ");
		const auto process = OriginalInput<ProcessFunction>(kProcessRepeats);
		const auto latch = OriginalInput<Method<bool, int>>("?Latch@TInputDevice@Toshi@@QAE_NH@Z");
		const auto unlatch = OriginalInput<Method<void, int>>("?Unlatch@TInputDevice@Toshi@@QAEXH@Z");
		const auto unlatchAll = OriginalInput<Method<void, int>>("?UnlatchAll@TInputDevice@Toshi@@QAEXH@Z");
		const auto isLatched = OriginalInput<Method<bool, int>>("?IsLatched@TInputDevice@Toshi@@QAE_NH@Z");

		std::mt19937 random(1);
		const auto pick = [&](int count) { return static_cast<int>(random() % count); };
		const GamePrecisionScope precision;
		for (int step = 0; step < 20000; ++step)
		{
			const int doodad = pick(12);
			g_oState.down[pick(12)] = pick(4) != 0;
			switch (pick(8))
			{
			case 0:
			case 1:
			{
				const float delay = static_cast<float>(pick(100)) * 0.013f;
				const float interval = static_cast<float>(pick(100)) * 0.0071f;
				CHECK(start(original.Get(), doodad, delay, interval) == ours.StartRepeat(doodad, delay, interval));
				break;
			}
			case 2:
				stop(original.Get(), doodad);
				ours.StopRepeat(doodad);
				break;
			case 3:
				CHECK(latch(original.Get(), doodad) == ours.Latch(doodad));
				break;
			case 4:
				unlatch(original.Get(), doodad);
				ours.Unlatch(doodad);
				break;
			case 5:
				if (pick(50) == 0)
				{
					stopAll(original.Get());
					ours.StopAllRepeats();
					unlatchAll(original.Get(), 0);
					ours.UnlatchAll(0);
				}
				break;
			default:
			{
				const float deltaTime = static_cast<float>(pick(100)) * 0.0037f;
				CHECK(process(original.Get(), &originalLog.Emitter(), deltaTime) ==
				      ours.ProcessRepeats(ourLog.Emitter(), deltaTime));
				CHECK(originalLog.Take() == ourLog.Take());
			}
			}
			CHECK(isLatched(original.Get(), doodad) == ours.IsLatched(doodad));
		}
	}

	TEST_CASE("the controller's sticks as buttons")
	{
		g_oState = {};
		OriginalObject<FakeController> original("??0TInputDeviceController@Toshi@@QAE@XZ",
		                                        "??1TInputDeviceController@Toshi@@UAE@XZ");
		FakeController ours;
		EventLog originalLog;
		EventLog ourLog;
		const auto update = OriginalInput<Method<void>>("?UpdateVirtualButtons@TInputDeviceController@Toshi@@IAEXXZ");
		const auto process = OriginalInput<ProcessFunction>(
		    "?ProcessVirtualButtons@TInputDeviceController@Toshi@@MAEHAAV?$TEmitter@VTInputInterface@Toshi@@"
		    "VInputEvent@12@@2@M@Z");
		const auto isDown = OriginalInput<Method<bool, int>>("?IsDown@TInputDeviceController@Toshi@@UBE_NH@Z");
		const auto wasDown = OriginalInput<Method<bool, int>>("?WasDown@TInputDeviceController@Toshi@@UBE_NH@Z");

		constexpr float kMagnitudes[] = {-1.0f, -0.76f, -0.75f, -0.6f, -0.5f, -0.4f, 0.0f,
		                                 0.4f,  0.5f,   0.6f,   0.75f, 0.76f, 1.0f};
		std::mt19937 random(2);
		for (int step = 0; step < 5000; ++step)
		{
			for (const int stick : {TInputDeviceController::STICK_LEFT, TInputDeviceController::STICK_RIGHT})
			{
				for (int axis = 0; axis < 2; ++axis)
					g_oState.axes[{stick, axis}] = kMagnitudes[random() % std::size(kMagnitudes)];
			}
			g_oState.down[0x10001 + static_cast<int>(random() % 4)] = random() % 2 == 0;
			update(original.Get());
			ours.UpdateVirtualButtons();
			CHECK(process(original.Get(), &originalLog.Emitter(), 0.1f) ==
			      ours.ProcessVirtualButtons(ourLog.Emitter(), 0.1f));
			CHECK(originalLog.Take() == ourLog.Take());
			for (int doodad = 0x10000; doodad < 0x1001D; ++doodad)
			{
				CHECK(isDown(original.Get(), doodad) == ours.TInputDeviceController::IsDown(doodad));
				CHECK(wasDown(original.Get(), doodad) == ours.WasDown(doodad));
			}
		}
	}

	TEST_CASE("the keyboard's virtual stick and modifiers")
	{
		g_oState = {};
		OriginalObject<FakeKeyboard> original("??0TInputDeviceKeyboard@Toshi@@QAE@XZ",
		                                      "??1TInputDeviceKeyboard@Toshi@@UAE@XZ");
		FakeKeyboard ours;
		EventLog originalLog;
		EventLog ourLog;
		const auto setKeys = OriginalInput<Method<void, int, int, int, int, int>>(
		    "?SetVirtStickDoodads@TInputDeviceKeyboard@Toshi@@QAEXHHHHH@Z");
		const auto update = OriginalInput<Method<void>>("?UpdateVirtualButtons@TInputDeviceKeyboard@Toshi@@IAEXXZ");
		const auto process = OriginalInput<ProcessFunction>(
		    "?ProcessVirtualButtons@TInputDeviceKeyboard@Toshi@@MAEHAAV?$TEmitter@VTInputInterface@Toshi@@"
		    "VInputEvent@12@@2@M@Z");

		setKeys(original.Get(), 0, 1, 2, 3, 4);
		ours.SetVirtStickDoodads(0, 1, 2, 3, 4);
		setKeys(original.Get(), 1, 5, 0, 7, -1);
		ours.SetVirtStickDoodads(1, 5, 0, 7, -1);
		const int keys[] = {-1, 0, 1, 2, 3, 4, 5, 7, 0x20021, 0x2002E, 0x2003A, 0x2003C, 0x2006B, 0x2006F};
		std::mt19937 random(3);
		for (int step = 0; step < 5000; ++step)
		{
			for (const int key : keys)
				g_oState.Press(key, random() % 3 == 0);
			update(original.Get());
			ours.UpdateVirtualButtons();
			CHECK(process(original.Get(), &originalLog.Emitter(), 0.1f) ==
			      ours.ProcessVirtualButtons(ourLog.Emitter(), 0.1f));
			CHECK(originalLog.Take() == ourLog.Take());
		}
	}

	TEST_CASE("doodad properties")
	{
		using Properties = TInputDevice::DoodadProperties;
		using Function = Method<bool, int, Properties*>;
		const auto controller = OriginalInput<Function>(
		    "?GetDoodadProperties@TInputDeviceController@Toshi@@UBE_NHAAUDoodadProperties@TInputDevice@2@@Z");
		const auto keyboard = OriginalInput<Function>(
		    "?GetDoodadProperties@TInputDeviceKeyboard@Toshi@@UBE_NHAAUDoodadProperties@TInputDevice@2@@Z");
		const auto mouse = OriginalInput<Function>(
		    "?GetDoodadProperties@TInputDeviceMouse@Toshi@@UBE_NHAAUDoodadProperties@TInputDevice@2@@Z");
		const FakeController ourController;
		const FakeKeyboard ourKeyboard;
		const FakeMouse ourMouse;
		const auto check = [](const Function& original, const TInputDevice& ours, int doodad)
		{
			Properties expected{-1, false};
			Properties actual{-1, false};
			CHECK(original(&ours, doodad, &expected) == ours.GetDoodadProperties(doodad, actual));
			CHECK(SameProperties(expected, actual));
		};
		for (int group = 0; group <= 0x40000; group += 0x10000)
		{
			for (int doodad = group - 2; doodad < group + 0x90; ++doodad)
			{
				check(controller, ourController, doodad);
				check(keyboard, ourKeyboard, doodad);
				check(mouse, ourMouse, doodad);
			}
		}
	}

	TEST_CASE("the interface's devices")
	{
		const auto addDevice =
		    OriginalInput<Method<void, TInputDevice*>>("?AddDevice@TInputInterface@Toshi@@QAEXPAVTInputDevice@2@@Z");
		const auto removeDevice =
		    OriginalInput<Method<void, TInputDevice*>>("?RemoveDevice@TInputInterface@Toshi@@QAEXPAVTInputDevice@2@@Z");
		const auto deinitialise = OriginalInput<Method<bool>>("?Deinitialise@TInputInterface@Toshi@@UAE_NXZ");
		const auto acquireAll = OriginalInput<Method<bool>>("?AcquireAll@TInputInterface@Toshi@@UAE_NXZ");
		const auto unacquireAll = OriginalInput<Method<bool>>("?UnacquireAll@TInputInterface@Toshi@@UAE_NXZ");
		const auto processEvents = OriginalInput<Method<int, float>>("?ProcessEvents@TInputInterface@Toshi@@UAEHM@Z");

		// Runs the same calls on an original and on our interface and returns what the devices saw.
		const auto run = [](auto&& add, auto&& remove, auto&& deinit, auto&& acquire, auto&& unacquire, auto&& process)
		{
			g_oState = {};
			std::vector<int> results;
			auto* first = new FakeMouse();
			auto* second = new FakeKeyboard();
			auto* third = new FakeController();
			add(first);
			add(second);
			add(nullptr);
			add(third);
			second->m_bIsAcquired = true;
			third->m_bIsAcquired = true;
			results.push_back(acquire());
			g_oState.acquires = false;
			results.push_back(acquire());
			results.push_back(unacquire());
			results.push_back(process(0.1f));
			remove(second);
			remove(nullptr);
			results.push_back(second->GetInputInterface() == nullptr && second->Next() == second);
			results.push_back(first->Next() == third && third->Prev() == first);
			delete second;
			results.push_back(process(0.1f));
			results.push_back(deinit());
			return std::make_pair(results, g_oState.calls);
		};

		OriginalObject<FakeInterface> original("??0TInputInterface@Toshi@@QAE@XZ", "??1TInputInterface@Toshi@@UAE@XZ");
		FakeInterface ours;
		const auto expected =
		    run([&](TInputDevice* device) { addDevice(original.Get(), device); }, [&](TInputDevice* device)
		        { removeDevice(original.Get(), device); }, [&] { return deinitialise(original.Get()); },
		        [&] { return acquireAll(original.Get()); }, [&] { return unacquireAll(original.Get()); },
		        [&](float deltaTime) { return processEvents(original.Get(), deltaTime); });
		const auto actual =
		    run([&](TInputDevice* device) { ours.AddDevice(device); }, [&](TInputDevice* device)
		        { ours.RemoveDevice(device); }, [&] { return ours.Deinitialise(); }, [&] { return ours.AcquireAll(); },
		        [&] { return ours.UnacquireAll(); }, [&](float deltaTime) { return ours.ProcessEvents(deltaTime); });
		CHECK(expected.first == actual.first);
		CHECK(expected.second == actual.second);
		CHECK(original.AsFake()->GetDevices().Count() == ours.GetDevices().Count());
	}
}

#endif
