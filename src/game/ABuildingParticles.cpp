#include "game/ABuildingParticles.h"

#include "game/AAvoidanceBeconParticles.h"
#include "game/AFireParticles.h"
#include "game/ALocator.h"
#include "game/ASmokeParticles.h"
#include "game/ASparkParticles.h"
#include "game/ParkState.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/strings/TCString.h"

#include <algorithm>
#include <string>
#include <vector>

using Toshi::TCString;
using Toshi::TMath;
using Toshi::TPCString;
using Toshi::TVector3;
using Toshi::TVector4;

namespace
{

constexpr float HEALTH_SPEED = 400.0f; // for each second

// A value at the start and at the end of the effect.
template <class T> struct Range
{
	Range(const T& value) : start(value), end(value) {}

	float At(float strength) const { return TMath::LERP(static_cast<float>(start), static_cast<float>(end), strength); }

	T start;
	T end;
};

template <> float Range<TVector4>::At(float) const = delete;

TVector4 MixColours(const Range<TVector4>& colours, float strength)
{
	TVector4 colour;
	colour.Lerp(colours.start, colours.end, strength);
	return colour;
}

// The first values are those of an unknown type.
struct Settings
{
	std::string name;
	ABuildingParticles::Type type = ABuildingParticles::TYPE_SMOKE;
	AParticleSystem::MATERIAL material = AParticleSystem::MATERIAL_SMOKE;
	bool isRemovedWhenFinished = false;
	Range<int> count = 20;
	Range<float> radius = 0.0f;
	Range<float> startSize = 10.0f;
	Range<float> endSize = 2.0f;
	Range<float> lifeLost = 0.2f; // for each second
	Range<float> lifeLostRandom = 0.2f;
	Range<float> directionRandom = 0.2f;
	Range<float> force = 1.0f;
	Range<float> forceRandom = 0.5f;
	Range<float> weight = 0.2f;
	Range<float> sparkHead = 0.0f;
	Range<float> sparkTail = 0.0f;
	Range<float> sparkWidth = 0.0f;
	Range<TVector4> startColour = TVector4(1.0f, 1.0f, 1.0f, 1.0f);
	Range<TVector4> endColour = TVector4(1.0f, 1.0f, 1.0f, 1.0f);
};

std::vector<Settings> g_aSettings;

TPCString GetPooled(const char* text)
{
	return Toshi::TSystem::GetCStringPool()->Get(text);
}

const PPropertyValue* Find(const PProperties& properties, const char* name)
{
	return properties.GetProperty(GetPooled(name));
}

// The colours of fire, which smoke and sparks have too.
void SetFireColours(Settings& settings)
{
	settings.startColour = TVector4(0.847058833f, 0.274509817f, 0.0274509806f, 0.1f);
	settings.endColour = TVector4(0.97647059f, 0.737254918f, 0.243137255f, 0.3f);
}

// The type's own values, which the file changes.
void SetDefaults(Settings& settings, ABuildingParticles::Type type)
{
	settings.type = type;
	switch (type)
	{
	case ABuildingParticles::TYPE_SMOKE:
		settings.radius = 2.0f;
		settings.endSize = 0.0f;
		settings.lifeLostRandom = 0.3f;
		SetFireColours(settings);
		break;
	case ABuildingParticles::TYPE_FIRE:
		settings.material = AParticleSystem::MATERIAL_FIRE;
		settings.radius = 1.0f;
		settings.endSize = 0.0f;
		settings.lifeLost = 1.2f;
		SetFireColours(settings);
		break;
	case ABuildingParticles::TYPE_SPARKS:
		settings.material = AParticleSystem::MATERIAL_FIRE;
		settings.radius = 0.38f;
		settings.endSize = 0.0f;
		settings.lifeLost = 1.025f;
		settings.lifeLostRandom = 0.1f;
		settings.directionRandom = 3.7f;
		settings.force = 11.43f;
		SetFireColours(settings);
		break;
	case ABuildingParticles::TYPE_BEACON:
		settings.material = AParticleSystem::MATERIAL_WAVE;
		break;
	case ABuildingParticles::TYPE_SPLASH:
		break;
	}
}

// The type in "Type" or, without that, in "particletype". False if there is none that is known.
bool ReadType(const PProperties& properties, ABuildingParticles::Type& type)
{
	static constexpr struct
	{
		const char* name;
		ABuildingParticles::Type type;
	} TYPES[] = {{"smoke", ABuildingParticles::TYPE_SMOKE},   {"fire", ABuildingParticles::TYPE_FIRE},
	             {"sparks", ABuildingParticles::TYPE_SPARKS}, {"spark", ABuildingParticles::TYPE_SPARKS},
	             {"splash", ABuildingParticles::TYPE_SPLASH}, {"becon", ABuildingParticles::TYPE_BEACON}};
	const PPropertyValue* value = Find(properties, "Type");
	if (value == nullptr)
		value = Find(properties, "particletype");
	if (value == nullptr)
		return false;
	const TPCString name = value->GetTPCString();
	for (const auto& candidate : TYPES)
	{
		if (name.GetCString().CompareNoCase(candidate.name, -1) == 0)
		{
			type = candidate.type;
			return true;
		}
	}
	return false;
}

void ReadMaterial(const PProperties& properties, Settings& settings)
{
	const PPropertyValue* value = Find(properties, "tex");
	if (value == nullptr)
		return;
	const AParticleSystem::MATERIAL material = AParticleSystem::FindMaterial(value->GetTPCString().GetCString());
	if (material != AParticleSystem::MATERIAL_NONE)
		settings.material = material;
}

void ReadColour(const PProperties& properties, const char* const (&names)[4], TVector4& colour)
{
	float* const parts[] = {&colour.x, &colour.y, &colour.z, &colour.w};
	for (int i = 0; i < 4; ++i)
		if (const PPropertyValue* value = Find(properties, names[i]))
			*parts[i] = value->GetFloat() / 255.0f;
}

// The values at the start or at the end.
template <class Select> void ReadValues(const PProperties& properties, Settings& settings, Select select)
{
	if (const PPropertyValue* value = Find(properties, "numparticles"))
		select(settings.count) = value->GetInteger();
	const auto read = [&](const char* name, Range<float>& range)
	{
		if (const PPropertyValue* value = Find(properties, name))
			select(range) = value->GetFloat();
	};
	read("lifelostpersec", settings.lifeLost);
	ReadColour(properties, {"startr", "startg", "startb", "starta"}, select(settings.startColour));
	ReadColour(properties, {"endr", "endg", "endb", "enda"}, select(settings.endColour));
	read("startsize", settings.startSize);
	read("endsize", settings.endSize);
	read("ejectradius", settings.radius);
	read("ejectforce", settings.force);
	read("ejectforcerand", settings.forceRandom);
	read("ejectdirrand", settings.directionRandom);
	read("weight", settings.weight);
	read("lifelostpersecrand", settings.lifeLostRandom);
	read("sparkhead", settings.sparkHead);
	read("sparktail", settings.sparkTail);
	read("sparkwidth", settings.sparkWidth);
	ReadMaterial(properties, settings);
}

const PProperties* FindSection(const PProperties& properties, const char* name)
{
	const PPropertyValue* value = Find(properties, name);
	return value != nullptr ? value->GetProperties() : nullptr;
}

Settings ReadEffect(const PProperties& effect)
{
	Settings settings;
	if (const PPropertyValue* name = Find(effect, "Name"))
		settings.name = name->GetTPCString().GetCString().GetString(0);
	// Quirk `building-particle-defaults`: the type's defaults are only used if the start has a type too. The original
	// needs both sections.
	ABuildingParticles::Type type;
	if (const PProperties* start = FindSection(effect, "Start"))
	{
		if (ReadType(*start, type))
			SetDefaults(settings, type);
		ReadValues(*start, settings, [](auto& range) -> auto& { return range.start; });
	}
	if (const PProperties* end = FindSection(effect, "End"))
		ReadValues(*end, settings, [](auto& range) -> auto& { return range.end; });

	const PPropertyValue* isRemoved = Find(effect, "RemoveWhenFinished");
	settings.isRemovedWhenFinished = isRemoved != nullptr && isRemoved->GetInteger() != 0;
	if (ReadType(effect, type))
	{
		settings.type = type;
		if (type == ABuildingParticles::TYPE_BEACON)
			settings.material = AParticleSystem::MATERIAL_WAVE;
	}
	ReadMaterial(effect, settings);
	return settings;
}

} // namespace

