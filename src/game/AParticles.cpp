#include "game/AParticles.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TPlane.h"

#include <algorithm>
#include <utility>

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr int VERTICES = 4; // of a picture

} // namespace

void AParticles::Deinitialize()
{
}

unsigned int AParticles::GetVertsPerNumParticles(unsigned int count)
{
	return count * 4;
}

AParticles::MESH AParticles::GetMeshType()
{
	return AParticleSystem::MESH_NONE;
}

AUnit* AParticles::GetOwner()
{
	return nullptr;
}

unsigned int AParticles::GetMaxNumParticles()
{
	return m_uiNumParticles;
}

unsigned int AParticles::GetMinNumParticles()
{
	return 0;
}

void AParticles::SetNumVisibleParticles(unsigned int count)
{
	m_uiNumVisible = static_cast<unsigned short>(count);
}

void AParticles::SetNumParticles(unsigned int count)
{
	m_uiNumParticles = static_cast<unsigned short>(count);
	m_uiNumVisible = std::min(m_uiNumVisible, m_uiNumParticles);
}

float AParticles::GetFadeFactor()
{
	return 1.0f / (110.0f * 110.0f);
}

void AParticles::SetSize(float, float)
{
}

bool AParticles::IsVisible()
{
	return IsBallVisible(m_vPosition, 7.0f);
}

void AParticles::SetMaterial(MATERIAL material)
{
	m_eMaterial = material;
	m_iFrames = 0;
}

bool AParticles::IsBeforeScene()
{
	return false;
}

bool AParticles::IsBallVisible(const TVector3& position, float radius)
{
	AParticleSystem& system = *AParticleSystem::GetInstance();
	const Toshi::TPlane* planes = system.GetCurClipPlanes();
	return std::none_of(planes, planes + system.GetNumClipPlanes(),
	                    [&](const Toshi::TPlane& plane)
	                    {
		                    const auto distance = static_cast<float>(
		                        static_cast<double>(TVector3::DotProduct(plane.GetNormal(), position)) -
		                        static_cast<double>(plane.GetD()));
		                    return -radius > distance;
	                    });
}

unsigned int AParticles::GetColour(float red, float green, float blue, float alpha)
{
	const auto part = [](float value) { return static_cast<unsigned int>(TMath::TruncToInt(value * 255.0f)); };
	return part(alpha) << 24 | part(red) << 16 | part(green) << 8 | part(blue);
}

void AParticles::DrawPictures(int count, const std::function<void(int index, Vertex* corners)>& fill)
{
	DrawShapes(count, VERTICES, fill);
}

void AParticles::DrawShapes(int count, int vertices, const std::function<void(int index, Vertex* corners)>& fill)
{
	int done = 0;
	while (done < count)
	{
		const auto left = static_cast<unsigned int>((count - done) * vertices);
		AParticleSystem::ALockedMesh* mesh =
		    AParticleSystem::GetInstance()->GetMesh(left, GetVertsPerNumParticles(1), m_eMaterial);
		if (mesh == nullptr)
			return;
		const int free = std::min(mesh->GetNumFreeVertices() / vertices, count - done);
		if (free <= 0)
			return;
		Vertex* corners = mesh->GetVertices();
		unsigned short* indices = mesh->GetIndices();
		for (int i = 0; i < free; ++i)
		{
			fill(done + i, corners + i * vertices);
			// They are joined by triangles without a size: the first and the last corner count twice.
			for (int corner = -1; corner <= vertices; ++corner)
				*indices++ = static_cast<unsigned short>(mesh->GetNumVertices() + i * vertices +
				                                         std::clamp(corner, 0, vertices - 1));
		}
		mesh->Add(free * vertices, free * (vertices + 2));
		done += free;
	}
}

void AParticles::SetTexture(Vertex* corners, Frames frames, int frame)
{
	float left = 0.0f;
	float top = 0.0f;
	float width = 1.0f;
	float height = 1.0f;
	switch (frames)
	{
	case FRAMES_1:
		break;
	case FRAMES_3:
	{
		constexpr float EDGES[] = {1.0f, 0.666666687f, 0.333333343f, 0.0f};
		top = EDGES[frame + 1];
		height = EDGES[frame] - top;
		break;
	}
	case FRAMES_4: // from the bottom right
		width = height = 0.5f;
		left = frame % 2 == 0 ? 0.5f : 0.0f;
		top = frame < 2 ? 0.5f : 0.0f;
		break;
	case FRAMES_16:
		width = height = 0.25f;
		left = static_cast<float>(frame % 4) * width;
		top = static_cast<float>(frame / 4) * height;
		break;
	case FRAMES_49:
		width = height = 0.142857149f;
		left = static_cast<float>(frame % 7) * width;
		top = static_cast<float>(frame / 7) * height;
		break;
	}
	for (int i = 0; i < VERTICES; ++i)
	{
		corners[i].fU = i < 2 ? left : left + width;
		corners[i].fV = i % 2 == 0 ? top : top + height;
	}
}

void AParticles::TurnTextureOver(Vertex* corners)
{
	std::swap(corners[0].fV, corners[1].fV);
	std::swap(corners[2].fV, corners[3].fV);
}

void AParticles::SetColour(Vertex* corners, unsigned int colour)
{
	for (int i = 0; i < VERTICES; ++i)
		corners[i].uiColour = colour;
}

void AParticles::SetCorners(Vertex* corners, const TVector3& position, float size)
{
	AParticleSystem& system = *AParticleSystem::GetInstance();
	const TVector3* const offsets[VERTICES] = {&system.GetBLVertOffset(), &system.GetTLVertOffset(),
	                                           &system.GetBRVertOffset(), &system.GetTRVertOffset()};
	for (int i = 0; i < VERTICES; ++i)
		corners[i].vPosition = *offsets[i] * size + position;
}
