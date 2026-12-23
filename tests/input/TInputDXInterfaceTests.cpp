// TInputDXInterface.dll against the original (x86 only). Both run on the same scripted fake of
// DirectInput, and every call to it and every thrown event is recorded and compared in order.

#include "support/Differential.h"
#include "support/OriginalModule.h"
#include "toshi/inputdx/TInputDXDevice.h"
#include "toshi/inputdx/TInputDXInterface.h"

#include <bit>
#include <cstring>
#include <doctest/doctest.h>
#include <functional>
#include <iterator>
#include <random>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

// EnumerateDeviceCallback is private; an explicit instantiation may name it.
using EnumerateDevices = int(TSTDCALL*)(const DIDEVICEINSTANCEA* instance, void* input);
EnumerateDevices OurEnumerateDevices();
template <EnumerateDevices Callback> struct PrivateCallback
{
	friend EnumerateDevices OurEnumerateDevices() { return Callback; }
};
template struct PrivateCallback<&TInputDXInterface::EnumerateDeviceCallback>;

// --- The recording -----------------------------------------------------------------------------

std::vector<std::string> g_oTrace;

std::string Text(float value)
{
	return "f" + std::to_string(std::bit_cast<uint32_t>(value));
}
template <class Value> std::string Text(Value value)
{
	return std::to_string(value);
}

template <class... Values> void Trace(const char* what, Values... values)
{
	std::string line = what;
	((line += " " + Text(values)), ...);
	g_oTrace.push_back(line);
}

// --- The fake DirectInput ----------------------------------------------------------------------

struct Script
{
	std::mt19937 random;
	int failureOdds; // one in this many calls fails; 0 for never
	int wheelStep;
	unsigned char keys[256];
	DIMOUSESTATE mouse;
	DIJOYSTATE controller;
	std::vector<DIDEVICEOBJECTDATA> changes;

	int Pick(int count) { return static_cast<int>(random() % static_cast<unsigned int>(count)); }

	void Reset(unsigned int seed, int odds)
	{
		random.seed(seed);
		failureOdds = odds;
		wheelStep = 120;
		std::memset(keys, 0, sizeof(keys));
		mouse = {};
		controller = {};
		changes.clear();
	}

	HRESULT Result()
	{
		constexpr HRESULT kFailures[] = {DIERR_INPUTLOST, DIERR_NOTACQUIRED, DIERR_GENERIC, S_FALSE};
		return failureOdds != 0 && Pick(failureOdds) == 0 ? kFailures[Pick(4)] : DI_OK;
	}
};
Script g_oScript;

constexpr int kNamedKeys[] = {DIK_ESCAPE, DIK_A, DIK_SPACE, DIK_F12, DIK_RMENU, DIK_SLEEP, 0x54, 0xEE};

