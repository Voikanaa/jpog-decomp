#include "game/AAnimBreakpoint.h"

#include "game/UnitLink.h"
#include "toshi/kernel/strings/TCString.h"

#include <iterator>

const char* AAnimBreakpoint::s_szTypeNames[3] = {"generic", "footstep", "sound"};

AAnimFnPtrWrapper& AAnimFnPtrWrapper::operator=(const AAnimFnPtrWrapper& other) = default;

AAnimBreakpoint::AAnimBreakpoint() : m_uiType(0), m_fTime(0.0f)
{
}

AAnimBreakpoint::AAnimBreakpoint(const AAnimBreakpoint& other)
    : TNode(), m_uiType(other.m_uiType), m_fTime(other.m_fTime), m_oUserData(other.m_oUserData),
      m_oCallback(other.m_oCallback)
{
}

AAnimBreakpoint& AAnimBreakpoint::operator=(const AAnimBreakpoint& other)
{
	// The original also takes the other's place in its list, which breaks the list.
	m_uiType = other.m_uiType;
	m_fTime = other.m_fTime;
	m_oUserData = other.m_oUserData;
	m_oCallback = other.m_oCallback;
	return *this;
}

AAnimBreakpoint::~AAnimBreakpoint() = default;

void AAnimBreakpoint::SetBPData(unsigned char type, float time, const AParams& userData,
                                const AAnimFnPtrWrapper& callback)
{
	m_uiType = type;
	m_fTime = time;
	m_oUserData = userData;
	m_oCallback = callback;
}

void AAnimBreakpoint::ExecuteCallback(AVisibleUnit& unit)
{
	jpog::CallUnit(unit, m_oCallback, *this);
}

unsigned char AAnimBreakpoint::GetType() const
{
	return m_uiType;
}

float AAnimBreakpoint::GetBPTime() const
{
	return m_fTime;
}

const AParams& AAnimBreakpoint::GetUserData() const
{
	return m_oUserData;
}

unsigned char AAnimBreakpoint::GetTypeForName(const Toshi::TCString& name)
{
	unsigned char type = 0;
	while (type < std::size(s_szTypeNames) && name.CompareNoCase(s_szTypeNames[type], -1) != 0)
		++type;
	return type;
}
