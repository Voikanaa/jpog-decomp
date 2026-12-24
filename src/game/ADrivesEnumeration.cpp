#include "game/ADrivesEnumeration.h"

using Toshi::TWString;

const TWString ADrivesEnumeration::scm_aDrives[26] = {
    TWString("Invalid"),     TWString("Invalid"),   TWString("Idle"),   TWString("Dead"),     TWString("Invalid"),
    TWString("Sedated"),     TWString("Eat"),       TWString("Drink"),  TWString("Defecate"), TWString("Sleep"),
    TWString("Rest"),        TWString("Territory"), TWString("Flee"),   TWString("Defend"),   TWString("Social"),
    TWString("Communicate"), TWString("Mate"),      TWString("Stress"), TWString("Sick"),     TWString("Directive"),
    TWString("Command"),     TWString("Flock"),     TWString("Lure"),   TWString("Hurt"),     TWString("Territory"),
    TWString("Muster")};

const unsigned int ADrivesEnumeration::scm_auDrivesLocale[26] = {1039, 1039, 1042, 1039, 1043, 1044, 1045, 1046, 1047,
                                                                 1048, 1049, 1050, 1051, 1052, 1052, 1053, 1054, 1055,
                                                                 1039, 1039, 1056, 1057, 1058, 1049, 1050, 1040};

ADrivesEnumeration::~ADrivesEnumeration() = default;

unsigned char ADrivesEnumeration::GetID(const TWString& name)
{
	for (unsigned char i = 0; i < 26; ++i)
	{
		if (scm_aDrives[i].CompareNoCase(name.GetString(0), -1) == 0)
			return i;
	}
	return 0;
}

int ADrivesEnumeration::GetDriveEnum(const char* name)
{
	return GetID(TWString(name));
}

const TWString& ADrivesEnumeration::GetName(unsigned char id)
{
	return scm_aDrives[id];
}

unsigned int ADrivesEnumeration::GetLocaleID(unsigned char id)
{
	return scm_auDrivesLocale[id];
}
