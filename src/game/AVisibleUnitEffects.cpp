// What happens at the breakpoints of a unit's animations: blood, sparks, splashes and footsteps.

#include "game/AAnimBreakpoint.h"
#include "game/AAnimParticleLibrary.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/ABloodParticles.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ALocator.h"
#include "game/AParam.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ASoundManager.h"
#include "game/ASparkParticles.h"
#include "game/ASplashParticles.h"
#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitTraits.h"
#include "game/AVibrationManager.h"
#include "game/AVisibleUnit.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/TResource.h"

using Library = AAnimParticleLibrary;
using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TVector3;

namespace
{

constexpr float FRAME_RATE = 30.0f;
constexpr unsigned char BREAKPOINT_GENERIC = 0;

// The sounds of heavy feet in water. Our names.
constexpr int SOUND_WATER_STEP_SMALL = 0x87;
constexpr int SOUND_WATER_STEP_MEDIUM = 0x69;
constexpr int SOUND_WATER_STEP_LARGE = 0xA6;

float GetFloat(const AParams& data, Library::EffectParam param)
{
	return data.GetParam(param).GetFloat();
}

ALocator* FindLocator(AAnimatableObject& object, const AParams& data)
{
	return object.GetLocatorSet()->GetLocator(data.GetParam(Library::EFFECT_LOCATOR).GetString());
}

// The settings that don't depend on the kind of effect. The particles start here.
void StartEffect(ASplashParticles& particles, const AParams& data, ALocator* locator, AVisibleUnit& unit)
{
	const int flags = data.GetParam(Library::EFFECT_FLAGS).GetInt32();
	particles.SetLifeLostPerSecond(GetFloat(data, Library::EFFECT_LIFE_LOST));
	particles.SetColours(data.GetParam(Library::EFFECT_START_COLOUR).GetVector4(),
	                     data.GetParam(Library::EFFECT_END_COLOUR).GetVector4());
	particles.SetChangingColour(true);
	particles.SetEmission(static_cast<Library::EmitSpeed>(data.GetParam(Library::EFFECT_EMIT_SPEED).GetInt32()),
	                      GetFloat(data, Library::EFFECT_EMIT_TIME));
	particles.SetLocator(locator);
	particles.SetStartSizeRandom(GetFloat(data, Library::EFFECT_START_SIZE_RANDOM));
	particles.SetLifeLostRandom(GetFloat(data, Library::EFFECT_LIFE_LOST_RANDOM));
	particles.SetForceRandoms(GetFloat(data, Library::EFFECT_DIRECTION_RANDOM),
	                          GetFloat(data, Library::EFFECT_FORCE_RANDOM),
	                          GetFloat(data, Library::EFFECT_WEIGHT_RANDOM));
	particles.SetLocatorOffset(data.GetParam(Library::EFFECT_OFFSET).GetVector3(),
	                           (flags & Library::SETTING_OFFSET_IN_WORLD) != 0);
	particles.SetLocatorDirection(data.GetParam(Library::EFFECT_DIRECTION).GetVector3(),
	                              (flags & Library::SETTING_DIRECTION_IN_WORLD) != 0);
	particles.SetOwner(&unit);
	particles.SetNumParticles(
	    static_cast<unsigned int>(static_cast<int>(GetFloat(data, Library::EFFECT_AMOUNT) * 100.0f)));
}

// A splash of water. The better water makes its own rings.
void CreateWaterSplash(const TVector3& position, const TVector3& forward, ASteer& steer, int flags)
{
	const char* name = "Large_Splash";
	if ((flags & Library::SETTING_SMALL_SPLASH) != 0)
		name = "Small_Splash";
	else if ((flags & Library::SETTING_MEDIUM_SPLASH) != 0)
		name = "Medium_Splash";
	if (!AParkManager::GetTerrain()->GetTerrainShader()->IsHighEndWater())
		jpog::GetParticleSystem()->CreateWaterSplashParticles(position);
	const Library::AAnimParticleSetting* setting = jpog::FindParticleSetting(TCString(name));
	if (!setting)
		return;
	ASplashParticles* particles = jpog::CreateSplash(position, steer.GetFacingDir(), *setting, 0.0f);
	if (!particles)
		return;
	particles->SetMaterial(AParticleSystem::MATERIAL_SPLASH);
	const bool isInWorld = (setting->m_uiFlags & Library::SETTING_DIRECTION_IN_WORLD) != 0;
	particles->SetLocatorDirection(isInWorld ? setting->m_vDirection : forward, isInWorld);
	particles->SetSetting(*setting);
}

void AddEffect(AAnimatableObject& object, OBJECT_ANIM_STATES state, const TCString& animation, int frame,
               const AAnimFnPtrWrapper& callback, const AParams& data)
{
	AAnimBreakpoint breakpoint;
	breakpoint.SetBPData(BREAKPOINT_GENERIC, static_cast<float>(frame) / FRAME_RATE, data, callback);
	object.AddAnimBreakpoint(state, animation, &breakpoint);
}

// False if the animation has no such name.
bool ReadAnimation(const PProperties& properties, TCString& name, OBJECT_ANIM_STATES& state)
{
	TPCString text;
	if (!AUnitFactoryUnitType::GetUnitAttribute(text, "animname", &properties))
		return false;
	name = text.GetCString();
	state = AAnimatableObjectType::FindState(name); // which it cuts off
	return state != OBJECT_ANIM_COUNT;
}

// Whether the locator exists.
bool ReadLocator(const PProperties& properties, ALocatorSet& locators, TPCString& name)
{
	return AUnitFactoryUnitType::GetUnitAttribute(name, "bone", &properties) &&
	       locators.GetLocator(name.GetCString()) != nullptr;
}

// Quirk `effect-direction`: only the first of the three that is there counts, and the others are 0, as in the original.
TVector3 ReadDirection(const PProperties& properties)
{
	TVector3 direction = TVector3::VEC_ZERO;
	if (AUnitFactoryUnitType::GetUnitAttribute(direction.x, "locatordirx", &properties) ||
	    AUnitFactoryUnitType::GetUnitAttribute(direction.y, "locatordiry", &properties) ||
	    AUnitFactoryUnitType::GetUnitAttribute(direction.z, "locatordirz", &properties))
		return direction;
	return TVector3::VEC_POSX;
}

// Sets or removes a flag if the property is there.
void ReadWorldFlag(int& flags, const PProperties& properties, const char* name, int flag)
{
	TPCString text;
	if (!AUnitFactoryUnitType::GetUnitAttribute(text, name, &properties))
		return;
	if (text.GetCString().CompareNoCase("world", -1) == 0)
		flags |= flag;
	else
		flags &= ~flag;
}

} // namespace

