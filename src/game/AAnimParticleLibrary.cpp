#include "game/AAnimParticleLibrary.h"

#include "game/AVisibleUnit.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCStringPool.h"

using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TVector3;
using Toshi::TVector4;

namespace
{

constexpr float SECONDS_PER_FRAME = 1.0f / 30.0f;

const PPropertyValue* Find(const PProperties& properties, const char* name)
{
	return properties.GetProperty(Toshi::TSystem::GetCStringPool()->Get(name));
}

// These leave the value alone if it is missing.
void ReadFloat(float& value, const PProperties& properties, const char* name)
{
	if (const PPropertyValue* property = Find(properties, name))
		value = property->GetFloat();
}

void ReadColour(float& value, const PProperties& properties, const char* name)
{
	if (const PPropertyValue* property = Find(properties, name))
		value = property->GetFloat() / 255.0f;
}

bool IsText(const PPropertyValue* property, const char* text)
{
	return property && property->GetTPCString().GetCString().CompareNoCase(text, -1) == 0;
}

unsigned int ReadFlag(const PProperties& properties, const char* name, unsigned int flag)
{
	const PPropertyValue* property = Find(properties, name);
	return property && property->GetInteger() == 1 ? flag : 0;
}

AAnimParticleLibrary::EmitSpeed ReadEmitSpeed(const PProperties& properties)
{
	const PPropertyValue* property = Find(properties, "emitoverframesspeed");
	const char* const names[] = {"linear", "sq", "inv_sq", "cube", "inv_cube"};
	int speed = AAnimParticleLibrary::EMIT_LINEAR;
	for (const char* name : names)
	{
		if (IsText(property, name))
			return static_cast<AAnimParticleLibrary::EmitSpeed>(speed);
		++speed;
	}
	return AAnimParticleLibrary::EMIT_AT_ONCE;
}

} // namespace

AAnimParticleLibrary::AAnimParticleSetting::AAnimParticleSetting()
    : m_vStartColour(1.0f, 1.0f, 1.0f, 1.0f), m_vEndColour(1.0f, 1.0f, 1.0f, 1.0f), m_vDirection(TVector3::VEC_POSX),
      m_vOffset(TVector3::VEC_ZERO)
{
	m_oCallback.m_pMethod = &AVisibleUnit::BloodCallback;
}

void AAnimParticleLibrary::AAnimParticleSetting::Read(const PProperties& properties)
{
	const PPropertyValue* type = Find(properties, "particletype");
	if (IsText(type, "sparks"))
	{
		m_oCallback.m_pMethod = &AVisibleUnit::SparkCallback;
		ReadFloat(m_fSparkHead, properties, "sparkhead");
		ReadFloat(m_fSparkTail, properties, "sparktail");
		ReadFloat(m_fSparkWidth, properties, "sparkwidth");
	}
	else if (IsText(type, "splash"))
		m_oCallback.m_pMethod = &AVisibleUnit::SplashCallback;

	const PPropertyValue* frames = Find(properties, "emitoverframes");
	if (frames && frames->GetInteger() > 0)
	{
		m_fEmitTime = static_cast<float>(frames->GetInteger()) * SECONDS_PER_FRAME;
		m_eEmitSpeed = ReadEmitSpeed(properties);
	}
	// Quirk `splash-loop`: the original compares the particle type, not the value of "splashloop": the splashes of the
	// game never loop.
	if (Find(properties, "splashloop"))
	{
		m_bConstant = IsText(type, "constant");
		m_bLoop = m_bConstant || IsText(type, "loop");
	}

	if (const PPropertyValue* count = Find(properties, "numparticles"))
		m_iNumParticles = count->GetInteger();
	ReadFloat(m_fStartSize, properties, "startsize");
	ReadFloat(m_fEndSize, properties, "endsize");
	ReadColour(m_vStartColour.x, properties, "startr");
	ReadColour(m_vStartColour.y, properties, "startg");
	ReadColour(m_vStartColour.z, properties, "startb");
	ReadColour(m_vStartColour.w, properties, "starta");
	ReadColour(m_vEndColour.x, properties, "endr");
	ReadColour(m_vEndColour.y, properties, "endg");
	ReadColour(m_vEndColour.z, properties, "endb");
	ReadColour(m_vEndColour.w, properties, "enda");
	ReadFloat(m_fStartSizeRandom, properties, "startsizerand");
	ReadFloat(m_fEndSizeRandom, properties, "endsizerand");
	ReadFloat(m_fEjectRadius, properties, "ejectradius");
	ReadFloat(m_fEjectForce, properties, "ejectforce");
	ReadFloat(m_fWeight, properties, "weight");
	ReadFloat(m_fLifeLostPerSecond, properties, "lifelostpersec");
	ReadFloat(m_fLifeLostRandom, properties, "lifelostpersecrand");
	ReadFloat(m_fDirectionRandom, properties, "ejectdirrand");
	ReadFloat(m_fForceRandom, properties, "ejectforcerand");
	ReadFloat(m_fWeightRandom, properties, "weightrand");

	ReadFloat(m_vOffset.x, properties, "locatoroffsetx");
	ReadFloat(m_vOffset.y, properties, "locatoroffsety");
	ReadFloat(m_vOffset.z, properties, "locatoroffsetz");
	if (IsText(Find(properties, "locatoroffsettype"), "world"))
		m_uiFlags |= SETTING_OFFSET_IN_WORLD;
	if (IsText(Find(properties, "locatordirtype"), "world"))
		m_uiFlags |= SETTING_DIRECTION_IN_WORLD;
	m_uiFlags |= ReadFlag(properties, "usesplashinwater", SETTING_SPLASH_IN_WATER);
	m_uiFlags |= ReadFlag(properties, "useonlyindry", SETTING_ONLY_IN_DRY);
	m_uiFlags |= ReadFlag(properties, "useonlyinwet", SETTING_ONLY_IN_WET);
	m_uiFlags |= ReadFlag(properties, "useonlyabovewater", SETTING_ONLY_ABOVE_WATER);

	const PPropertyValue* x = Find(properties, "locatordirx");
	const PPropertyValue* y = Find(properties, "locatordiry");
	const PPropertyValue* z = Find(properties, "locatordirz");
	if (x && y && z)
		m_vDirection = TVector3(x->GetFloat(), y->GetFloat(), z->GetFloat());
}