class FakeDirectDevice : public IDirectInputDevice8A
{
public:
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
	ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
	ULONG STDMETHODCALLTYPE Release() override
	{
		Trace("Release");
		delete this;
		return 0;
	}
	HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS caps) override
	{
		Trace("GetCapabilities", caps->dwSize);
		caps->dwAxes = 3;
		caps->dwButtons = 5;
		return DI_OK;
	}
	HRESULT STDMETHODCALLTYPE EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA callback, LPVOID context, DWORD flags) override
	{
		Trace("EnumObjects", flags);
		for (const int key : kNamedKeys)
		{
			DIDEVICEOBJECTINSTANCEA object = {};
			object.dwSize = sizeof(object);
			object.dwOfs = static_cast<DWORD>(key);
			strcpy_s(object.tszName, ("Key " + std::to_string(key)).c_str());
			Trace("object", callback(&object, context));
		}
		return DI_OK;
	}
	HRESULT STDMETHODCALLTYPE GetProperty(REFGUID property, LPDIPROPHEADER header) override
	{
		Trace("GetProperty", IdOf(property), header->dwSize, header->dwHeaderSize, header->dwObj, header->dwHow);
		reinterpret_cast<DIPROPDWORD*>(header)->dwData = static_cast<DWORD>(g_oScript.wheelStep);
		return g_oScript.wheelStep != 0 ? DI_OK : DIERR_OBJECTNOTFOUND;
	}
	HRESULT STDMETHODCALLTYPE SetProperty(REFGUID property, LPCDIPROPHEADER header) override
	{
		Trace("SetProperty", IdOf(property), header->dwSize, header->dwHeaderSize, header->dwObj, header->dwHow,
		      reinterpret_cast<const DIPROPDWORD*>(header)->dwData);
		return g_oScript.Result();
	}
	HRESULT STDMETHODCALLTYPE Acquire() override
	{
		Trace("Acquire");
		return g_oScript.Result();
	}
	HRESULT STDMETHODCALLTYPE Unacquire() override
	{
		Trace("Unacquire");
		return g_oScript.Result();
	}
	HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD size, LPVOID data) override
	{
		Trace("GetDeviceState", size);
		const HRESULT result = g_oScript.Result();
		if (FAILED(result))
			return result;
		const void* state = size == sizeof(g_oScript.keys)         ? static_cast<const void*>(g_oScript.keys)
		                    : size == sizeof(g_oScript.mouse)      ? static_cast<const void*>(&g_oScript.mouse)
		                    : size == sizeof(g_oScript.controller) ? static_cast<const void*>(&g_oScript.controller)
		                                                           : nullptr;
		REQUIRE(state != nullptr);
		std::memcpy(data, state, size);
		return result;
	}
	HRESULT STDMETHODCALLTYPE GetDeviceData(DWORD size, LPDIDEVICEOBJECTDATA data, LPDWORD count, DWORD flags) override
	{
		Trace("GetDeviceData", size, data != nullptr, *count, flags);
		const HRESULT result = g_oScript.Result();
		if (FAILED(result))
			return result;
		if (data != nullptr)
		{
			REQUIRE(g_oScript.changes.size() <= *count);
			std::copy(g_oScript.changes.begin(), g_oScript.changes.end(), data);
		}
		*count = static_cast<DWORD>(g_oScript.changes.size());
		return result;
	}
	HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT format) override
	{
		Trace("SetDataFormat", format->dwFlags, format->dwDataSize, format->dwNumObjs);
		return g_oScript.Result();
	}
	HRESULT STDMETHODCALLTYPE SetEventNotification(HANDLE) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND window, DWORD level) override
	{
		Trace("SetCooperativeLevel", window != nullptr, level);
		return g_oScript.Result();
	}
	HRESULT STDMETHODCALLTYPE GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA, DWORD, DWORD) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE GetDeviceInfo(LPDIDEVICEINSTANCEA) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE RunControlPanel(HWND, DWORD) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE, DWORD, REFGUID) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE CreateEffect(REFGUID, LPCDIEFFECT, LPDIRECTINPUTEFFECT*, LPUNKNOWN) override
	{
		return Unexpected();
	}
	HRESULT STDMETHODCALLTYPE EnumEffects(LPDIENUMEFFECTSCALLBACKA, LPVOID, DWORD) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE GetEffectInfo(LPDIEFFECTINFOA, REFGUID) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE GetForceFeedbackState(LPDWORD) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE SendForceFeedbackCommand(DWORD) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK, LPVOID, DWORD) override
	{
		return Unexpected();
	}
	HRESULT STDMETHODCALLTYPE Escape(LPDIEFFESCAPE) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE Poll() override
	{
		Trace("Poll");
		return g_oScript.Result();
	}
	HRESULT STDMETHODCALLTYPE SendDeviceData(DWORD, LPCDIDEVICEOBJECTDATA, LPDWORD, DWORD) override
	{
		return Unexpected();
	}
	HRESULT STDMETHODCALLTYPE EnumEffectsInFile(LPCSTR, LPDIENUMEFFECTSINFILECALLBACK, LPVOID, DWORD) override
	{
		return Unexpected();
	}
	HRESULT STDMETHODCALLTYPE WriteEffectToFile(LPCSTR, DWORD, LPDIFILEEFFECT, DWORD) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE BuildActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE SetActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) override { return Unexpected(); }
	HRESULT STDMETHODCALLTYPE GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA) override { return Unexpected(); }

