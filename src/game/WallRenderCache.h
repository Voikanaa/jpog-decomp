#pragma once

#include "game/AWallManager.h"

#include <array>
#include <vector>

class AElectricFenceParticles;

// The parts of the fences in a block of 32x32, for drawing.
class AWallManager::ARenderList
{
public:
	void Clear();
	void SetBlock(int x, int z); // after Clear
	bool IsBlock(int x, int z) const;
	void Add(AWallUnitNode& wall);

	bool IsHidden() const;
	void Render(AWallManager& walls);
	void Hide();
	// Only what is in front of the planes, by the bits of `clipFlags`.
	void RenderClipped(AWallManager& walls, const Toshi::TPlane* planes, unsigned int clipFlags);

private:
	enum State // our names
	{
		STATE_VISIBLE,
		STATE_HIDDEN,
		STATE_PARTLY_VISIBLE
	};

	void AddParticles(const AWallUnitNode& wall);
	void StopParticles();

	std::vector<AWallUnitNode*> m_apWalls;
	std::vector<AElectricFenceParticles*> m_apParticles;
	State m_eState = STATE_HIDDEN;
	int m_iBlockX = -1; // -1: it must be filled again
	int m_iBlockZ = -1;
};

namespace jpog
{

// What AWallManager needs for drawing: the parts of the blocks near the camera, and the selected parts.
class WallRenderCache
{
public:
	using List = AWallManager::ARenderList;
	static constexpr int BLOCK_SHIFT = 5; // 32
	static constexpr std::size_t MAX_SELECTED = 4;

	void Clear();
	List& GetList(int blockX, int blockZ); // far blocks share them
	void SetDirty(int blockX, int blockZ);

	// The lists that were drawn in this frame and in the one before.
	void BeginFrame();
	bool WasDrawn(const List& list) const;
	void SetDrawn(List& list);
	void HideOthers(); // that are no longer drawn

	std::array<AWallUnitNode*, MAX_SELECTED>& GetSelected() { return m_apSelected; }
	bool IsSelected(const AWallUnitNode& wall) const;
	void Forget(const AWallUnitNode& wall); // before it is deleted

private:
	static constexpr int WIDTH = 16;

	std::array<List, static_cast<std::size_t>(WIDTH) * WIDTH> m_aLists;
	std::vector<List*> m_apDrawn;
	std::vector<List*> m_apDrawnBefore;
	std::array<AWallUnitNode*, MAX_SELECTED> m_apSelected = {};
};

} // namespace jpog
