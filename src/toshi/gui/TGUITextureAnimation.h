#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/containers/TArray.h"

namespace Toshi
{

// A part of a texture that changes with the time (TGuiInterface.dll). Frames are counted from 1; frame 0 is the
// section itself.
class TGUITextureAnimation : public TGUITextureSection
{
public:
	class Frame
	{
	public:
		unsigned short m_uiX;
		unsigned short m_uiY;
		unsigned short m_uiWidth;
		unsigned short m_uiHeight;
	};

	TGUITextureAnimation();
	TGUITextureAnimation(short texture, const TPCString& name, int frameCount, float frequency, int x, int y, int width,
	                     int height, int rotation, bool wrap, bool mirrorX, bool mirrorY);
	~TGUITextureAnimation() override;

	TClass& GetClass() const override;
	TGUITextureAnimation* Clone() const override;
	void GetBBox(unsigned short& x, unsigned short& y, unsigned short& width, unsigned short& height,
	             float time) const override;
	void GetBBox(unsigned short& x, unsigned short& y, unsigned short& width, unsigned short& height,
	             int frame) const override;
	void SetBBox(unsigned short x, unsigned short y, unsigned short width, unsigned short height, int frame) override;

	void InsertFrame(int frame, Frame& box); // before `frame`
	void RemoveFrame(int frame);
	Frame& GetFrame(int frame);
	TArray<Frame>& GetFrames();
	// Despite the name, how long a frame lasts.
	float GetFrequency() const;
	void SetFrequency(float frequency);

	TGUI_DATA static TClass m_sClass;

protected:
	TGUITextureAnimation(const TGUITextureAnimation& other);

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fFrequency = 1.0f;
	TArray<Frame> m_oFrames = TArray<Frame>(10, 0);
};

JPOG_ASSERT_SIZE(TGUITextureAnimation::Frame, 8);
JPOG_ASSERT_SIZE(TGUITextureAnimation, 0x3C);

} // namespace Toshi
