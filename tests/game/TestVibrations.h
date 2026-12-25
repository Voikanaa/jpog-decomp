#pragma once

#include "game/AVibrationManager.h"

#include <vector>

namespace jpog::test
{

// Shows what shakes. It is ready without OnCreate, which needs a kernel and options, unless that will be called.
class TestVibrationManager : public AVibrationManager
{
public:
	explicit TestVibrationManager(bool isReady = true)
	{
		if (!isReady)
			return;
		m_aVibrations = std::make_unique<Vibration[]>(MAX_VIBRATIONS);
		for (int i = 0; i < MAX_VIBRATIONS; ++i)
			m_oFree.InsertTail(&m_aVibrations[i]);
	}

	~TestVibrationManager() override // the lists would delete what is left in them
	{
		m_oFree.TakeAll(m_oActive);
		while (!m_oFree.IsEmpty())
			m_oFree.Remove(m_oFree.Begin());
	}
	TestVibrationManager(const TestVibrationManager&) = delete;
	TestVibrationManager& operator=(const TestVibrationManager&) = delete;

	std::vector<float> GetInnerRadii() const
	{
		std::vector<float> radii;
		for (const Vibration* vibration = m_oActive.Begin(); vibration != m_oActive.End();
		     vibration = vibration->Next())
			radii.push_back(vibration->m_fInnerRadius);
		return radii;
	}
	const Toshi::TVector4& GetFeelerPosition() const { return m_oFeelerPosition; }
};

} // namespace jpog::test
