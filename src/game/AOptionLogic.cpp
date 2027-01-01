#include "game/AOptionLogic.h"

#include "game/ColourCorrection.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"

#include <cstring>
#include <new>

using namespace Toshi;

TClass AOptionLogic::m_sClass("AOptionLogic", &TObject::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                              DeinitialiseStatic, 0x10001);

AOptionLogic::AScreenRes AOptionLogic::m_oScreenRes = {640, 480, 32, 0};
AOptionLogic::LMH AOptionLogic::m_eTextureQuality = LMH_HIGH;
AOptionLogic::LMH AOptionLogic::m_eTerrainDetail = LMH_HIGH;
AOptionLogic::LMH AOptionLogic::m_eTerrainQuality = LMH_HIGH;
AOptionLogic::LMH AOptionLogic::m_eModelQuality = LMH_MEDIUM;
AOptionLogic::LMH AOptionLogic::m_eEffects = LMH_MEDIUM;
AOptionLogic::LMH AOptionLogic::m_eDrawDistance = LMH_MEDIUM;
bool AOptionLogic::m_bWindowed = false;
unsigned int AOptionLogic::s_ui32ModeCount = 0;

namespace
{

// Deviation: the original's array has no bound check (it ends in the zero-filled data).
constexpr unsigned int kMaxModes = 64;

// The original reads the first byte of whatever the setting has: OptionGet gives the brightness for OPTION_WINDOWED.
bool GetBool(const AOptionLogic::AOptionSetting& setting)
{
	unsigned char value;
	std::memcpy(&value, &setting.bValue, sizeof(value));
	return value != 0;
}

} // namespace

AOptionLogic::ASetupMode AOptionLogic::s_aEnumeratedModeArray[kMaxModes];

AOptionLogic::AOptionLogic()
{
}

AOptionLogic::~AOptionLogic()
{
}

TClass& AOptionLogic::GetClass() const
{
	return m_sClass;
}

void AOptionLogic::EnumerateModes()
{
	TNodeList<TRenderAdapter>* adapters = TRenderInterface::GetInterface()->GetAdapterList();
	for (TRenderAdapter* adapter = adapters->Begin(); adapter != adapters->End(); adapter = adapter->Next())
	{
		TNodeList<TRenderAdapter::Mode>* modes = adapter->GetModeList();
		for (TRenderAdapter::Mode* mode = modes->Begin(); mode != modes->End(); mode = mode->Next())
		{
			for (int i = 0; i < adapter->GetNumSupportedDevices(); ++i)
			{
				const TRenderAdapter::Mode::Device* device = mode->GetDevice(i);
				if (device->IsSoftware())
					continue;
				// The original also queries these without using the results.
				if (!device->GetMode()->Is32Bit())
					device->GetMode()->Is16Bit();
				const unsigned int width = device->GetMode()->GetWidth();
				const unsigned int height = device->GetMode()->GetHeight();
				device->GetMode()->GetRefreshRate();
				if (width < 640 || height < 480 || width != height / 3 * 4)
					continue;
				if (device->GetMode()->Is16Bit() && !ModeExists(width, height, 16))
					AddMode(width, height, 16);
				if (device->GetMode()->Is32Bit() && !ModeExists(width, height, 32))
					AddMode(width, height, 32);
			}
		}
	}
}

int AOptionLogic::GetEnumeratedModeCount() const
{
	return static_cast<int>(s_ui32ModeCount);
}

AOptionLogic::ASetupMode& AOptionLogic::GetEnumeratedMode(unsigned int index)
{
	return s_aEnumeratedModeArray[index];
}

bool AOptionLogic::ModeExists(unsigned int width, unsigned int height, unsigned int depth)
{
	for (unsigned int i = 0; i < s_ui32ModeCount; ++i)
	{
		const ASetupMode& mode = s_aEnumeratedModeArray[i];
		if (mode.uiWidth == width && mode.uiHeight == height && mode.uiColourDepth == depth)
			return true;
	}
	return false;
}