void AVisibleUnit::LoadParticlesFromINX()
{
	ALocatorSet* locators = m_pAnimatableObject->GetLocatorSet();
	AParams data;

	// Effects with all their settings.
	if (const PProperties* effects = m_pTypeInfo->GetSubSection("dinoparticles"))
	{
		int numAnimations = 0;
		AUnitFactoryUnitType::GetUnitAttribute(numAnimations, "numanims", effects);
		for (int i = 0; i < numAnimations; ++i)
		{
			const PProperties* animation = AUnitFactoryUnitType::GetSubSection("anim", i, effects);
			TCString name;
			OBJECT_ANIM_STATES state;
			if (!animation || !ReadAnimation(*animation, name, state))
				continue;
			int numEffects = 0;
			AUnitFactoryUnitType::GetUnitAttribute(numEffects, "numeffects", animation);
			for (int j = 0; j < numEffects; ++j)
			{
				const PProperties* effect = AUnitFactoryUnitType::GetSubSection("effect", j, animation);
				TPCString locator;
				if (!effect || !ReadLocator(*effect, *locators, locator)) // the original doesn't check the effect
					continue;
				Library::AAnimParticleSetting setting;
				setting.Read(*effect);
				setting.m_vDirection = ReadDirection(*effect);
				setting.FillParams(data);
				data.SetParam(Library::EFFECT_LOCATOR, AParam(locator.GetCString()));
				int frame = 0;
				AUnitFactoryUnitType::GetUnitAttribute(frame, "framenum", effect);
				AddEffect(*m_pAnimatableObject, state, name, frame, setting.m_oCallback, data);
			}
		}
	}

	// Sections with the name of an effect of the library.
	const PProperties& properties = *m_pTypeInfo->GetProperties();
	for (auto it = properties.Begin(); it != properties.End(); ++it)
	{
		const PProperties* effect = it->GetValue()->GetProperties();
		if (!effect)
			continue;
		const TCString effectName = it->GetName().GetString().GetCString();
		const Library::AAnimParticleSetting* setting = jpog::FindParticleSetting(effectName);
		if (!setting)
			continue;
		TCString name;
		OBJECT_ANIM_STATES state;
		TPCString locator;
		int frame = 0;
		if (!ReadAnimation(*effect, name, state) || !ReadLocator(*effect, *locators, locator) ||
		    !AUnitFactoryUnitType::GetUnitAttribute(frame, "framenum", effect))
			continue;
		setting->FillParams(data);
		TVector3 offset = TVector3::VEC_ZERO;
		AUnitFactoryUnitType::GetUnitAttribute(offset.x, "locatoroffsetx", effect);
		AUnitFactoryUnitType::GetUnitAttribute(offset.y, "locatoroffsety", effect);
		AUnitFactoryUnitType::GetUnitAttribute(offset.z, "locatoroffsetz", effect);
		data.SetParam(Library::EFFECT_OFFSET, AParam(offset));
		data.SetParam(Library::EFFECT_DIRECTION, AParam(ReadDirection(*effect)));

		int flags = static_cast<int>(setting->m_uiFlags);
		ReadWorldFlag(flags, *effect, "locatoroffsettype", Library::SETTING_OFFSET_IN_WORLD);
		ReadWorldFlag(flags, *effect, "locatdirtype", Library::SETTING_DIRECTION_IN_WORLD); // sic
		if (effectName.CompareNoCase("Medium", 6) == 0)
			flags |= Library::SETTING_MEDIUM_SPLASH;
		else if (effectName.CompareNoCase("Large", 5) == 0)
			flags |= Library::SETTING_LARGE_SPLASH;
		else
			flags |= Library::SETTING_SMALL_SPLASH;
		data.SetParam(Library::EFFECT_FLAGS, AParam(flags));
		data.SetParam(Library::EFFECT_LOCATOR, AParam(locator.GetCString()));
		AddEffect(*m_pAnimatableObject, state, name, frame, setting->m_oCallback, data);
	}
}