void ABuildingParticles::LoadSettings()
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load("Data/Particle/buildpar.txt", properties))
		return;
	const PProperties* particles = FindSection(properties, "Particles");
	if (particles == nullptr)
		return;
	const PPropertyValue* count = Find(*particles, "NumEffects");
	// Without a number the original keeps the old one.
	const int numEffects = count != nullptr ? count->GetInteger() : static_cast<int>(g_aSettings.size());
	g_aSettings.clear();
	for (int i = 0; i < numEffects; ++i)
	{
		const PPropertyValue* effect = particles->GetProperty(GetPooled("Effect"), i);
		g_aSettings.push_back(effect != nullptr ? ReadEffect(*effect->GetProperties()) : Settings());
	}
}

ABuildingParticles::ABuildingParticles(ALocator& locator)
{
	locator.GetTranslate(m_vPosition);
	locator.GetForward(m_vDirection);
}

ABuildingParticles::~ABuildingParticles()
{
	Stop();
}

void ABuildingParticles::SetStartHealth(int health)
{
	m_iStartHealth = health;
}

void ABuildingParticles::SetEndHealth(int health)
{
	m_iEndHealth = health;
}

void ABuildingParticles::SetSettings(const TCString& name)
{
	for (int i = 0; i < static_cast<int>(g_aSettings.size()); ++i)
	{
		if (name.CompareNoCase(g_aSettings[i].name.c_str(), -1) == 0)
		{
			m_iSettings = i;
			return;
		}
	}
}