void AOptionLogic::AddMode(unsigned int width, unsigned int height, unsigned int depth)
{
	if (s_ui32ModeCount >= kMaxModes)
		return;
	s_aEnumeratedModeArray[s_ui32ModeCount++] = {width, height, depth};
}

void AOptionLogic::GetShaders(TTerrainShader*& terrain, TGrassShader*& grass, TSkinShader*& skin)
{
	TRenderInterface* renderer = TRenderInterface::GetInterface();
	terrain = static_cast<TTerrainShader*>(renderer->FindOrphanedResource("SHTERRAIN", nullptr));
	grass = static_cast<TGrassShader*>(renderer->FindOrphanedResource("SHGRASS", nullptr));
	skin = static_cast<TSkinShader*>(renderer->GetSystemResource(static_cast<TRenderInterface::SYSRESOURCES>(9)));
	if (terrain == nullptr)
	{
		TResource* parent = renderer->GetSystemResource(static_cast<TRenderInterface::SYSRESOURCES>(7));
		terrain = static_cast<TTerrainShader*>(
		    renderer->CreateResource(TClass::Find("TTerrainShaderHAL", nullptr), "SHTERRAIN", parent));
		terrain->Create();
	}
	if (grass != nullptr)
		return;

	TResource* parent = renderer->GetSystemResource(static_cast<TRenderInterface::SYSRESOURCES>(7));
	grass = static_cast<TGrassShader*>(
	    renderer->CreateResource(TClass::Find("TGrassShaderHAL", nullptr), "SHGRASS", parent));
	grass->Create(nullptr);

	// Moves system resource 8 to the end of its siblings, so it comes after the new shader. The
	// original reads the parent's children without a check, so a top-level resource 8 would
	// crash it; here it moves to the end of the top level.
	TResource* moved = renderer->GetSystemResource(static_cast<TRenderInterface::SYSRESOURCES>(8));
	TNodeTree<TResource>* tree = renderer->GetResourceTree();
	TResource* siblingsParent = moved->Parent();
	if (siblingsParent == tree->Root())
		siblingsParent = nullptr;
	tree->Remove(moved, false);
	tree->InsertTail(siblingsParent != nullptr ? siblingsParent : tree->Root(), moved);
}

// The best that is possible, whatever is set now. Nothing uses it.
void AOptionLogic::GetOptionMax(AOptionSetting& setting)
{
	TTerrainShader* terrain;
	TGrassShader* grass;
	TSkinShader* skin;
	GetShaders(terrain, grass, skin);
	switch (setting.eOption)
	{
	case OPTION_SCREENRES:
	case OPTION_TEXTUREQUALITY:
	case OPTION_TERRAINDETAIL:
	case OPTION_EFFECTS:
	case OPTION_DRAWDISTANCE:
		setting.eLMH = LMH_HIGH;
		setting.bValid = true;
		break;
	case OPTION_TERRAINQUALITY:
		setting.eLMH = terrain->IsCapableHighEndTerrain()      ? LMH_HIGH
		               : terrain->IsCapableTerrainDetailPass() ? LMH_MEDIUM
		                                                       : LMH_LOW;
		if (setting.eLMH < m_eTerrainQuality)
			m_eTerrainQuality = setting.eLMH;
		setting.bValid = true;
		break;
	case OPTION_MODELQUALITY: // forgotten in the original
		break;
	case OPTION_GRASS:
		setting.bValue = true;
		setting.bValid = grass->IsCapableGrass(terrain);
		break;
	case OPTION_WATERREFLECTION:
		setting.bValue = true;
		setting.bValid = terrain->IsCapableHighEndWater();
		break;
	case OPTION_WINDOWED:
		setting.bValue = true;
		setting.bValid = true;
		break;
	case OPTION_BRIGHTNESS:
	case OPTION_CONTRAST:
	case OPTION_GAMMA:
		setting.fValue = 1.0f;
		setting.bValid = jpog::GetColourCorrection().IsCapable();
		break;
	case OPTION_COLOURCORRECTION:
		setting.bValue = true;
		setting.bValid = jpog::GetColourCorrection().IsCapable();
		break;
	}
}