void AVisibleUnit::BloodCallback(const AAnimBreakpoint* breakpoint)
{
	if (!m_pAnimatableObject->IsRender())
		return;
	const AParams& data = breakpoint->GetUserData();
	ALocator* locator = FindLocator(*m_pAnimatableObject, data);
	if (!locator)
		return;
	TVector3 position;
	TVector3 forward;
	locator->GetTranslate(position);
	locator->GetForward(forward);
	ABloodParticles* particles = jpog::GetParticleSystem()->CreateBloodParticles(
	    position, forward, GetFloat(data, Library::EFFECT_START_SIZE), GetFloat(data, Library::EFFECT_END_SIZE),
	    GetFloat(data, Library::EFFECT_RADIUS), GetFloat(data, Library::EFFECT_WEIGHT),
	    GetFloat(data, Library::EFFECT_FORCE), 0.0f);
	if (particles)
		StartEffect(*particles, data, locator, *this);
}

void AVisibleUnit::SparkCallback(const AAnimBreakpoint* breakpoint)
{
	if (!m_pAnimatableObject->IsRender())
		return;
	const AParams& data = breakpoint->GetUserData();
	ALocator* locator = FindLocator(*m_pAnimatableObject, data);
	if (!locator)
		return;
	TVector3 position;
	TVector3 forward;
	locator->GetTranslate(position);
	locator->GetForward(forward);
	ASparkParticles* particles = jpog::GetParticleSystem()->CreateSparkParticles(
	    position, forward, GetFloat(data, Library::EFFECT_RADIUS), GetFloat(data, Library::EFFECT_WEIGHT),
	    GetFloat(data, Library::EFFECT_FORCE), 0.0f);
	if (!particles)
		return;
	particles->SetShape(GetFloat(data, Library::EFFECT_SPARK_HEAD), -GetFloat(data, Library::EFFECT_SPARK_TAIL),
	                    GetFloat(data, Library::EFFECT_SPARK_WIDTH));
	StartEffect(*particles, data, locator, *this);
}

