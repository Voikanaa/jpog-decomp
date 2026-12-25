#pragma once

namespace jpog
{

// Takes the toolbar's features away while something fills the screen, and gives them back (no exported names).
class FeatureLock
{
public:
	void Lock();
	void Unlock();

private:
	static constexpr int FEATURE_COUNT = 7;

	bool m_abWereAllowed[FEATURE_COUNT] = {true, true, true, true, true, true, true};
};

} // namespace jpog