void ABuildingParticles::SetLinkedToAestheticEffect()
{
	m_uiFlags |= FLAG_LINKED_TO_AESTHETIC_EFFECT;
}

void ABuildingParticles::Create(int health)
{
	m_iShownHealth = health;
	m_iHealth = health;
	if (m_iSettings < 0)
		return;
	if (g_aSettings[m_iSettings].isRemovedWhenFinished)
		m_uiFlags |= FLAG_STOPS_BELOW_END;
	else
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_STOPS_BELOW_END);
	// Quirk `building-particle-start`: at full strength, until the health changes.
	if ((m_uiFlags & FLAG_LINKED_TO_AESTHETIC_EFFECT) == 0 && health <= m_iStartHealth && Start())
		Apply(1.0f);
}

ABuildingParticles::Type ABuildingParticles::GetType() const
{
	return g_aSettings[m_iSettings].type;
}

const char* ABuildingParticles::GetSettingsName() const
{
	return g_aSettings[m_iSettings].name.c_str();
}

bool ABuildingParticles::IsWaitingForAestheticEffect() const
{
	return (m_uiFlags & FLAG_LINKED_TO_AESTHETIC_EFFECT) != 0 && (m_uiFlags & FLAG_AESTHETIC_EFFECT_ACTIVE) == 0;
}

float ABuildingParticles::GetStrength(int health) const
{
	if (m_iStartHealth == m_iEndHealth) // the original divides by 0
		return 1.0f;
	return 1.0f - static_cast<float>(health - m_iEndHealth) / static_cast<float>(m_iStartHealth - m_iEndHealth);
}

void ABuildingParticles::ApplyHealth(int health)
{
	if (health > m_iStartHealth)
	{
		Stop();
	}
	else if (health > m_iEndHealth)
	{
		if (Start())
			Apply(GetStrength(health));
	}
	else if ((m_uiFlags & FLAG_STOPS_BELOW_END) != 0)
	{
		Stop();
	}
	else if (m_pParticles != nullptr)
	{
		Apply(1.0f);
	}
}

void ABuildingParticles::Update(float time)
{
	if (m_iSettings < 0 || (m_uiFlags & FLAG_LINKED_TO_AESTHETIC_EFFECT) != 0 || m_iHealth == m_iShownHealth)
		return;
	const int step = static_cast<int>(time * HEALTH_SPEED);
	if (m_iShownHealth < m_iHealth)
		m_iShownHealth = std::min(m_iShownHealth + step, m_iHealth);
	else
		m_iShownHealth = std::max(m_iShownHealth - step, m_iHealth);
	ApplyHealth(m_iShownHealth);
}

void ABuildingParticles::SetHealth(int health)
{
	if (m_iSettings < 0)
		return;
	m_iHealth = health;
	if (IsWaitingForAestheticEffect())
		Stop();
	else
		ApplyHealth(health);
}

