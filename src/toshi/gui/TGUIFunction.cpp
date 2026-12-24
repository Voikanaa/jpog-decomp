#include "toshi/gui/TGUIFunction.h"

#include "ppropertyparser/PProperties.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using Toshi::TCStringPool;
using Toshi::TGUIFunction;
using Toshi::TSystem;

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TGUIFunction, TObject)
JPOG_DEFINE_CLASS(TGUIConstantFunction, TGUIFunction)
JPOG_DEFINE_CLASS(TGUISineFunction, TGUIFunction)
JPOG_DEFINE_CLASS(TGUISawtoothFunction, TGUIFunction)

} // namespace Toshi

namespace
{

float GetFloat(const PProperties& properties, const char* name, float otherwise)
{
	const PPropertyValue* value =
	    properties.GetOptionalProperty(TSystem::GetCStringPool()->Get(name), PPropertyValue::TYPE_FLOAT);
	return value != nullptr ? value->GetFloat() : otherwise;
}

} // namespace

TGUIFunction::TGUIFunction()
{
}

TGUIFunction::TGUIFunction(float frequency, float phase, float scale, float offset)
    : m_fFrequency(frequency), m_fPhase(phase), m_fScale(scale), m_fOffset(offset)
{
}

TGUIFunction::TGUIFunction(const TGUIFunction& other) = default;

TGUIFunction::~TGUIFunction()
{
}

bool TGUIFunction::Deserialise(const PProperties* properties)
{
	m_fFrequency = GetFloat(*properties, "frequency", 1.0f);
	m_fPhase = GetFloat(*properties, "phase", 0.0f);
	m_fScale = GetFloat(*properties, "scale", 1.0f);
	m_fOffset = GetFloat(*properties, "offset", 0.0f);
	return true;
}

bool TGUIFunction::Serialise(PProperties* properties)
{
	TCStringPool& pool = *TSystem::GetCStringPool();
	properties->PutProperty(pool.Get("frequency"), PPropertyValue(m_fFrequency));
	properties->PutProperty(pool.Get("phase"), PPropertyValue(m_fPhase));
	properties->PutProperty(pool.Get("scale"), PPropertyValue(m_fScale));
	properties->PutProperty(pool.Get("offset"), PPropertyValue(m_fOffset));
	return true;
}

float TGUIFunction::Compute(float time) const
{
	return ComputeNormalised(time * m_fFrequency + m_fPhase) * m_fScale + m_fOffset;
}

Toshi::TGUIConstantFunction::TGUIConstantFunction()
{
}

Toshi::TGUIConstantFunction::TGUIConstantFunction(float frequency, float phase, float scale, float offset)
    : TGUIFunction(frequency, phase, scale, offset)
{
}

Toshi::TGUIConstantFunction::TGUIConstantFunction(const TGUIConstantFunction& other) = default;

Toshi::TGUIConstantFunction::~TGUIConstantFunction()
{
}

Toshi::TGUIConstantFunction* Toshi::TGUIConstantFunction::Clone() const
{
	return new TGUIConstantFunction(*this);
}

float Toshi::TGUIConstantFunction::ComputeNormalised(float) const
{
	return 0.0f;
}

Toshi::TGUISineFunction::TGUISineFunction()
{
}

Toshi::TGUISineFunction::TGUISineFunction(float frequency, float phase, float scale, float offset)
    : TGUIFunction(frequency, phase, scale, offset)
{
}

Toshi::TGUISineFunction::TGUISineFunction(const TGUISineFunction& other) = default;

Toshi::TGUISineFunction::~TGUISineFunction()
{
}

Toshi::TGUISineFunction* Toshi::TGUISineFunction::Clone() const
{
	return new TGUISineFunction(*this);
}

float Toshi::TGUISineFunction::ComputeNormalised(float time) const
{
	return TMath::Sin(time * TMath::PI);
}

Toshi::TGUISawtoothFunction::TGUISawtoothFunction()
{
}

Toshi::TGUISawtoothFunction::TGUISawtoothFunction(float frequency, float phase, float scale, float offset)
    : TGUIFunction(frequency, phase, scale, offset)
{
}

Toshi::TGUISawtoothFunction::TGUISawtoothFunction(const TGUISawtoothFunction& other) = default;

Toshi::TGUISawtoothFunction::~TGUISawtoothFunction()
{
}

Toshi::TGUISawtoothFunction* Toshi::TGUISawtoothFunction::Clone() const
{
	return new TGUISawtoothFunction(*this);
}

float Toshi::TGUISawtoothFunction::ComputeNormalised(float time) const
{
	const auto part = static_cast<float>(std::fmod(static_cast<double>(time), 1.0));
	return part - 1.0f + part;
}