// Dust, or a splash of water if the locator is under water.
void AVisibleUnit::SplashCallback(const AAnimBreakpoint* breakpoint)
{
	if (!m_pAnimatableObject->IsRender())
		return;
	const AParams& data = breakpoint->GetUserData();
	const int flags = data.GetParam(Library::EFFECT_FLAGS).GetInt32();
	const bool canSplash = (flags & Library::SETTING_SPLASH_IN_WATER) != 0;
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	const bool isRaining =
	    weather == AWeatherManager::WEATHER_LIGHT_RAIN || weather == AWeatherManager::WEATHER_HEAVY_RAIN;
	const bool isWrongWeather =
	    (flags & (isRaining ? Library::SETTING_ONLY_IN_DRY : Library::SETTING_ONLY_IN_WET)) != 0;
	if (isWrongWeather && !canSplash)
		return;

	ALocator* locator = FindLocator(*m_pAnimatableObject, data);
	if (!locator)
		return;
	TVector3 position;
	TVector3 forward;
	TVector3 forwardX;
	locator->GetTranslate(position);
	locator->GetForward(forward);
	locator->GetForwardX(forwardX);
	const TVector3& offset = data.GetParam(Library::EFFECT_OFFSET).GetVector3();
	if ((flags & Library::SETTING_OFFSET_IN_WORLD) != 0)
	{
		position.Add(offset);
	}
	else
	{
		TVector3 forwardY;
		TVector3 forwardZ;
		locator->GetForwardY(forwardY);
		locator->GetForwardZ(forwardZ);
		position.Add(forwardX * offset.x);
		position.Add(forwardY * offset.y);
		position.Add(forwardZ * offset.z);
	}

	const bool isInWater = position.y >= 0.0f;
	if (isInWater && (flags & Library::SETTING_ONLY_ABOVE_WATER) != 0)
		return;
	if (isInWater && canSplash)
	{
		position.y = -0.05f; // just above the water
		CreateWaterSplash(position, forwardX, *m_pSteer, flags);
		return;
	}
	if (isWrongWeather)
		return;
	ASplashParticles* particles = jpog::GetParticleSystem()->CreateSplashParticles(
	    position, forward, GetFloat(data, Library::EFFECT_START_SIZE), GetFloat(data, Library::EFFECT_END_SIZE),
	    GetFloat(data, Library::EFFECT_RADIUS), GetFloat(data, Library::EFFECT_WEIGHT),
	    GetFloat(data, Library::EFFECT_FORCE), 0.0f);
	if (!particles)
		return;
	particles->SetMaterial(AParticleSystem::MATERIAL_SMOKE);
	StartEffect(*particles, data, locator, *this);
}

// Shakes the camera and the gamepad and plays the sound.
void AVisibleUnit::FootstepCallback(const AAnimBreakpoint* breakpoint)
{
	if (!m_pAnimatableObject->IsRender())
		return;
	const AParams& data = breakpoint->GetUserData(); // see LoadSoundBreakPointsFromINX
	if (data.GetParam(1).GetFloat() > 0.0f)
	{
		if (ACamera* camera = jpog::GetCameraManager()->GetActiveCamera())
		{
			ACamera::AShakeData shake;
			shake.position = m_pSteer->GetPosition();
			shake.duration = data.GetParam(0).GetFloat();
			shake.strength = data.GetParam(1).GetFloat();
			shake.range = data.GetParam(2).GetFloat();
			shake.decay = data.GetParam(3).GetFloat();
			camera->AddShake(shake, false);
		}
	}

	int sound = data.GetParam(4).GetInt32();
	if (sound <= 0)
		return;
	const TVector3 position = m_pSteer->GetPosition();
	ASimJPTerrain* terrain = AParkManager::GetTerrain();
	const bool isInWater =
	    terrain && terrain->IsWater(static_cast<unsigned int>(position.x), static_cast<unsigned int>(position.z));
	const Toshi::TVector4 place(position.x, position.y, position.z, 1.0f);
	switch (static_cast<int>(GetTrait(TRAIT_STEP_CATEGORY)))
	{
	case 1:
		if (isInWater)
			sound = SOUND_WATER_STEP_SMALL;
		break;
	case 2:
		if (isInWater)
			sound = SOUND_WATER_STEP_MEDIUM;
		AVibrationManager::GetVibrationManager()->AddVibration(place, 128.0f, 1.0f, 10.0f, 60.0f, 2);
		break;
	case 3:
		if (isInWater)
			sound = SOUND_WATER_STEP_LARGE;
		AVibrationManager::GetVibrationManager()->AddVibration(place, 255.0f, 1.0f, 10.0f, 60.0f, 2);
		break;
	default:
		break;
	}
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const int channel = sounds.PlaySound3D(sound, position, 1, 1.0f);
	sounds.SetPitch(channel, jpog::GetGameRandom().GetFloat2() * 0.2f + 1.0f);
	sounds.SetPaused(channel, false);
}
