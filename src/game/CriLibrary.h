#pragma once

namespace jpog
{

// The movie library of CRI (Sofdec), which is a part of SimJP.exe. Nothing in the game uses it, and we don't have it,
// so this does nothing; the tests have one of their own. All names are ours. A movie is null if there is no library.
class CriLibrary
{
public:
	using ErrorFunction = void (*)(void* object, char* message);

	enum Status : int
	{
		STATUS_STOPPED = 0,
		STATUS_PREPARING = 1,
		STATUS_PLAYING = 2,
		STATUS_ENDED = 3,
		STATUS_ERROR = 4
	};
	struct Settings
	{
		float fRate; // of the screen
		int i4;
		int i8;
		int iC;
		int aiUnused10[4];
	};
	struct MovieSettings
	{
		int iType;
		int iBitRate;
		int iWidth;
		int iHeight;
		int i10;
		int i14;
		void* pWork; // memory for the movie
		int iWorkSize;
		int i20;
		int aiUnused24[3];
	};
	struct Frame
	{
		void* pPixels; // null if there is no new one
		int i4;
		int iWidth;
		int iHeight;
		int aiUnused10[12];
	};

	virtual ~CriLibrary() = default;

	// Starting and ending, in this order.
	virtual void SetUpThreads() {}
	virtual void AddDirectory(const char*) {}
	virtual int OpenDirectory(const char*) { return 0; }
	virtual void UseDirectory(int) {}
	virtual void* OpenSound() { return nullptr; } // DirectSound for the game's window
	virtual void CloseSound(void*) {}
	virtual void SetSound(void*) {} // null for none
	virtual void StartFiles() {}
	virtual void SetErrorFunction(ErrorFunction, void*) {}
	virtual void Start(const Settings&) {}
	virtual void StopMovies() {}
	virtual void End() {}
	virtual void EndFiles() {}
	virtual void EndSound() {}
	virtual void CloseDirectory(int) {}
	virtual void EndThreads() {}
	virtual void Work() {} // reads and decodes

	virtual int GetWorkSize(const MovieSettings&) { return 0; }
	virtual void* CreateMovie(const MovieSettings&) { return nullptr; }
	virtual void DestroyMovie(void*) {}
	virtual void StartFile(void*, const char*) {}
	virtual void StartLoop(void*, const char*) {}
	virtual void EndLoop(void*) {}
	virtual void Stop(void*) {}
	virtual Status GetStatus(void*) { return STATUS_STOPPED; }
	virtual void GetTime(void*) {} // nobody looks at it
	virtual void GetFrame(void*, Frame& frame) { frame = {}; }
	virtual void SetOutput(void*, int, int) {} // the pitch and the height
	virtual void ConvertFrame(void*, const Frame&, void*) {}
	virtual void ReleaseFrame(void*) {}
};

inline CriLibrary g_oNoCriLibrary;
inline CriLibrary* g_pCriLibrary = &g_oNoCriLibrary;

} // namespace jpog
