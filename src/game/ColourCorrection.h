#pragma once

namespace jpog
{

// The renderer's settings for how bright and colourful the picture is, each from 0 to 1. In the original they are
// functions of the Direct3D renderer; this keeps AOptionLogic portable.
class ColourCorrection
{
public:
	virtual ~ColourCorrection() = default;
	virtual bool IsCapable() = 0; // the graphics card can do it
	virtual bool IsEnabled() = 0;
	virtual void Enable(bool enable) = 0;
	virtual float GetBrightness() const = 0;
	virtual void SetBrightness(float brightness) = 0;
	virtual float GetContrast() const = 0;
	virtual void SetContrast(float contrast) = 0;
	virtual float GetGamma() const = 0;
	virtual void SetGamma(float gamma) = 0;
};

ColourCorrection& GetColourCorrection(); // defined by jpog.exe and the tests

} // namespace jpog
