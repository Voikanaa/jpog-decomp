#include "game/AMaterialLibraryFiles.h"

#include <doctest/doctest.h>
#include <set>
#include <string>

namespace
{

std::set<std::string> g_files;
std::string g_tried; // every path asked for, in order

bool Exists(const char* path)
{
	g_tried += std::string(path).substr(std::string("data/matlibs/").size()) + " ";
	return g_files.count(path) != 0;
}

std::string Choose(int modelQuality, bool use16, std::set<std::string> files)
{
	g_files.clear();
	for (const std::string& file : files)
		g_files.insert("data/matlibs/" + file);
	g_tried.clear();
	const Toshi::TCString path =
	    AMaterialLibraryFiles::Choose(AMaterialLibraryFiles::Find("fences"), modelQuality, use16, Exists);
	return path.GetString(0);
}

} // namespace

TEST_SUITE("material library files")
{
	TEST_CASE("names")
	{
		CHECK(std::string(AMaterialLibraryFiles::GetName(0)) == "gui_main");
		CHECK(std::string(AMaterialLibraryFiles::GetName(25)) == "iptree");
		for (int i = 0; i < AMaterialLibraryFiles::COUNT; i++)
			CHECK(AMaterialLibraryFiles::Find(AMaterialLibraryFiles::GetName(i)) == i);
		CHECK(AMaterialLibraryFiles::Find("Fences") == AMaterialLibraryFiles::COUNT);
		CHECK_FALSE(AMaterialLibraryFiles::IsManaged(7));
		CHECK_FALSE(AMaterialLibraryFiles::IsManaged(14));
		CHECK_FALSE(AMaterialLibraryFiles::IsManaged(15));
		CHECK(AMaterialLibraryFiles::IsManaged(8));
	}

	TEST_CASE("32-bit textures: the quality variant, then the plain file")
	{
		CHECK(Choose(2, false, {"fences_hi.tml", "fences.tml", "fences_hi16.tml"}) == "data/matlibs/fences_hi.tml");
		CHECK(Choose(0, false, {"fences_hi.tml", "fences.tml"}) == "data/matlibs/fences.tml");
		CHECK(g_tried == "fences_lo.tml ");
		CHECK(Choose(-1, false, {"fences.tml"}) == "data/matlibs/fences.tml");
	}

	TEST_CASE("16-bit textures: the 16-bit variants first")
	{
		CHECK(Choose(2, true, {"fences_hi16.tml", "fences16.tml"}) == "data/matlibs/fences_hi16.tml");
		CHECK(Choose(1, true, {"fences16.tml", "fences_md.tml"}) == "data/matlibs/fences16.tml");
		CHECK(Choose(1, true, {"fences_md.tml", "fences.tml"}) == "data/matlibs/fences_md.tml");
		// Nothing found: the plain name, for the engine to report.
		CHECK(Choose(1, true, {}) == "data/matlibs/fences.tml");
		CHECK(g_tried == "fences_md16.tml fences16.tml fences_md.tml ");
	}
}
