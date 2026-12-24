#pragma once

#include "common/abi.h"
#include "toshi/kernel/strings/TWString.h"

// What a dinosaur can be doing (SimJP.exe). Classes that use the drives derive from it.
class ADrivesEnumeration
{
public:
	enum DRIVES_ENUMERATION : int; // the names are in scm_aDrives

	virtual ~ADrivesEnumeration();

	// The names in the game's data, without case; 0 for unknown ones.
	static unsigned char TSTDCALL GetID(const Toshi::TWString& name);
	static int TSTDCALL GetDriveEnum(const char* name);
	static const Toshi::TWString& TSTDCALL GetName(unsigned char id);
	// The text the player sees.
	static unsigned int TSTDCALL GetLocaleID(unsigned char id);

protected:
	static const Toshi::TWString scm_aDrives[26];
	static const unsigned int scm_auDrivesLocale[26];
};