void AAnimParticleLibrary::AAnimParticleSetting::FillParams(AParams& data) const
{
	data.SetNumParams(NUM_EFFECT_PARAMS);
	data.SetParam(EFFECT_START_SIZE, AParam(m_fStartSize));
	data.SetParam(EFFECT_END_SIZE, AParam(m_fEndSize));
	data.SetParam(EFFECT_AMOUNT, AParam(static_cast<float>(m_iNumParticles) / 100.0f));
	data.SetParam(EFFECT_LIFE_LOST, AParam(m_fLifeLostPerSecond));
	data.SetParam(EFFECT_START_COLOUR, AParam(m_vStartColour));
	data.SetParam(EFFECT_END_COLOUR, AParam(m_vEndColour));
	data.SetParam(EFFECT_WEIGHT, AParam(m_fWeight));
	data.SetParam(EFFECT_FORCE, AParam(m_fEjectForce));
	data.SetParam(EFFECT_RADIUS, AParam(m_fEjectRadius));
	data.SetParam(EFFECT_SPARK_HEAD, AParam(m_fSparkHead));
	data.SetParam(EFFECT_SPARK_TAIL, AParam(m_fSparkTail));
	data.SetParam(EFFECT_SPARK_WIDTH, AParam(m_fSparkWidth));
	data.SetParam(EFFECT_EMIT_TIME, AParam(m_fEmitTime));
	data.SetParam(EFFECT_EMIT_SPEED, AParam(static_cast<int>(m_eEmitSpeed)));
	data.SetParam(EFFECT_OFFSET, AParam(m_vOffset));
	data.SetParam(EFFECT_DIRECTION, AParam(m_vDirection));
	data.SetParam(EFFECT_FLAGS, AParam(static_cast<int>(m_uiFlags)));
	data.SetParam(EFFECT_START_SIZE_RANDOM, AParam(m_fStartSizeRandom));
	data.SetParam(EFFECT_END_SIZE_RANDOM, AParam(m_fEndSizeRandom));
	data.SetParam(EFFECT_LIFE_LOST_RANDOM, AParam(m_fLifeLostRandom));
	data.SetParam(EFFECT_DIRECTION_RANDOM, AParam(m_fDirectionRandom));
	data.SetParam(EFFECT_FORCE_RANDOM, AParam(m_fForceRandom));
	data.SetParam(EFFECT_WEIGHT_RANDOM, AParam(m_fWeightRandom));
}

AAnimParticleLibrary::AAnimParticleLibrary() = default;

AAnimParticleLibrary::~AAnimParticleLibrary() = default; // deletes the settings

bool AAnimParticleLibrary::Create(const TCString& fileName)
{
	PPropertyReader reader;
	if (!reader.Open(fileName))
		return false;
	while (reader.GetLexer()->PeekNextToken(0).GetType() != Toshi::TFileLexer::TOKEN_EOF)
	{
		TPCString name;
		PProperties properties;
		if (!reader.LoadBlockHeader(name) || !reader.LoadPropertyBlock(properties))
			break;
		auto* setting = new AAnimParticleSetting();
		setting->m_sName = name.GetCString();
		setting->Read(properties);
		m_oSettings.InsertHead(setting);
	}
	return true;
}

AAnimParticleLibrary::AAnimParticleSetting* AAnimParticleLibrary::GetSetting(const TCString& name)
{
	for (AAnimParticleSetting* setting = m_oSettings.Begin(); setting != m_oSettings.End(); setting = setting->Next())
		if (setting->m_sName.CompareNoCase(name, -1) == 0)
			return setting;
	return nullptr;
}
