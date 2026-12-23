#pragma once

// Plays the game's movies (SimJP.exe): one at a time, drawn over the whole screen behind the GUI.
namespace Toshi
{

class AMoviePlayer
{
public:
	virtual ~AMoviePlayer() = default;

	virtual void InitializeMoviePlayer() = 0;
	// Frees the textures; StartMovie creates them again.
	virtual void ShutdownMoviePlayer() = 0;
	// Decodes the next frame when it is time for it.
	virtual void Update(float deltaTime) = 0;
	// Plays `Data/Movies/<name>.bik`.
	virtual bool StartMovie(const char* name, bool loop) = 0;
	virtual void StopMovie() = 0;
	virtual bool IsMoviePlaying() const = 0;
	virtual void Render() = 0;

	// Whether Render draws anything.
	void RenderMovie(bool render) { m_bRender = render; }
	// For the next StartMovie.
	void SetDoAudio(bool audio) { m_bDoAudio = audio; }

protected:
	bool m_bRender = true;
	bool m_bDoAudio = true;
};

} // namespace Toshi
