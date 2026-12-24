#include "game/AFeatureInfo.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;

JPOG_DEFINE_CLASS(AFeatureInfo, TObject)

namespace
{

using Features = Toshi::TMap<TPCString, unsigned int, TPCString::Comparator>;

unsigned int GetFlags(const Features& features, const TPCString& name)
{
	const int index = features.FindFirst(name);
	return index == -1 ? 0 : features[index].second;
}

// Returns the new flags.
unsigned int SetFlag(Features& features, const TPCString& name, unsigned int flag, bool isSet)
{
	const int index = features.FindFirst(name);
	if (index == -1)
	{
		if (isSet)
			features.Insert(name, flag);
		return isSet ? flag : 0;
	}
	unsigned int& flags = features[index].second;
	flags = isSet ? flags | flag : flags & ~flag;
	return flags;
}

} // namespace

AFeatureInfo::AFeatureInfo() : m_oChangeEmitter(this), m_oFeatures(10)
{
}

AFeatureInfo::~AFeatureInfo() = default;

void AFeatureInfo::SetFeatureAllowed(const TPCString& name, bool isAllowed)
{
	FeatureChangeEvent event = {SetFlag(m_oFeatures, name, FEATURE_NOT_ALLOWED, !isAllowed), name};
	m_oChangeEmitter.Throw(&event);
}

void AFeatureInfo::SetFeatureAvailable(const TPCString& name, bool isAvailable)
{
	FeatureChangeEvent event = {SetFlag(m_oFeatures, name, FEATURE_NOT_AVAILABLE, !isAvailable), name};
	m_oChangeEmitter.Throw(&event);
}

bool AFeatureInfo::IsFeatureAllowed(const TPCString& name)
{
	return (GetFlags(m_oFeatures, name) & FEATURE_NOT_ALLOWED) == 0;
}

bool AFeatureInfo::IsFeatureAvailable(const TPCString& name)
{
	return GetFlags(m_oFeatures, name) == 0;
}

void AFeatureInfo::ClearAll()
{
	for (int i = 0; i < m_oFeatures.Count(); ++i)
	{
		FeatureChangeEvent event = {0, m_oFeatures[i].first};
		m_oChangeEmitter.Throw(&event);
	}
	m_oFeatures.Clear();
}
