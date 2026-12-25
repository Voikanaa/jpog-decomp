#pragma once

#include "game/AWallUnitNode.h"

#include <cstddef>
#include <memory>
#include <vector>

class AWallManager;

namespace jpog
{

// Owns the parts of all fences for the AWallManager, and finds them by place. The original has a pool of nodes, and a
// linked list with the first wall of each 32 units instead.
class WallNodes
{
public:
	using Walls = std::vector<std::unique_ptr<AWallUnitNode>>;

	WallNodes() = default;
	WallNodes(const WallNodes&) = delete;
	WallNodes& operator=(const WallNodes&) = delete;
	~WallNodes(); // leaves the units

	void SetSize(unsigned int sizeX, unsigned int sizeZ); // of the terrain

	// Sections and the buildings between them, sorted by x. SortWalls also sorts those with the same x by z.
	const Walls& GetWalls() const { return m_aWalls; }
	AWallUnitNode* AddWall(std::unique_ptr<AWallUnitNode> wall);
	void DeleteWall(AWallUnitNode* wall); // and its unit
	void SortWalls();
	// See AWallManager::GetWall.
	AWallUnitNode* FindWall(int x, int z, eWallDirEnum direction, bool isAny);
	AWallUnitNode* FindNextWall();

	// The posts are in one list for each square of 64.
	Toshi::TQList<AWallUnitNode>& GetPosts(int x, int z);
	const Toshi::TQList<AWallUnitNode>* GetPostLists() const { return m_aPosts.get(); }
	int GetNumPostLists() const { return m_iNumPostLists; }
	int GetPostListWidth() const { return m_iPostListWidth; }
	std::vector<AWallUnitNode*> GetAllPosts() const;
	AWallUnitNode* AddPost(std::unique_ptr<AWallUnitNode> post);
	void DeletePost(AWallUnitNode* post);

	void DeleteAll(); // and their units

private:
	Walls::iterator FindColumn(int column); // the first wall of 32 units, or where it would be
	AWallUnitNode* ContinueSearch();

	Walls m_aWalls;
	std::unique_ptr<Toshi::TQList<AWallUnitNode>[]> m_aPosts;
	int m_iPostListWidth = 0;
	int m_iNumPostLists = 0;

	// The last search of FindWall, in units of 4.
	int m_iSearchX = 0;
	int m_iSearchZ = 0;
	eWallDirEnum m_eSearchDir = WALLDIR_POSZ;
	bool m_bSearchAny = false;
	std::size_t m_uiSearchWall = 0;
};

// Fences next to a missing section have no electricity.
void SwitchOffAtBrokenPosts(AWallManager& walls, const WallNodes& nodes);

} // namespace jpog