void ABuildingParticles::SetAestheticEffectActive(bool isActive)
{
	if ((m_uiFlags & FLAG_LINKED_TO_AESTHETIC_EFFECT) == 0 ||
	    isActive == ((m_uiFlags & FLAG_AESTHETIC_EFFECT_ACTIVE) != 0))
		return;
	if (isActive)
		m_uiFlags |= FLAG_AESTHETIC_EFFECT_ACTIVE;
	else
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_AESTHETIC_EFFECT_ACTIVE);
	SetRender(isActive);
}

void ABuildingParticles::SetRender(bool isRendered)
{
	if (!isRendered)
	{
		Stop();
		return;
	}
	if (m_pParticles != nullptr || IsWaitingForAestheticEffect() || m_iShownHealth > m_iStartHealth)
		return;
	// Quirk `building-particle-end`: below the end it gets even stronger than there.
	if (Start())
		Apply(GetStrength(m_iShownHealth));
}

// False if it can't play. Nothing happens if it plays already.
bool ABuildingParticles::Start()
{
	if (m_iSettings < 0)
		return false;
	if (m_pParticles != nullptr)
		return true;
	AParticleSystem& system = *jpog::GetParticleSystem();
	const Settings& settings = g_aSettings[m_iSettings];
	switch (settings.type)
	{
	case TYPE_SMOKE:
		m_pParticles = system.CreateSmokeParticles(m_vPosition);
		break;
	case TYPE_FIRE:
		m_pParticles = system.CreateFireParticles(m_vPosition);
		break;
	case TYPE_SPARKS:
		if (ASparkParticles* sparks = system.CreateSparkParticles(m_vPosition, m_vDirection, 0.38f, 1.88f, 11.4f, 1.0f))
		{
			sparks->SetLooping(true);
			sparks->SetChangingColour(true);
			m_pParticles = sparks;
		}
		break;
	case TYPE_SPLASH:
		if (ASplashParticles* splash =
		        system.CreateSplashParticles(m_vPosition, TVector3::VEC_NEGY, 0.5f, 1.5f, 1.5f, 1.0f, 5.0f, 0.0f))
		{
			splash->SetLooping(true);
			splash->SetConstant(true);
			splash->SetChangingColour(true);
			m_pParticles = splash;
		}
		break;
	case TYPE_BEACON:
		m_pParticles = system.CreateAvoidanceBeconParticles(m_vPosition);
		break;
	}
	if (m_pParticles == nullptr)
		return false;
	m_pParticles->SetMaterial(settings.material);
	return true;
}

void ABuildingParticles::Stop()
{
	if (m_pParticles == nullptr)
		return;
	jpog::GetParticleSystem()->StopParticles(m_pParticles);
	m_pParticles = nullptr;
}

void ABuildingParticles::Apply(float strength)
{
	const Settings& settings = g_aSettings[m_iSettings];
	m_pParticles->SetSize(settings.startSize.At(strength), settings.endSize.At(strength));
	const float radius = settings.radius.At(strength);
	switch (settings.type)
	{
	case TYPE_SMOKE:
		static_cast<ASmokeParticles*>(m_pParticles)->SetRadius(radius);
		break;
	case TYPE_FIRE:
	{
		auto* fire = static_cast<AFireParticles*>(m_pParticles);
		fire->SetRadius(radius);
		fire->SetSpeedFromSize();
		break;
	}
	case TYPE_SPARKS:
		static_cast<ASparkParticles*>(m_pParticles)
		    ->SetShape(settings.sparkHead.At(strength), -settings.sparkTail.At(strength),
		               settings.sparkWidth.At(strength));
		[[fallthrough]];
	case TYPE_SPLASH:
	{
		auto* splash = static_cast<ASplashParticles*>(m_pParticles);
		splash->SetLifeLostPerSecond(settings.lifeLost.At(strength));
		splash->SetLifeLostRandom(settings.lifeLostRandom.At(strength));
		splash->SetDirectionRandom(settings.directionRandom.At(strength));
		splash->SetForce(settings.force.At(strength));
		splash->SetForceRandom(settings.forceRandom.At(strength));
		splash->SetWeight(settings.weight.At(strength));
		splash->SetRadius(radius);
		splash->SetStartColour(MixColours(settings.startColour, strength));
		splash->SetEndColour(MixColours(settings.endColour, strength));
		splash->SetOnTheWay(true);
		break;
	}
	case TYPE_BEACON:
		break;
	}
	m_pParticles->SetNumParticles(static_cast<int>(settings.count.At(strength)));
}
