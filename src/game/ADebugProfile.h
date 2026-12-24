#pragma once

// A profiler that does nothing in the released game (SimJP.exe).
class ADebugProfile
{
public:
	ADebugProfile();
	~ADebugProfile();

	void Start();
	void Point(const char* name);
	void End();
	void Print(const char* name);
	void Reset();
};
