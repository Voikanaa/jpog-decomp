#include "toshi/gui/TGUITextureAnimation.h"

#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

namespace Toshi
{

JPOG_DEFINE_CLASS(TGUITextureAnimation, TGUITextureSection)

TGUITextureAnimation::TGUITextureAnimation()
{
}

TGUITextureAnimation::TGUITextureAnimation(short texture, const TPCString& name, int frameCount, float frequency, int x,
                                           int y, int width, int height, int rotation, bool wrap, bool mirrorX,
                                           bool mirrorY)
    : TGUITextureSection(texture, name, x, y, width, height, rotation, wrap, mirrorX, mirrorY), m_fFrequency(frequency)
{
	for (int i = 0; i < frameCount; ++i)
		m_oFrames.Push(Frame());
}

TGUITextureAnimation::TGUITextureAnimation(const TGUITextureAnimation& other) = default;

TGUITextureAnimation::~TGUITextureAnimation()
{
}

TGUITextureAnimation* TGUITextureAnimation::Clone() const
{
	return new TGUITextureAnimation(*this);
}

void TGUITextureAnimation::GetBBox(unsigned short& x, unsigned short& y, unsigned short& width, unsigned short& height,
                                   float time) const
{
	const int count = m_oFrames.GetNumElements();
	int frame = 0;
	if (count > 0)
	{
		// The original has no limits: rounding, or a time or a frequency that isn't positive, could take it
		// outside the frames.
		const float length = static_cast<float>(count) * m_fFrequency;
		const double sinceStart =
		    length > 0.0f ? std::fmod(static_cast<double>(time), static_cast<double>(length)) : 0.0;
		const float position = length > 0.0f ? static_cast<float>(sinceStart) / m_fFrequency : 0.0f;
		frame = std::clamp(static_cast<int>(position), 0, count - 1) + 1;
	}
	GetBBox(x, y, width, height, frame);
}

void TGUITextureAnimation::GetBBox(unsigned short& x, unsigned short& y, unsigned short& width, unsigned short& height,
                                   int frame) const
{
	if (frame == 0)
	{
		TGUITextureSection::GetBBox(x, y, width, height, 0);
		return;
	}
	const Frame& box = m_oFrames[frame - 1];
	x = box.m_uiX;
	y = box.m_uiY;
	width = box.m_uiWidth;
	height = box.m_uiHeight;
}

void TGUITextureAnimation::SetBBox(unsigned short x, unsigned short y, unsigned short width, unsigned short height,
                                   int frame)
{
	if (frame == 0)
		TGUITextureSection::SetBBox(x, y, width, height, 0);
	else
		m_oFrames[frame - 1] = {x, y, width, height};
}

void TGUITextureAnimation::InsertFrame(int frame, Frame& box)
{
	m_oFrames.Insert(frame - 1, box);
}

void TGUITextureAnimation::RemoveFrame(int frame)
{
	m_oFrames.RemoveAt(frame - 1);
}

TGUITextureAnimation::Frame& TGUITextureAnimation::GetFrame(int frame)
{
	return m_oFrames[frame - 1];
}

TArray<TGUITextureAnimation::Frame>& TGUITextureAnimation::GetFrames()
{
	return m_oFrames;
}

float TGUITextureAnimation::GetFrequency() const
{
	return m_fFrequency;
}

void TGUITextureAnimation::SetFrequency(float frequency)
{
	m_fFrequency = frequency;
}

} // namespace Toshi
