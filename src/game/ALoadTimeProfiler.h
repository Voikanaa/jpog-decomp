#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/strings/TCString.h"

namespace Toshi
{
class THPTimer;
struct TDateTime;
} // namespace Toshi

namespace jpog
{
struct LoadTimeProfile;
} // namespace jpog

// Writes how long parts of the loading take to a file (SimJP.exe). They can be inside each other.
class ALoadTimeProfiler
{
public:
	virtual ~ALoadTimeProfiler();
	ALoadTimeProfiler(const ALoadTimeProfiler&) = delete;
	ALoadTimeProfiler& operator=(const ALoadTimeProfiler&) = delete;

	static ALoadTimeProfiler* TSTDCALL Instance();

	void ProfileBegin(const Toshi::TCString& file, const Toshi::TCString& name);
	void ProfileEnd();
	void SetLogFile(const Toshi::TCString& file); // empties it the first time
	void FormatFileName(const Toshi::TDateTime& time, const Toshi::TCString& name, Toshi::TCString& result);
	void DumpToConsole(); // prints nothing in the released game
	void DumpToLogFile();

protected:
	ALoadTimeProfiler();

private:
	enum Output : int // our names
	{
		OUTPUT_FILE,
		OUTPUT_CONSOLE
	};

	static constexpr int MAX_DEPTH = 32;

	float _getTime();

	static ALoadTimeProfiler* m_pInstance;

	Toshi::THPTimer* m_pTimer;
	jpog::LoadTimeProfile* m_pCurrent = nullptr;
	int m_iDepth = 0; // of the current one
	jpog::LoadTimeProfile* m_aParents[MAX_DEPTH];
	Toshi::TArray<Toshi::TCString> m_oFiles;
	Output m_eOutput = OUTPUT_FILE;
};
JPOG_ASSERT_SIZE(ALoadTimeProfiler, 0xA4);
