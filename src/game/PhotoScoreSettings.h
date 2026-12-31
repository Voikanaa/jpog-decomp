#pragma once

#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCStringPool.h"

// The settings in Data/PhtScore.ini, which has a block for each kind of APhotoAnalyserComponent (our helper).
namespace jpog
{

class PhotoScoreSettings
{
public:
	explicit PhotoScoreSettings(const char* component)
	{
		if (!m_oReader.Load("Data/PhtScore.ini", m_oFile))
			return;
		if (const PPropertyValue* block = m_oFile.GetProperty(GetPooled(component)))
			m_pSettings = block->GetProperties();
		m_oReader.Close();
	}

	// Leaves the value alone if it isn't in the file.
	void Read(const char* name, float& value) const
	{
		const PPropertyValue* setting = m_pSettings ? m_pSettings->GetProperty(GetPooled(name)) : nullptr;
		if (setting)
			value = setting->GetFloat();
	}

private:
	static Toshi::TPCString GetPooled(const char* text) { return Toshi::TSystem::GetCStringPool()->Get(text); }

	PPropertyReader m_oReader;
	PProperties m_oFile;
	const PProperties* m_pSettings = nullptr;
};

} // namespace jpog
