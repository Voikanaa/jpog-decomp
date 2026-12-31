#pragma once

namespace Toshi
{
class TVector3;
}

// A rope between points (SimJP.exe). Not written yet: only what finished code uses.
class ARopeParticles
{
public:
	void SetRopeWidth(float width);
	void ResetPoints();
	void AddPoint(const Toshi::TVector3& point);
};
