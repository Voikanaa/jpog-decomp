#include "game/AMaterialLibraryFiles.h"

#include "toshi/kernel/TSystem.h"

using namespace Toshi;

namespace
{

struct Library
{
	const char* name;
	bool managed;
};

// ARootTask::sm_aszMaterialLibraryNames (0x83D620) and the flags after it (0xCF01A0).
const Library kLibraries[AMaterialLibraryFiles::COUNT] = {
    {"gui_main", true},
    {"gui_frontend", true},
    {"gui_ingame", true},
    {"gui_fossilhunt", true},
    {"gui_dinopedia", true},
    {"gui_headoffice", true},
    {"gui_loadsave", true},
    {"particles", false},
    {"fences", true},
    {"structures", true},
    {"flora", true},
    {"misc", true},
    {"people", true},
    {"vehicles", true},
    {"terrain", false},
    {"decals", false},
    {"dinos_morrison_a", true},
    {"dinos_morrison_b", true},
    {"dinos_hellcreek_a", true},
    {"dinos_hellcreek_b", true},
    {"dinos_judithriver_a", true},
    {"dinos_judithriver_b", true},
    {"dinos_tendaguru", true},
    {"dinos_chenini", true},
    {"dinos_flamingcliffs", true},
    {"iptree", true},
};

} // namespace

const char* TSTDCALL AMaterialLibraryFiles::GetName(int library)
{
	return kLibraries[library].name;
}

int TSTDCALL AMaterialLibraryFiles::Find(const char* name)
{
	for (int i = 0; i < COUNT; i++)
	{
		if (TSystem::StringCompare(name, kLibraries[i].name, -1) == 0)
			return i;
	}
	return COUNT;
}

bool TSTDCALL AMaterialLibraryFiles::IsManaged(int library)
{
	return kLibraries[library].managed;
}

TCString TSTDCALL AMaterialLibraryFiles::Choose(int library, int modelQuality, bool use16,
                                                bool (*exists)(const char* path))
{
	const char* name = kLibraries[library].name;
	const char* quality = modelQuality == 0 ? "_lo" : modelQuality == 1 ? "_md" : modelQuality == 2 ? "_hi" : "";
	TCString path;
	if (use16)
	{
		path.Format("data/matlibs/%s%s16.tml", name, quality);
		if (exists(path.GetString(0)))
			return path;
		path.Format("data/matlibs/%s16.tml", name);
		if (exists(path.GetString(0)))
			return path;
	}
	path.Format("data/matlibs/%s%s.tml", name, quality);
	if (!exists(path.GetString(0)))
		path.Format("data/matlibs/%s.tml", name);
	return path;
}
