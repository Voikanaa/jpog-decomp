#include "game/APathfindingNetwork.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(APathfindingNetwork, TObject)

const float APathfindingNetwork::PATHFINDING_EPSILON = 0.00001f;

APathfindingNetwork::APathfindingNetwork() : m_pParent(nullptr)
{
}

APathfindingNetwork::~APathfindingNetwork() = default;

APathfindingNetwork::APathfindingNetwork(const APathfindingNetwork& other) : TObject(), m_pParent(other.m_pParent)
{
}

void APathfindingNetwork::SetParent(APathfindingNetwork* parent)
{
	m_pParent = parent;
}

APathfindingNetwork* APathfindingNetwork::GetParent()
{
	return m_pParent;
}