// The best that is possible with the other options as they are now. The original calls itself here instead of
// GetOptionMax, without an end; as nothing uses it, nobody noticed.
void AOptionLogic::GetCurrentOptionMax(AOptionSetting& setting)
{
	GetOptionMax(setting);
	TTerrainShader* terrain;
	TGrassShader* grass;
	TSkinShader* skin;
	GetShaders(terrain, grass, skin);
	if (setting.eOption != OPTION_WATERREFLECTION)
		return;
	setting.bValue = true;
	setting.bValid = terrain->IsHighEndTerrain() && terrain->IsCapableHighEndWater();
}

void AOptionLogic::OptionGet(AOptionSetting& setting)
{
	TTerrainShader* terrain;
	TGrassShader* grass;
	TSkinShader* skin;
	GetShaders(terrain, grass, skin);
	jpog::ColourCorrection& colours = jpog::GetColourCorrection();
	switch (setting.eOption)
	{
	case OPTION_SCREENRES:
		setting.oScreenRes = m_oScreenRes;
		setting.bValid = true;
		break;
	case OPTION_TEXTUREQUALITY:
		setting.eLMH = m_eTextureQuality;
		setting.bValid = true;
		break;
	case OPTION_TERRAINDETAIL:
		setting.eLMH = m_eTerrainDetail;
		setting.bValid = true;
		break;
	case OPTION_TERRAINQUALITY:
	{
		// What the terrain shader can do caps the stored quality.
		const LMH capability = terrain->IsHighEndTerrain()      ? LMH_HIGH
		                       : terrain->IsTerrainDetailPass() ? LMH_MEDIUM
		                                                        : LMH_LOW;
		if (capability < m_eTerrainQuality)
			m_eTerrainQuality = capability;
		setting.eLMH = m_eTerrainQuality;
		setting.bValid = true;
		break;
	}
	case OPTION_MODELQUALITY:
		setting.eLMH = m_eModelQuality;
		setting.bValid = true;
		break;
	case OPTION_EFFECTS:
		setting.eLMH = m_eEffects;
		setting.bValid = true;
		break;
	case OPTION_DRAWDISTANCE:
		setting.eLMH = m_eDrawDistance;
		setting.bValid = true;
		break;
	case OPTION_GRASS:
		setting.bValue = grass->IsGrass();
		setting.bValid = grass->IsCapableGrass(terrain);
		break;
	case OPTION_WATERREFLECTION:
		setting.bValue = terrain->IsHighEndWater();
		setting.bValid = terrain->IsCapableHighEndWater();
		if (setting.bValid)
			setting.bValid = terrain->IsHighEndTerrain();
		break;
	case OPTION_WINDOWED:
		setting.bValue = m_bWindowed;
		setting.bValid = false;
		// Quirk `options-brightness-overwrites`: falls through, as in the original, so the brightness overwrites the
		// value.
		[[fallthrough]];
	case OPTION_BRIGHTNESS:
		setting.bValid = colours.IsEnabled();
		setting.fValue = colours.GetBrightness();
		break;
	case OPTION_CONTRAST:
		setting.bValid = colours.IsEnabled();
		setting.fValue = colours.GetContrast();
		break;
	case OPTION_GAMMA:
		setting.bValid = colours.IsEnabled();
		setting.fValue = colours.GetGamma();
		break;
	case OPTION_COLOURCORRECTION:
		setting.bValid = colours.IsCapable();
		setting.bValue = colours.IsEnabled();
		break;
	}
}

