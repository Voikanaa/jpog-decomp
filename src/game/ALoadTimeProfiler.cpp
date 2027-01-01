#include "game/ALoadTimeProfiler.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/kernel/time/THPTimer.h"

using Toshi::TCString;
using Toshi::TFile;
using Toshi::TMemory;
using Toshi::TSystem;

struct jpog::LoadTimeProfile
{
	TCString file;
	TCString name;
	float begin;
	float end;
	float duration;
};

ALoadTimeProfiler* ALoadTimeProfiler::m_pInstance;

namespace
{

// TFile::Create
constexpr unsigned int OPEN_WRITE = 2;
constexpr unsigned int OPEN_NEW = 8;

void PrintMemory(const char* label)
{
	TMemory::HALMemInfo info;
	TMemory::GetHALMemInfo(info);
	TMemory::DebugPrintHALMemInfo(label);
}

} // namespace

ALoadTimeProfiler::ALoadTimeProfiler() : m_pTimer(new Toshi::THPTimer()), m_aParents(), m_oFiles(10, 0)
{
}

ALoadTimeProfiler::~ALoadTimeProfiler()
{
	delete m_pTimer;
}

// Never deleted, as in the original.
ALoadTimeProfiler* TSTDCALL ALoadTimeProfiler::Instance()
{
	if (!m_pInstance)
		m_pInstance = new ALoadTimeProfiler();
	return m_pInstance;
}

void ALoadTimeProfiler::ProfileBegin(const TCString& file, const TCString& name)
{
	TCString label;
	label.Format("ALoadTimeProfiler::ProfileBegin: '%s' : '%s'", file.GetString(0), name.GetString(0));
	PrintMemory(label.GetString(0));
	if (m_pCurrent)
		m_aParents[m_iDepth++] = m_pCurrent;
	m_pCurrent = new jpog::LoadTimeProfile{file, name, 0.0f, 0.0f, 0.0f};
	m_pCurrent->begin = _getTime();
	if (m_eOutput == OUTPUT_FILE)
		SetLogFile(file);
}

void ALoadTimeProfiler::ProfileEnd()
{
	if (!m_pCurrent)
		return;
	m_pCurrent->end = _getTime();
	m_pCurrent->duration = m_pCurrent->end - m_pCurrent->begin;
	if (m_eOutput == OUTPUT_CONSOLE)
		DumpToConsole();
	else
		DumpToLogFile();
	delete m_pCurrent;
	m_pCurrent = m_iDepth > 0 ? m_aParents[--m_iDepth] : nullptr;
	PrintMemory("ALoadTimeProfiler::ProfileEnd");
}

void ALoadTimeProfiler::SetLogFile(const TCString& file)
{
	for (int i = 0; i < m_oFiles.GetNumElements(); ++i)
	{
		if (m_oFiles[i] == file)
			return;
	}
	if (TFile* log = TFile::Create(file, OPEN_NEW))
	{
		log->CPrintf("Test String.\n\n");
		TFile::Destroy(log);
		m_oFiles.Push(file);
	}
}

// Quirk `profiler-file-name`: the numbers have no leading zeros and January is 0, so different times can give the same
// name.
void ALoadTimeProfiler::FormatFileName(const Toshi::TDateTime& time, const TCString& name, TCString& result)
{
	result.Format("%d%d%d_%d%d_%s", time.m_ucDay, time.m_ucMonth, time.m_usYear, time.m_ucHour, time.m_ucMinute,
	              name.GetString(0));
}

void ALoadTimeProfiler::DumpToConsole()
{
}

void ALoadTimeProfiler::DumpToLogFile()
{
	if (m_pCurrent->file.IsEmpty())
		return;
	TFile* log = TFile::Create(m_pCurrent->file, OPEN_WRITE);
	if (!log)
		return;
	log->Seek(0, TFile::TSEEK_END);
	static bool s_bIsFirst = true;
	if (s_bIsFirst)
	{
		log->CPrintf("LoadTime\tProfile Name\n");
		log->CPrintf("------------------------------------\n\n");
		s_bIsFirst = false;
	}
	TCString name = m_pCurrent->name;
	for (int i = 0; i < m_iDepth; ++i)
		name = TCString("   ") + name;
	log->CPrintf("%f", m_pCurrent->duration);
	log->CPrintf("\t%s\n", name.GetString(0));
	TFile::Destroy(log);
}

float ALoadTimeProfiler::_getTime()
{
	m_pTimer->Update();
	return m_pTimer->GetCurrent();
}