private:
	virtual ~FakeDirectDevice() = default;

	// DirectInput's properties are small numbers in place of a GUID's address.
	static unsigned int IdOf(REFGUID property)
	{
		return static_cast<unsigned int>(reinterpret_cast<uintptr_t>(&property));
	}
	static HRESULT Unexpected()
	{
		FAIL_CHECK("a DirectInput method the original doesn't use");
		return E_NOTIMPL;
	}
};

class FakeDirectInput : public IDirectInput8A
{
public:
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
	ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
	ULONG STDMETHODCALLTYPE Release() override
	{
		Trace("DirectInput Release");
		return 0;
	}
	HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID guid, LPDIRECTINPUTDEVICE8A* device, LPUNKNOWN) override
	{
		Trace("CreateDevice", guid.Data1);
		const HRESULT result = g_oScript.Result();
		if (result == DI_OK)
			*device = new FakeDirectDevice();
		return result;
	}
	HRESULT STDMETHODCALLTYPE EnumDevices(DWORD, LPDIENUMDEVICESCALLBACKA, LPVOID, DWORD) override { return E_NOTIMPL; }
	HRESULT STDMETHODCALLTYPE GetDeviceStatus(REFGUID) override { return E_NOTIMPL; }
	HRESULT STDMETHODCALLTYPE RunControlPanel(HWND, DWORD) override { return E_NOTIMPL; }
	HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE, DWORD) override { return E_NOTIMPL; }
	HRESULT STDMETHODCALLTYPE FindDevice(REFGUID, LPCSTR, LPGUID) override { return E_NOTIMPL; }
	HRESULT STDMETHODCALLTYPE EnumDevicesBySemantics(LPCSTR, LPDIACTIONFORMATA, LPDIENUMDEVICESBYSEMANTICSCBA, LPVOID,
	                                                 DWORD) override
	{
		return E_NOTIMPL;
	}
	HRESULT STDMETHODCALLTYPE ConfigureDevices(LPDICONFIGUREDEVICESCALLBACK, LPDICONFIGUREDEVICESPARAMSA, DWORD,
	                                           LPVOID) override
	{
		return E_NOTIMPL;
	}
};
FakeDirectInput g_oDirectInput;

// --- The two sides -----------------------------------------------------------------------------

bool InputDXMissing()
{
	return !OriginalModule::TInputDXInterface().IsLoaded();
}