bool AOptionLogic::AttemptOptionSet(AOptionSetting& request, AOptionSetting& result)
{
	TTerrainShader* terrain;
	TGrassShader* grass;
	TSkinShader* skin;
	GetShaders(terrain, grass, skin);
	jpog::ColourCorrection& colours = jpog::GetColourCorrection();
	result.eOption = request.eOption;
	switch (request.eOption)
	{
	case OPTION_SCREENRES:
		result = request;
		m_oScreenRes = request.oScreenRes;
		return true;
	case OPTION_TEXTUREQUALITY:
		result = request;
		m_eTextureQuality = request.eLMH;
		return true;
	case OPTION_TERRAINDETAIL:
		result = request;
		m_eTerrainDetail = request.eLMH;
		return true;
	case OPTION_TERRAINQUALITY:
	{
		if (request.eLMH == LMH_LOW || request.eLMH == LMH_MEDIUM)
		{
			terrain->EnableHighEndTerrain(false);
			terrain->EnableTerrainDetailPass(request.eLMH == LMH_MEDIUM);
			terrain->EnableHighEndWater(false);
			skin->SetAlphaBlendMaterial(false);
		}
		else if (request.eLMH == LMH_HIGH)
		{
			terrain->EnableHighEndTerrain(true);
			skin->SetAlphaBlendMaterial(true);
		}
		// What the shader accepted.
		const bool highEnd = terrain->IsHighEndTerrain();
		const bool detailPass = terrain->IsTerrainDetailPass();
		const LMH quality = highEnd ? LMH_HIGH : detailPass ? LMH_MEDIUM : LMH_LOW;
		result.eLMH = quality;
		m_eTerrainQuality = quality;
		return quality == request.eLMH;
	}
	case OPTION_MODELQUALITY:
		result = request;
		m_eModelQuality = request.eLMH;
		return true;
	case OPTION_EFFECTS:
		result = request;
		m_eEffects = request.eLMH;
		return true;
	case OPTION_DRAWDISTANCE:
		result = request;
		m_eDrawDistance = request.eLMH;
		return true;
	case OPTION_GRASS:
		grass->EnableGrass(request.bValue);
		result.bValue = grass->IsGrass();
		return result.bValue == request.bValue;
	case OPTION_WATERREFLECTION:
		terrain->EnableHighEndWater(request.bValue);
		result.bValue = terrain->IsHighEndWater();
		return result.bValue == request.bValue;
	case OPTION_WINDOWED:
		result = request;
		m_bWindowed = request.bValue;
		return true;
	case OPTION_BRIGHTNESS:
		colours.SetBrightness(request.fValue);
		result.fValue = colours.GetBrightness();
		return result.fValue == request.fValue;
	case OPTION_CONTRAST:
		colours.SetContrast(request.fValue);
		result.fValue = colours.GetContrast();
		return result.fValue == request.fValue;
	case OPTION_GAMMA:
		colours.SetGamma(request.fValue);
		result.fValue = colours.GetGamma();
		return result.fValue == request.fValue;
	case OPTION_COLOURCORRECTION:
		colours.Enable(request.bValue);
		result.bValue = colours.IsEnabled();
		return result.bValue == request.bValue;
	}
	return false;
}

