#include "game/ARopeParticles.h"

#include "toshi/kernel/math/TMath.h"

#include <algorithm>

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr int SECTION_VERTICES = 8; // two flat strips that cross each other
constexpr int SECTION_INDICES = 12;
constexpr unsigned int WHITE = 0xFFFFFFFF;

} // namespace

ARopeParticles::ARopeParticles() : m_aPoints(10, 0)
{
}

ARopeParticles::ARopeParticles(const ARopeParticles& other) = default;

ARopeParticles::~ARopeParticles() = default;

ARopeParticles& ARopeParticles::operator=(const ARopeParticles& other) = default;

void ARopeParticles::Initialize()
{
}

void ARopeParticles::Deinitialize()
{
	SetNumParticles(0);
}

unsigned int ARopeParticles::GetVertsPerNumParticles(unsigned int count)
{
	return count * static_cast<unsigned int>(NumSections() * SECTION_VERTICES);
}

unsigned int ARopeParticles::GetMinNumParticles()
{
	return m_uiNumParticles;
}

bool ARopeParticles::IsVisible()
{
	return true;
}

bool ARopeParticles::Update(float)
{
	return true;
}

void ARopeParticles::Render()
{
	const int sections = NumSections();
	if (sections <= 0 || m_uiNumParticles == 0 || m_uiNumVisible == 0)
		return;
	AParticleSystem& system = *AParticleSystem::GetInstance();
	const unsigned int vertexCount = GetVertsPerNumParticles(1);
	AParticleSystem::ALockedMesh* mesh = system.GetMesh(vertexCount, vertexCount, m_eMaterial);
	if (mesh == nullptr || mesh->GetNumFreeVertices() < static_cast<int>(vertexCount))
		return;

	// The length of a rope that a picture covers.
	const auto pictureLength =
	    static_cast<float>(static_cast<double>(system.GetMaterialHeight(m_eMaterial)) * static_cast<double>(m_fWidth) /
	                       static_cast<double>(system.GetMaterialWidth(m_eMaterial)));
	const float halfWidth = m_fWidth / 2.0f;
	float start = 0.0f;
	AParticleSystem::Vertex* vertices = mesh->GetVertices();
	for (int section = 0; section < sections; ++section, vertices += SECTION_VERTICES)
	{
		const TVector3& from = m_aPoints[section];
		const TVector3& to = m_aPoints[section + 1];
		for (int i = 0; i < SECTION_VERTICES; ++i)
			vertices[i].uiColour = WHITE;
		TVector3 direction = to - from;
		const float length = direction.Magnitude();
		if (!(length >= TMath::FLOATEPSILON))
		{
			for (int i = 0; i < SECTION_VERTICES; ++i)
				vertices[i].vPosition = TVector3::VEC_ZERO;
			continue;
		}
		direction.Divide(length);
		const float end = static_cast<float>(static_cast<double>(length) / static_cast<double>(pictureLength)) + start;
		TVector3 side;
		side.CrossProduct(direction, TVector3::VEC_POSX);
		for (int strip = 0; strip < 2; ++strip)
		{
			AParticleSystem::Vertex* corners = vertices + strip * 4;
			corners[0].vPosition = to - side * halfWidth;
			corners[1].vPosition = from - side * halfWidth;
			corners[2].vPosition = to + side * halfWidth;
			corners[3].vPosition = from + side * halfWidth;
			for (int i = 0; i < 4; ++i)
			{
				corners[i].fU = i < 2 ? 0.0f : 1.0f;
				corners[i].fV = i % 2 == 0 ? start : end;
			}
			const TVector3 first = side;
			side.CrossProduct(direction, first);
		}
		start = end - static_cast<float>(TMath::TruncToInt(end));
	}

	// The strips are joined by triangles without a size.
	unsigned short* indices = mesh->GetIndices();
	for (int first = mesh->GetNumVertices(); first < mesh->GetNumVertices() + sections * SECTION_VERTICES; first += 4)
	{
		for (const int corner : {0, 0, 1, 2, 3, 3})
			*indices++ = static_cast<unsigned short>(first + corner);
	}
	mesh->Add(sections * SECTION_VERTICES, sections * SECTION_INDICES);
}

void ARopeParticles::SetRopeWidth(float width)
{
	m_fWidth = width;
}

void ARopeParticles::ResetPoints()
{
	m_aPoints = Toshi::TArray<TVector3>(10, 0);
}

void ARopeParticles::AddPoint(const TVector3& point)
{
	m_aPoints.Push(point);
	m_vPosition = point;
}

int ARopeParticles::NumSections()
{
	return std::max(m_aPoints.GetNumElements() - 1, 0);
}
