#pragma once

#include "common/layout.h"

// A visitor's name as numbers of texts (SimJP.exe). VIPs have 100 everywhere.
struct AVisitorNameInfo
{
	enum Style : int // our names
	{
		STYLE_FIRST_AND_LAST_NAME,
		STYLE_FIRST_NAME_AND_LOCATION
	};

	AVisitorNameInfo& operator=(const AVisitorNameInfo& other);

	static constexpr unsigned char VIP = 100; // our name

	unsigned char m_uiFirstName;
	unsigned char m_uiLastName;
	unsigned char m_uiLocation;
};

JPOG_ASSERT_SIZE(AVisitorNameInfo, 3);