template <typename Fn> Fn OriginalInputDX(const char* mangledName)
{
	const Fn fn = OriginalModule::TInputDXInterface().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

// The original's functions or ours. The objects have the same layout and vtable order.
struct Side
{
	std::function<void(void*)> constructInterface;
	std::function<void(void*)> destructInterface;
	EnumerateDevices enumerate;
	std::function<TInputDXDeviceController*()> createController;
	std::function<bool(TInputDXDeviceController*, const DIDEVICEINSTANCEA*, IDirectInputDevice8A*)> bindController;
	std::function<void(TInputDevice*, TLString*, int)> getKeyName;
	std::function<int(TInputDXDeviceController*, int)> buttonToDoodad;
};

Side OriginalSide()
{
	Side side;
	side.constructInterface = OriginalInputDX<Method<void>>("??0TInputDXInterface@Toshi@@QAE@XZ");
	side.destructInterface = OriginalInputDX<Method<void>>("??1TInputDXInterface@Toshi@@UAE@XZ");
	side.enumerate = OriginalInputDX<EnumerateDevices>(
	    "?EnumerateDeviceCallback@TInputDXInterface@Toshi@@CGHPBUDIDEVICEINSTANCEA@@PAX@Z");
	const auto create =
	    OriginalInputDX<TObject*(TSTDCALL*)()>("?CreateObject@TInputDXDeviceController@Toshi@@CGPAVTObject@2@XZ");
	side.createController = [=] { return static_cast<TInputDXDeviceController*>(create()); };
	const auto bind = OriginalInputDX<Method<bool, HWND, const DIDEVICEINSTANCEA*, IDirectInputDevice8A*>>(
	    "?BindToDIDevice@TInputDXDeviceController@Toshi@@QAE?B_NPAUHWND__@@PBUDIDEVICEINSTANCEA@@"
	    "PAUIDirectInputDevice8A@@@Z");
	side.bindController = [=](TInputDXDeviceController* controller, const DIDEVICEINSTANCEA* instance,
	                          IDirectInputDevice8A* device) { return bind(controller, nullptr, instance, device); };
	const auto name = OriginalInputDX<Method<void*, void*, int>>(
	    "?GetLocalisedKeyName@TInputDXDeviceKeyboard@Toshi@@QBE?AVTLString@2@H@Z");
	side.getKeyName = [=](TInputDevice* keyboard, TLString* result, int doodad) { name(keyboard, result, doodad); };
	const auto translate =
	    OriginalInputDX<Method<int, int>>("?TranslateDXButtonToDoodad@TInputDXDeviceController@Toshi@@QBEHH@Z");
	side.buttonToDoodad = [=](TInputDXDeviceController* controller, int button)
	{ return translate(controller, button); };
	return side;
}

Side OurSide()
{
	Side side;
	side.constructInterface = [](void* memory) { new (memory) TInputDXInterface(); };
	side.destructInterface = [](void* memory) { static_cast<TInputDXInterface*>(memory)->~TInputDXInterface(); };
	side.enumerate = OurEnumerateDevices();
	side.createController = [] { return new TInputDXDeviceController(); };
	side.bindController =
	    [](TInputDXDeviceController* controller, const DIDEVICEINSTANCEA* instance, IDirectInputDevice8A* device)
	{ return controller->BindToDIDevice(nullptr, instance, device); };
	side.getKeyName = [](TInputDevice* keyboard, TLString* result, int doodad)
	{ new (result) TLString(static_cast<TInputDXDeviceKeyboard*>(keyboard)->GetLocalisedKeyName(doodad)); };
	side.buttonToDoodad = [](TInputDXDeviceController* controller, int button)
	{ return controller->TranslateDXButtonToDoodad(button); };
	return side;
}

// An interface of one side on the fake DirectInput, with its events recorded.
class Session
{
public:
	explicit Session(const Side& side, HWND window) : m_oSide(side)
	{
		side.constructInterface(m_aMemory);
		IDirectInput8A* directInput = &g_oDirectInput;
		std::memcpy(m_aMemory + sizeof(TInputInterface), &directInput, sizeof(directInput));
		Input()->SetMainWindow(window);
		m_oEvents.Connect(Input()->GetInputEventEmitter(), this, OnEvent, 0);
		m_oChanges.Connect(Input()->GetDeviceChangeEmitter(), this, OnDeviceChange, 0);
	}
	~Session()
	{
		m_oEvents.Disconnect();
		m_oChanges.Disconnect();
		m_oSide.destructInterface(m_aMemory);
	}
	Session(const Session&) = delete;
	Session& operator=(const Session&) = delete;

	TInputDXInterface* Input() { return reinterpret_cast<TInputDXInterface*>(m_aMemory); }
	const Side& Functions() const { return m_oSide; }

	void Enumerate(DWORD type)
	{
		DIDEVICEINSTANCEA instance = {};
		instance.dwSize = sizeof(instance);
		instance.guidInstance.Data1 = 0x1234;
		instance.dwDevType = type;
		Trace("enumerated", m_oSide.enumerate(&instance, m_aMemory), Input()->GetDevices().Count());
	}

private:
	static bool TSTDCALL OnEvent(Session*, TInputInterface*, TInputInterface::InputEvent* event)
	{
		const int axes = event->GetAxisCount();
		Trace("event", event->GetDoodad(), static_cast<int>(event->GetEventType()), event->IsMagnitudeFloat(),
		      axes > 0 ? event->GetMagnitudeFloat(0) : 0.0f, axes > 1 ? event->GetMagnitudeFloat(1) : 0.0f);
		return true;
	}
	static bool TSTDCALL OnDeviceChange(Session*, TInputInterface*, TInputDeviceChangeEvent* event)
	{
		Trace("device change", static_cast<int>(event->GetType()));
		return true;
	}

	const Side& m_oSide;
	alignas(TInputDXInterface) unsigned char m_aMemory[sizeof(TInputDXInterface)] = {};
	TListener<Session, TInputInterface, TInputInterface::InputEvent> m_oEvents;
	TListener<Session, TInputInterface, TInputDeviceChangeEvent> m_oChanges;
};

const HWND kWindow = reinterpret_cast<HWND>(static_cast<uintptr_t>(0x1234));

// Runs `run` on the original and on ours with the same script and compares the recordings.
void Compare(unsigned int seed, int failureOdds, HWND window, const std::function<void(Session&)>& run)
{
	CAPTURE(seed);
	CAPTURE(failureOdds);
	std::vector<std::string> traces[2];
	const Side sides[2] = {OriginalSide(), OurSide()};
	for (int i = 0; i < 2; ++i)
	{
		g_oScript.Reset(seed, failureOdds);
		g_oTrace.clear();
		{
			Session session(sides[i], window);
			run(session);
		}
		traces[i] = g_oTrace;
	}
	CHECK(traces[0].size() == traces[1].size());
	for (std::size_t i = 0; i < std::min(traces[0].size(), traces[1].size()); ++i)
	{
		if (traces[0][i] != traces[1][i])
		{
			CAPTURE(i);
			CHECK(traces[0][i] == traces[1][i]);
			return;
		}
	}
	CHECK(traces[0].size() > 10);
}

// All a device's getters.
template <class Device> void TraceState(Device* device, int firstDoodad)
{
	std::string down;
	for (int doodad = firstDoodad - 2; doodad < firstDoodad + 0x90; ++doodad)
	{
		down += device->IsDown(doodad) ? '1' : '0';
		down += device->WasDown(doodad) ? '1' : '0';
	}
	g_oTrace.push_back(down);
	Trace("counts", device->GetButtonCount(), device->GetAxisCount(), device->IsAcquired());
	std::string axes = "axes";
	for (int doodad = firstDoodad; doodad < firstDoodad + 0x20; ++doodad)
	{
		for (int axis = 0; axis < 3; ++axis)
		{
			const int position = device->GetAxisInt(doodad, axis);
			const float value = device->GetAxisFloat(doodad, axis);
			if (position != 0 || !Same(value, 0.0f))
				axes += " " + Text(position) + " " + Text(value);
		}
	}
	g_oTrace.push_back(axes);
}

void TraceState(TInputDXInterface* input)
{
	for (TInputDevice* device = input->GetDevices().Begin(); device != input->GetDevices().End();
	     device = device->Next())
	{
		const std::string name = device->GetClass().GetName();
		if (name == "TInputDXDeviceMouse")
			TraceState(static_cast<TInputDXDeviceMouse*>(device), 0x30000);
		else if (name == "TInputDXDeviceKeyboard")
			TraceState(static_cast<TInputDXDeviceKeyboard*>(device), 0x20000);
		else
			TraceState(static_cast<TInputDXDeviceController*>(device), 0x10000);
	}
}

void ChangeScript()
{
	Script& script = g_oScript;
	constexpr int kKeys[] = {DIK_TAB,      DIK_LMENU,  DIK_RMENU, DIK_LSHIFT, DIK_RSHIFT, DIK_LCONTROL,
	                         DIK_RCONTROL, DIK_ESCAPE, DIK_A,     DIK_UP,     DIK_SLEEP,  0x54};
	for (int i = script.Pick(4); i > 0; --i)
		script.keys[script.Pick(3) == 0 ? script.Pick(256) : kKeys[script.Pick(12)]] ^= 0x80;

	script.changes.clear();
	for (int i = script.Pick(6); i > 0; --i)
	{
		DIDEVICEOBJECTDATA change = {};
		// Both devices read the same list: keys and the mouse's buttons (12 to 14).
		const int kind = script.Pick(3);
		change.dwOfs = static_cast<DWORD>(kind == 0   ? 12 + script.Pick(4)
		                                  : kind == 1 ? script.Pick(256)
		                                              : kKeys[script.Pick(12)]);
		change.dwData = script.Pick(2) == 0 ? 0x80 : 0;
		script.changes.push_back(change);
	}

	script.mouse.lX = script.Pick(3) == 0 ? 0 : script.Pick(41) - 20;
	script.mouse.lY = script.Pick(3) == 0 ? 0 : script.Pick(41) - 20;
	script.mouse.lZ = script.wheelStep == 0 || script.Pick(2) == 0 ? 0 : (script.Pick(9) - 4) * 60;
	for (BYTE& button : script.mouse.rgbButtons)
		button = script.Pick(2) == 0 ? 0x80 : 0;

	constexpr int kPositions[] = {0,     767,   768,   769,   24499, 24500, 24501, 25267, 25268, 25269, 32000,
	                              32768, 39499, 39500, 39501, 40267, 40268, 40269, 64768, 64769, 65535};
	for (LONG* position : {&script.controller.lX, &script.controller.lY, &script.controller.lZ, &script.controller.lRz})
		*position =
		    script.Pick(2) == 0 ? script.Pick(65536) : kPositions[script.Pick(static_cast<int>(std::size(kPositions)))];
	for (BYTE& button : script.controller.rgbButtons)
		button = script.Pick(3) == 0 ? 0x80 : 0;
}

void RunSteps(Session& session, int steps)
{
	TInputDXInterface* input = session.Input();
	const GamePrecisionScope precision;
	for (int step = 0; step < steps; ++step)
	{
		ChangeScript();
		switch (g_oScript.Pick(12))
		{
		case 0:
			Trace("acquire all", input->AcquireAll());
			break;
		case 1:
			Trace("unacquire all", input->UnacquireAll());
			break;
		case 2:
			Trace("flush all", input->FlushAll());
			break;
		case 3:
			for (TInputDevice* device = input->GetDevices().Begin(); device != input->GetDevices().End();
			     device = device->Next())
				device->StartRepeat(0x30001 - g_oScript.Pick(2) * 0xFFFC, 0.1f, 0.05f);
			break;
		case 4:
			input->RefreshDirect();
			break;
		default:
			Trace("process events", input->ProcessEvents(0.04f));
			break;
		}
		TraceState(input);
	}
}

} // namespace