// For the options menu, which can go back to them. As in the original, m_bWindowed gets a part of the brightness (see
// OptionGet).
void AOptionLogic::SaveOptions(State& state)
{
	const auto get = [this](OPTION option)
	{
		AOptionSetting setting{};
		setting.eOption = option;
		OptionGet(setting);
		return setting;
	};
	state.m_oScreenRes = get(OPTION_SCREENRES).oScreenRes;
	state.m_eTextureQuality = get(OPTION_TEXTUREQUALITY).eLMH;
	state.m_eTerrainDetail = get(OPTION_TERRAINDETAIL).eLMH;
	state.m_eTerrainQuality = get(OPTION_TERRAINQUALITY).eLMH;
	state.m_eModelQuality = get(OPTION_MODELQUALITY).eLMH;
	state.m_eEffects = get(OPTION_EFFECTS).eLMH;
	state.m_eDrawDistance = get(OPTION_DRAWDISTANCE).eLMH;
	state.m_bWindowed = GetBool(get(OPTION_WINDOWED));
	state.m_fBrightness = get(OPTION_BRIGHTNESS).fValue;
	state.m_fContrast = get(OPTION_CONTRAST).fValue;
	state.m_fGamma = get(OPTION_GAMMA).fValue;
	state.m_bGrass = GetBool(get(OPTION_GRASS));
}

void AOptionLogic::LoadOptions(State& state)
{
	SetOption(OPTION_SCREENRES, state.m_oScreenRes);
	SetOption(OPTION_TEXTUREQUALITY, state.m_eTextureQuality);
	SetOption(OPTION_TERRAINDETAIL, state.m_eTerrainDetail);
	SetOption(OPTION_TERRAINQUALITY, state.m_eTerrainQuality);
	SetOption(OPTION_MODELQUALITY, state.m_eModelQuality);
	SetOption(OPTION_EFFECTS, state.m_eEffects);
	SetOption(OPTION_DRAWDISTANCE, state.m_eDrawDistance);
	SetOption(OPTION_WINDOWED, state.m_bWindowed);
	SetOption(OPTION_BRIGHTNESS, state.m_fBrightness);
	SetOption(OPTION_CONTRAST, state.m_fContrast);
	SetOption(OPTION_GAMMA, state.m_fGamma);
	SetOption(OPTION_GRASS, state.m_bGrass);
}

bool AOptionLogic::SetOption(OPTION option, float value)
{
	AOptionSetting request{};
	AOptionSetting result{};
	request.eOption = option;
	request.fValue = value;
	return AttemptOptionSet(request, result);
}

bool AOptionLogic::SetOption(OPTION option, AScreenRes& value)
{
	AOptionSetting request{};
	AOptionSetting result{};
	request.eOption = option;
	request.oScreenRes = value;
	return AttemptOptionSet(request, result);
}

bool AOptionLogic::SetOption(OPTION option, LMH value)
{
	AOptionSetting request{};
	AOptionSetting result{};
	request.eOption = option;
	request.eLMH = value;
	return AttemptOptionSet(request, result);
}

bool AOptionLogic::SetOption(OPTION option, bool value)
{
	AOptionSetting request{};
	AOptionSetting result{};
	request.eOption = option;
	request.bValue = value;
	return AttemptOptionSet(request, result);
}

bool AOptionLogic::GetOption(OPTION option, float& value)
{
	AOptionSetting setting{};
	setting.eOption = option;
	OptionGet(setting);
	value = setting.fValue;
	return setting.bValid;
}

bool AOptionLogic::GetOption(OPTION option, AScreenRes& value)
{
	AOptionSetting setting{};
	setting.eOption = option;
	OptionGet(setting);
	value = setting.oScreenRes;
	return setting.bValid;
}

bool AOptionLogic::GetOption(OPTION option, LMH& value)
{
	AOptionSetting setting{};
	setting.eOption = option;
	OptionGet(setting);
	value = setting.eLMH;
	return setting.bValid;
}

bool AOptionLogic::GetOption(OPTION option, bool& value)
{
	AOptionSetting setting{};
	setting.eOption = option;
	OptionGet(setting);
	value = GetBool(setting);
	return setting.bValid;
}

TObject* TSTDCALL AOptionLogic::CreateObject()
{
	return new AOptionLogic();
}

TObject* TSTDCALL AOptionLogic::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AOptionLogic();
}

void TSTDCALL AOptionLogic::InitialiseStatic()
{
}

void TSTDCALL AOptionLogic::DeinitialiseStatic()
{
}
