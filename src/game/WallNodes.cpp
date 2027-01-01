#include "game/WallNodes.h"

#include <algorithm>
#include <cstdlib>
#include <tuple>
#include <utility>

namespace
{

constexpr int COLUMN_SHIFT = 5;
constexpr int POST_LIST_SHIFT = 6;
constexpr int SEARCH_SHIFT = 2;

int GetX(const AWallUnitNode& node)
{
	return static_cast<int>(node.GetPosition().x);
}

int GetZ(const AWallUnitNode& node)
{
	return static_cast<int>(node.GetPosition().z);
}

} // namespace

namespace jpog
{

WallNodes::~WallNodes()
{
	for (AWallUnitNode* post : GetAllPosts())
		delete post;
}

void WallNodes::SetSize(unsigned int sizeX, unsigned int sizeZ)
{
	m_iPostListWidth = static_cast<int>(sizeX >> POST_LIST_SHIFT) + 1;
	m_iNumPostLists = m_iPostListWidth * (static_cast<int>(sizeZ >> POST_LIST_SHIFT) + 1);
	m_aPosts = std::make_unique<Toshi::TQList<AWallUnitNode>[]>(static_cast<std::size_t>(m_iNumPostLists));
}

WallNodes::Walls::iterator WallNodes::FindColumn(int column)
{
	return std::lower_bound(m_aWalls.begin(), m_aWalls.end(), column,
	                        [](const std::unique_ptr<AWallUnitNode>& wall, int value)
	                        { return GetX(*wall) >> COLUMN_SHIFT < value; });
}

// Behind those with the same x, unless they are the first ones in their column.
AWallUnitNode* WallNodes::AddWall(std::unique_ptr<AWallUnitNode> wall)
{
	const float x = wall->GetPosition().x;
	auto place = FindColumn(GetX(*wall) >> COLUMN_SHIFT);
	if (place != m_aWalls.end() && x > (*place)->GetPosition().x)
		place = std::upper_bound(place, m_aWalls.end(), x, [](float value, const std::unique_ptr<AWallUnitNode>& other)
		                         { return value < other->GetPosition().x; });
	return m_aWalls.insert(place, std::move(wall))->get();
}

void WallNodes::DeleteWall(AWallUnitNode* wall)
{
	wall->Destroy();
	std::erase_if(m_aWalls, [&](const std::unique_ptr<AWallUnitNode>& other) { return other.get() == wall; });
}

void WallNodes::SortWalls()
{
	std::stable_sort(m_aWalls.begin(), m_aWalls.end(),
	                 [](const std::unique_ptr<AWallUnitNode>& a, const std::unique_ptr<AWallUnitNode>& b)
	                 {
		                 return std::tie(a->GetPosition().x, a->GetPosition().z) <
		                        std::tie(b->GetPosition().x, b->GetPosition().z);
	                 });
}

AWallUnitNode* WallNodes::FindWall(int x, int z, eWallDirEnum direction, bool isAny)
{
	// Quirk `wall-column`: finds nothing if the column of 32 has no walls, even if there is one next to it, as in the
	// original. This also happens for the first post of some fences.
	const int column = x >> COLUMN_SHIFT;
	const auto first = FindColumn(column);
	if (first == m_aWalls.end() || GetX(**first) >> COLUMN_SHIFT != column)
	{
		m_uiSearchWall = m_aWalls.size();
		return nullptr;
	}
	m_iSearchX = x >> SEARCH_SHIFT;
	m_iSearchZ = z >> SEARCH_SHIFT;
	m_eSearchDir = direction;
	m_bSearchAny = isAny;
	m_uiSearchWall = static_cast<std::size_t>(first - m_aWalls.begin());
	return ContinueSearch();
}

AWallUnitNode* WallNodes::FindNextWall()
{
	if (m_uiSearchWall < m_aWalls.size())
		++m_uiSearchWall;
	return ContinueSearch();
}

AWallUnitNode* WallNodes::ContinueSearch()
{
	for (; m_uiSearchWall < m_aWalls.size(); ++m_uiSearchWall)
	{
		AWallUnitNode* wall = m_aWalls[m_uiSearchWall].get();
		const int x = GetX(*wall) >> SEARCH_SHIFT;
		const int z = GetZ(*wall) >> SEARCH_SHIFT;
		if (x > m_iSearchX + 1)
			return nullptr;
		const bool isFound = m_bSearchAny
		                         ? std::abs(x - m_iSearchX) <= 1 && std::abs(z - m_iSearchZ) <= 1
		                         : x == m_iSearchX && z == m_iSearchZ && wall->GetDir() % 4 == m_eSearchDir % 4;
		if (isFound)
			return wall;
	}
	return nullptr;
}

Toshi::TQList<AWallUnitNode>& WallNodes::GetPosts(int x, int z)
{
	return m_aPosts[static_cast<std::size_t>((x >> POST_LIST_SHIFT) + (z >> POST_LIST_SHIFT) * m_iPostListWidth)];
}

std::vector<AWallUnitNode*> WallNodes::GetAllPosts() const
{
	std::vector<AWallUnitNode*> all;
	for (int i = 0; i < m_iNumPostLists; ++i)
	{
		Toshi::TQList<AWallUnitNode>& posts = m_aPosts[static_cast<std::size_t>(i)];
		for (auto post = posts.Begin(); post != posts.End(); ++post)
			all.push_back(post.Get());
	}
	return all;
}

AWallUnitNode* WallNodes::AddPost(std::unique_ptr<AWallUnitNode> post)
{
	GetPosts(GetX(*post), GetZ(*post)).PushBack(post.get());
	return post.release();
}

void WallNodes::DeletePost(AWallUnitNode* post)
{
	post->Destroy();
	delete post; // leaves its list
}

void WallNodes::DeleteAll()
{
	for (AWallUnitNode* post : GetAllPosts())
		DeletePost(post);
	for (const std::unique_ptr<AWallUnitNode>& wall : m_aWalls)
		wall->Destroy();
	m_aWalls.clear();
}

} // namespace jpog
