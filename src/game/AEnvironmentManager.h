#pragma once

// How the visitors like the park's landscape (SimJP.exe). Not written yet: only what finished code uses.
class AEnvironmentManager
{
public:
	void RecomputeTerrainScore(unsigned int x, unsigned int z);
	void SetGlobalButterflyMag(float magnitude, float fadeLength); // how many butterflies there are
	void AddToTerrainScore(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, float score);
};
