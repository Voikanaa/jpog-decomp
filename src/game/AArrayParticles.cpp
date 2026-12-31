#include "game/AArrayParticles.h"

#include "toshi/kernel/math/TMath.h"

#include <algorithm>

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr unsigned int BLOCK = 32;
constexpr unsigned int MAX_BLOCKS = 10;
constexpr int VERTICES = 4;
constexpr int INDICES = 6;

} // namespace

AArrayParticles::AArrayParticles() : m_fLifeLostPerSecond(0.2f), m_fEndSize(10.0f), m_fStartSize(2.0f)
{
}

void AArrayParticles::Deinitialize()
{
	SetNumParticles(0);
	m_uiNumVisible = 0;
	m_fLifeLostPerSecond = 0.2f;
	m_fEndSize = 10.0f;
	m_fStartSize = 2.0f;
	m_iFrames = 0;
}

void AArrayParticles::SetNumParticles(unsigned int count)
{
	const unsigned int blocks = (count + BLOCK - 1) / BLOCK;
	if (blocks <= MAX_BLOCKS)
		m_aParticles.resize(static_cast<std::size_t>(blocks) * BLOCK);
	else
		count = static_cast<unsigned int>(m_aParticles.size());
	m_uiNumParticles = static_cast<unsigned short>(count);
	m_uiNumVisible = std::min(m_uiNumVisible, m_uiNumParticles);
}

void AArrayParticles::SetSize(float start, float end)
{
	m_fStartSize = start;
	m_fEndSize = end;
}

unsigned int AArrayParticles::GetColour(float red, float green, float blue, float alpha)
{
	const auto part = [](float value) { return static_cast<unsigned int>(TMath::TruncToInt(value * 255.0f)); };
	return part(alpha) << 24 | part(red) << 16 | part(green) << 8 | part(blue);
}

void AArrayParticles::Render()
{
	const int visible = std::min(m_uiNumVisible, m_uiNumParticles);
	int done = 0;
	while (done < visible)
	{
		const unsigned int left = static_cast<unsigned int>(visible - done) * VERTICES;
		AParticleSystem::ALockedMesh* mesh =
		    AParticleSystem::GetInstance()->GetMesh(left, GetVertsPerNumParticles(1), m_eMaterial);
		if (mesh == nullptr)
			return;
		const int count = std::min(mesh->GetNumFreeVertices() / VERTICES, visible - done);
		if (count <= 0)
			return;
		Vertex* vertices = mesh->GetVertices();
		unsigned short* indices = mesh->GetIndices();
		for (int i = 0; i < count; ++i)
		{
			FillVertices(m_aParticles[done + i], vertices + i * VERTICES);
			// The pictures are joined by triangles without a size.
			for (const int corner : {0, 0, 1, 2, 3, 3})
				*indices++ = static_cast<unsigned short>(mesh->GetNumVertices() + i * VERTICES + corner);
		}
		mesh->Add(count * VERTICES, count * INDICES);
		done += count;
	}
}

void AArrayParticles::FillVertices(const Particle& particle, Vertex* corners)
{
	int frame = 0;
	const Frames frames = GetFrame(m_iFrames, particle.fLife, frame);
	SetTexture(corners, frames, frame);
	SetColour(corners, particle.uiColour);
	SetCorners(corners, particle.vPosition, m_fStartSize + (1.0f - particle.fLife) * (m_fEndSize - m_fStartSize));
}

AArrayParticles::Frames AArrayParticles::GetFrame(int kind, float life, int& frame)
{
	const bool isAlive = life > 0.0f;
	switch (kind)
	{
	case FRAMES_3:
		frame = isAlive ? TMath::TruncToInt(life * 2.9f) : 0;
		return FRAMES_3;
	case FRAMES_4:
		frame = isAlive ? TMath::TruncToInt(life * 3.9f) : 0;
		return FRAMES_4;
	case FRAMES_16:
		frame = isAlive ? TMath::TruncToInt(life * 15.9f) : 0;
		return FRAMES_16;
	case FRAMES_49:
		frame = isAlive ? TMath::TruncToInt(std::min((1.0f - life) * 4.0f, 1.0f) * 10.0f) : 10;
		return FRAMES_49;
	default:
		return FRAMES_1;
	}
}

void AArrayParticles::SetTexture(Vertex* corners, Frames frames, int frame)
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

void AArrayParticles::SetColour(Vertex* corners, unsigned int colour)
{
	for (int i = 0; i < VERTICES; ++i)
		corners[i].uiColour = colour;
}

void AArrayParticles::SetCorners(Vertex* corners, const TVector3& position, float size)
{
	AParticleSystem& system = *AParticleSystem::GetInstance();
	const TVector3* const offsets[VERTICES] = {&system.GetBLVertOffset(), &system.GetTLVertOffset(),
	                                           &system.GetBRVertOffset(), &system.GetTRVertOffset()};
	for (int i = 0; i < VERTICES; ++i)
		corners[i].vPosition = *offsets[i] * size + position;
}