TEST_SUITE("TInputDXInterface vs original" * doctest::skip(InputDXMissing()))
{
	TEST_CASE("classes")
	{
		const std::pair<const char*, const TClass*> classes[] = {
		    {"?m_sClass@TInputDXInterface@Toshi@@2VTClass@2@A", &TInputDXInterface::m_sClass},
		    {"?m_sClass@TInputDXDeviceController@Toshi@@2VTClass@2@A", &TInputDXDeviceController::m_sClass},
		    {"?m_sClass@TInputDXDeviceKeyboard@Toshi@@2VTClass@2@A", &TInputDXDeviceKeyboard::m_sClass},
		    {"?m_sClass@TInputDXDeviceMouse@Toshi@@2VTClass@2@A", &TInputDXDeviceMouse::m_sClass},
		};
		for (const auto& [name, ours] : classes)
		{
			const auto* original = OriginalInputDX<const TClass*>(name);
			CHECK(std::string(original->GetName()) == ours->GetName());
			CHECK(std::string(original->GetParent()->GetName()) == ours->GetParent()->GetName());
			CHECK(original->GetVersion() == ours->GetVersion());
		}
	}

	TEST_CASE("finding devices, also when DirectInput fails")
	{
		for (unsigned int seed = 0; seed < 600; ++seed)
		{
			const int failureOdds = static_cast<int>(seed % 4) * 4;
			Compare(seed, failureOdds, seed % 2 == 0 ? kWindow : nullptr,
			        [](Session& session)
			        {
				        session.Input()->SetExclusiveMode(g_oScript.Pick(2) == 0);
				        constexpr DWORD kTypes[] = {DI8DEVTYPE_MOUSE, DI8DEVTYPE_MOUSE | DIDEVTYPE_HID,
				                                    DI8DEVTYPE_KEYBOARD, DI8DEVTYPE_KEYBOARD | DIDEVTYPE_HID,
				                                    DI8DEVTYPE_GAMEPAD};
				        session.Enumerate(DI8DEVTYPE_MOUSE);
				        for (int i = 0; i < 6; ++i)
					        session.Enumerate(kTypes[g_oScript.Pick(5)]);
			        });
		}
	}

	TEST_CASE("mouse and keyboard")
	{
		for (unsigned int seed = 0; seed < 20; ++seed)
		{
			const int failureOdds = seed % 2 == 0 ? 0 : 25;
			Compare(seed, failureOdds, kWindow,
			        [&](Session& session)
			        {
				        g_oScript.failureOdds = 0;
				        g_oScript.wheelStep = seed % 5 == 0 ? 0 : 120;
				        session.Enumerate(DI8DEVTYPE_MOUSE);
				        session.Enumerate(DI8DEVTYPE_KEYBOARD);
				        g_oScript.failureOdds = failureOdds;
				        RunSteps(session, 200);
			        });
		}
	}

	TEST_CASE("controller")
	{
		for (unsigned int seed = 0; seed < 20; ++seed)
		{
			Compare(seed, seed % 2 == 0 ? 0 : 25, kWindow,
			        [](Session& session)
			        {
				        TInputDXDeviceController* controller = session.Functions().createController();
				        session.Input()->AddDevice(controller);
				        const DIDEVICEINSTANCEA instance = {};
				        Trace("bound",
				              session.Functions().bindController(controller, &instance, new FakeDirectDevice()));
				        for (int button = -1; button < 18; ++button)
					        Trace("button", session.Functions().buttonToDoodad(controller, button));
				        Trace("acquired", controller->Acquire());
				        RunSteps(session, 200);
			        });
		}
	}

	TEST_CASE("the names of the keys")
	{
		Compare(0, 0, kWindow,
		        [](Session& session)
		        {
			        session.Enumerate(DI8DEVTYPE_KEYBOARD);
			        TInputDevice* keyboard = session.Input()->GetDevices().Begin();
			        for (int doodad = 0x1FFFE; doodad < 0x20082; ++doodad)
			        {
				        alignas(TLString) unsigned char memory[sizeof(TLString)];
				        auto* name = reinterpret_cast<TLString*>(memory);
				        session.Functions().getKeyName(keyboard, name, doodad);
				        std::string line = "name ";
				        const TWString& text = name->GetLocalisedString();
				        for (int i = 0; i < static_cast<int>(text.Length()); ++i)
					        line += static_cast<char>(text[i]);
				        g_oTrace.push_back(line);
				        name->~TLString();
			        }
		        });
	}
}
