#include "shell/Shell.h"

#include "shell/Audio.h"
#include "shell/BgfxCallback.h"
#include "shell/FFmpeg.h"
#include "shell/GameData.h"
#include "shell/GameImport.h"
#include "shell/ImGuiRenderer.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"

#include <SDL3/SDL.h>
#include <atomic>
#include <bgfx/bgfx.h>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <memory>
#include <string>
#include <thread>
#include <tracy/Tracy.hpp>

namespace jpog::shell
{

namespace
{

constexpr bgfx::ViewId kSceneView = 0;
constexpr bgfx::ViewId kImGuiView = 255;

struct RendererName
{
	const char* name;
	bgfx::RendererType::Enum type;
};

constexpr RendererName kRenderers[] = {
    {"d3d11", bgfx::RendererType::Direct3D11}, {"d3d12", bgfx::RendererType::Direct3D12},
    {"vulkan", bgfx::RendererType::Vulkan},    {"opengl", bgfx::RendererType::OpenGL},
    {"metal", bgfx::RendererType::Metal},      {"noop", bgfx::RendererType::Noop},
};

bool ParseRenderer(const std::string& name, bgfx::RendererType::Enum& type)
{
	for (const RendererName& renderer : kRenderers)
		if (name == renderer.name)
		{
			type = renderer.type;
			return true;
		}
	return false;
}

// The platform default is each platform's current API: Direct3D 12 on Windows, Metal on macOS,
// Vulkan on Linux. Where it fails to start, bgfx falls back to the next renderer it supports
// (bgfx::Init::fallback), such as Direct3D 11 or OpenGL.
bgfx::RendererType::Enum DefaultRenderer()
{
#if defined(_WIN32)
	return bgfx::RendererType::Direct3D12;
#elif defined(__APPLE__)
	return bgfx::RendererType::Metal;
#else
	return bgfx::RendererType::Vulkan;
#endif
}

// The native window for bgfx's main swap chain. On macOS a Metal view's layer, which `metalView`
// keeps alive.
bool GetNativeWindow(SDL_Window* window, bgfx::Init& init, SDL_MetalView& metalView)
{
	bgfx::SwapChain& data = init.swapChain;
	const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
#if defined(_WIN32)
	(void)metalView;
	data.nwh = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#elif defined(__APPLE__)
	(void)properties;
	metalView = SDL_Metal_CreateView(window);
	data.nwh = metalView != nullptr ? SDL_Metal_GetLayer(metalView) : nullptr;
#else
	(void)metalView;
	const char* driver = SDL_GetCurrentVideoDriver();
	if (driver != nullptr && SDL_strcmp(driver, "wayland") == 0)
	{
		data.ndt = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
		data.nwh = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
		init.platformData.type = bgfx::NativeWindowHandleType::Wayland;
	}
	else
	{
		data.ndt = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
		// bgfx takes the X11 window ID (an integer) in its pointer field.
		const auto id =
		    static_cast<std::uintptr_t>(SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
		data.nwh = reinterpret_cast<void*>(id);
	}
#endif
	return data.nwh != nullptr;
}

// The user folder for this program, created if needed (%APPDATA%\jpog on Windows); "" on failure.
std::string UserFolder()
{
	char* path = SDL_GetPrefPath(nullptr, "jpog");
	const std::string folder = path != nullptr ? path : "";
	SDL_free(path);
	return folder;
}

enum class GameSource
{
	None,
	Folder,
	DiscImage,
};

// Asks for the installed game or the ISO file with the system's picker. The answer can come from another
// thread, so it arrives as an event (type `answer`) with the path, or null if none was chosen, in data1
// (free it with SDL_free).
void AskForGame(SDL_Window* window, Uint32 answer, GameSource source)
{
	const auto callback = [](void* userData, const char* const* paths, int)
	{
		if (paths == nullptr)
			std::fprintf(stderr, "jpog: no file picker: %s\n", SDL_GetError());
		SDL_Event event{};
		event.type = static_cast<Uint32>(reinterpret_cast<std::uintptr_t>(userData));
		event.user.data1 = paths != nullptr && *paths != nullptr ? SDL_strdup(*paths) : nullptr;
		if (!SDL_PushEvent(&event))
			SDL_free(event.user.data1);
	};
	const SDL_PropertiesID properties = SDL_CreateProperties();
	SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window);
	const bool folder = source == GameSource::Folder;
	SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING,
	                      folder ? "Where is Jurassic Park: Operation Genesis installed?"
	                             : "Where is the image of your game disc?");
	// Must stay until the callback.
	static constexpr SDL_DialogFileFilter kFilters[] = {{"Disc image", "iso"}, {"All files", "*"}};
	if (!folder)
	{
		SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER,
		                       const_cast<SDL_DialogFileFilter*>(kFilters));
		SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, 2);
	}
	SDL_ShowFileDialogWithProperties(folder ? SDL_FILEDIALOG_OPENFOLDER : SDL_FILEDIALOG_OPENFILE, callback,
	                                 reinterpret_cast<void*>(static_cast<std::uintptr_t>(answer)), properties);
	SDL_DestroyProperties(properties);
}

// Unpacks a game disc in the background.
class ImportTask
{
public:
	~ImportTask() { Stop(); }

	bool IsRunning() const { return m_thread.joinable(); }
	int Percent() const { return m_progress.percent; }

	void Start(const std::string& disc, const std::string& folder)
	{
		m_progress.percent = 0;
		m_progress.cancel = false;
		m_done = false;
		m_thread = std::thread(
		    [this, disc, folder]
		    {
			    m_problem = ImportGame(disc, folder, m_progress);
			    m_done = true;
		    });
	}

	// True once, when the import has ended; `problem` is "" if it worked.
	bool Finish(std::string& problem)
	{
		if (!IsRunning() || !m_done)
			return false;
		m_thread.join();
		problem = m_problem;
		return true;
	}

	void Cancel() { m_progress.cancel = true; }

	void Stop()
	{
		Cancel();
		if (IsRunning())
			m_thread.join();
	}

private:
	std::thread m_thread;
	ImportProgress m_progress;
	std::atomic<bool> m_done = false;
	std::string m_problem;
};

struct DeveloperMenu
{
	bool visible = true;
	bool showDemo = false;
	std::string audio;
	std::string ffmpeg;
	std::string gameFolder;
	int gameSettings = 0;
	std::string gameMessage;
	bool askingForGame = false;
	bool changeGame = false;
};

void SetGameFolder(DeveloperMenu& menu, const std::string& folder)
{
	UseGameFolder(folder);
	menu.gameFolder = folder;
	menu.gameSettings = CountGameSettings();
	menu.gameMessage.clear();
	menu.changeGame = false;
	std::printf("jpog: game folder %s, %d settings\n", folder.c_str(), menu.gameSettings);
}

// The question where the game is, and the progress of an import. Returns what the user wants to choose.
GameSource DrawGameQuestion(DeveloperMenu& menu, ImportTask& import)
{
	GameSource source = GameSource::None;
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	if (ImGui::Begin("Jurassic Park: Operation Genesis", nullptr,
	                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove))
	{
		if (import.IsRunning())
		{
			ImGui::TextUnformatted("Unpacking the game's data from your disc...");
			ImGui::ProgressBar(static_cast<float>(import.Percent()) / 100.0f, ImVec2(360.0f, 0.0f));
			if (ImGui::Button("Cancel"))
				import.Cancel();
		}
		else
		{
			ImGui::TextUnformatted("jpog needs your own copy of the game. Where is it?");
			ImGui::BeginDisabled(menu.askingForGame);
			if (ImGui::Button("Game folder"))
				source = GameSource::Folder;
			ImGui::SameLine();
			if (ImGui::Button("Disc image (ISO)"))
				source = GameSource::DiscImage;
			if (!menu.gameFolder.empty())
			{
				ImGui::SameLine();
				if (ImGui::Button("Cancel"))
					menu.changeGame = false;
			}
			ImGui::EndDisabled();
			if (!menu.gameMessage.empty())
				ImGui::TextUnformatted(menu.gameMessage.c_str());
		}
	}
	ImGui::End();
	return source;
}

void DrawDeveloperMenu(DeveloperMenu& menu, Toshi::TKernelInterface& kernel, int width, int height)
{
	ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Developer (F1)", &menu.visible, ImGuiWindowFlags_AlwaysAutoResize))
	{
		const ImGuiIO& io = ImGui::GetIO();
		ImGui::TextUnformatted("jpog-decomp portable shell");
		ImGui::Separator();
		ImGui::Text("Renderer: %s", bgfx::getRendererName(bgfx::getRendererType()));
		ImGui::Text("Resolution: %d x %d", width, height);
		ImGui::Text("Frame: %.2f ms (%.0f FPS)", io.Framerate > 0.0f ? 1000.0f / io.Framerate : 0.0f,
		            static_cast<double>(io.Framerate));
		ImGui::Text("Kernel frames: %d", kernel.GetScheduler()->GetFrameCount());
		ImGui::Text("Audio: %s", menu.audio.c_str());
		ImGui::Text("FFmpeg: %s", menu.ffmpeg.c_str());
		if (menu.gameFolder.empty())
			ImGui::TextUnformatted("Game: not chosen (or start jpog with --data FOLDER or ISO)");
		else
			ImGui::Text("Game: %s (%d settings)", menu.gameFolder.c_str(), menu.gameSettings);
		if (!menu.gameFolder.empty() && ImGui::Button("Change the game"))
			menu.changeGame = true;
		ImGui::Checkbox("Dear ImGui demo", &menu.showDemo);
	}
	ImGui::End();
	if (menu.showDemo)
		ImGui::ShowDemoWindow(&menu.showDemo);
}

} // namespace

int Run(const Options& options)
{
	bgfx::RendererType::Enum rendererType = options.smoke ? bgfx::RendererType::Noop : DefaultRenderer();
	if (!options.renderer.empty() && !ParseRenderer(options.renderer, rendererType))
	{
		std::fprintf(stderr, "jpog: unknown renderer '%s'\n", options.renderer.c_str());
		return 2;
	}
	const bool headless = rendererType == bgfx::RendererType::Noop;
	const bool importDisc = !options.smoke && !HasGameData(options.data) && IsGameDisc(options.data);
	if (!options.data.empty() && !importDisc && !HasGameData(options.data))
	{
		std::fprintf(stderr,
		             "jpog: no game in '%s'; --data takes the folder of the installed game or the ISO of its disc%s\n",
		             options.data.c_str(), options.smoke ? " (with --smoke only the folder)" : "");
		return 2;
	}

	if (options.smoke)
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
	{
		std::fprintf(stderr, "jpog: SDL_Init failed: %s\n", SDL_GetError());
		return 1;
	}

	SDL_WindowFlags windowFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#if defined(__APPLE__)
	if (!headless)
		windowFlags |= SDL_WINDOW_METAL;
#endif
	SDL_Window* window = SDL_CreateWindow("Jurassic Park: Operation Genesis (jpog-decomp)", 1024, 768, windowFlags);
	if (window == nullptr)
	{
		std::fprintf(stderr, "jpog: SDL_CreateWindow failed: %s\n", SDL_GetError());
		SDL_Quit();
		return 1;
	}
	int width = 0;
	int height = 0;
	SDL_GetWindowSizeInPixels(window, &width, &height);

	// Render on this thread (bgfx's single-threaded mode).
	bgfx::renderFrame();
	bgfx::Init init;
	init.type = rendererType;
	init.swapChain.width = static_cast<std::uint32_t>(width);
	init.swapChain.height = static_cast<std::uint32_t>(height);
	init.reset = options.smoke ? BGFX_RESET_NONE : BGFX_RESET_VSYNC;
	BgfxCallback callback;
	init.callback = &callback;
	SDL_MetalView metalView = nullptr;
	if (!headless && !GetNativeWindow(window, init, metalView))
	{
		std::fprintf(stderr, "jpog: no native window handle for video driver '%s'\n", SDL_GetCurrentVideoDriver());
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}
	if (!bgfx::init(init))
	{
		std::fprintf(stderr, "jpog: bgfx could not start a renderer\n");
		if (metalView != nullptr)
			SDL_Metal_DestroyView(metalView);
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}
	bgfx::setViewClear(kSceneView, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x1e2a1eff, 1.0f, 0);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::GetIO().IniFilename = nullptr; // the menu layout is not saved
	ImGui::StyleColorsDark();
	ImGui_ImplSDL3_InitForOther(window);
	ImGuiRenderer imguiRenderer;
	if (!imguiRenderer.Init(kImGuiView))
		std::fprintf(stderr, "jpog: no ImGui shaders for %s; the developer menu is not drawn\n",
		             bgfx::getRendererName(bgfx::getRendererType()));

	auto kernel = std::make_unique<Toshi::TKernelInterface>(0, nullptr, false);

	DeveloperMenu menu;
	Audio audio;
	if (!audio.Init(options.smoke))
		std::fprintf(stderr, "jpog: no audio device; continuing without sound\n");
	menu.audio = audio.Describe();
	FFmpeg ffmpeg;
	const char* basePath = SDL_GetBasePath();
	ffmpeg.Load(basePath != nullptr ? basePath : "");
	menu.ffmpeg = ffmpeg.Describe();
	std::printf("jpog: renderer %s, %d x %d, audio: %s, FFmpeg: %s\n", bgfx::getRendererName(bgfx::getRendererType()),
	            width, height, menu.audio.c_str(), menu.ffmpeg.c_str());

	// Smoke runs neither read nor write the usual user folder, so they always behave the same.
	std::string userFolder;
	if (!options.user.empty())
		userFolder = std::filesystem::absolute(options.user).string() + "/"; // it is remembered
	else if (!options.smoke)
		userFolder = UserFolder();
	const std::string gameFolder = importDisc                                    ? std::string()
	                               : !options.data.empty() || userFolder.empty() ? options.data
	                                                                             : LoadGameFolder(userFolder);
	// Where a game disc is unpacked to.
	const std::string importFolder = userFolder + "game";
	const Uint32 gameFolderAnswer = SDL_RegisterEvents(1);
	if (!gameFolder.empty())
		SetGameFolder(menu, gameFolder);
	const auto useGame = [&](const std::string& folder)
	{
		SetGameFolder(menu, folder);
		if (userFolder.empty() || !SaveGameFolder(userFolder, folder))
			std::fprintf(stderr, "jpog: could not remember the game folder\n");
	};
	ImportTask import;
	const auto startImport = [&](const std::string& disc)
	{
		if (userFolder.empty())
		{
			menu.gameMessage = "There is no user folder to unpack the disc to";
			return;
		}
		menu.gameMessage.clear();
		std::printf("jpog: unpacking %s to %s\n", disc.c_str(), importFolder.c_str());
		import.Start(disc, importFolder);
	};
	if (importDisc)
		startImport(options.data);

	int frame = 0;
	bool running = true;
	while (running)
	{
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			ImGui_ImplSDL3_ProcessEvent(&event);
			if (event.type == SDL_EVENT_QUIT)
				running = false;
			else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
			{
				width = event.window.data1;
				height = event.window.data2;
				bgfx::SwapChain swapChain;
				swapChain.width = static_cast<std::uint32_t>(width);
				swapChain.height = static_cast<std::uint32_t>(height);
				// Headless runs have no main window to resize.
				bgfx::reset(init.reset, headless ? nullptr : &swapChain);
			}
			else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F1 && !event.key.repeat)
				menu.visible = !menu.visible;
			else if (event.type == gameFolderAnswer)
			{
				menu.askingForGame = false;
				const std::string path = event.user.data1 != nullptr ? static_cast<const char*>(event.user.data1) : "";
				SDL_free(event.user.data1);
				if (HasGameData(path))
					useGame(path);
				else if (!path.empty() && IsGameDisc(path))
					startImport(path);
				else if (!path.empty())
					menu.gameMessage = "No game in " + path;
			}
		}

		std::string problem;
		if (import.Finish(problem))
		{
			if (problem.empty())
				useGame(importFolder);
			else
			{
				menu.gameMessage = "Could not unpack the disc: " + problem;
				std::fprintf(stderr, "jpog: could not unpack the disc: %s\n", problem.c_str());
			}
		}

		kernel->Update();

		ImGui_ImplSDL3_NewFrame();
		ImGui::NewFrame();
		if (menu.visible)
			DrawDeveloperMenu(menu, *kernel, width, height);
		if (import.IsRunning() || menu.changeGame || (menu.gameFolder.empty() && !options.smoke))
		{
			const GameSource source = DrawGameQuestion(menu, import);
			if (source != GameSource::None)
			{
				menu.askingForGame = true;
				AskForGame(window, gameFolderAnswer, source);
			}
		}
		ImGui::Render();

		bgfx::setViewRect(kSceneView, 0, 0, static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height));
		bgfx::touch(kSceneView);
		imguiRenderer.Render(ImGui::GetDrawData());
		bgfx::frame();
		FrameMark;

		++frame;
		// Requested a few frames before the end: the image arrives once the frame is rendered.
		if (!options.screenshot.empty() && frame == (options.frames > 3 ? options.frames - 3 : 1))
			bgfx::requestScreenShot(BGFX_INVALID_HANDLE, options.screenshot.c_str());
		if (options.frames > 0 && frame >= options.frames)
			running = false;
	}

	import.Stop();
	audio.Shutdown();
	kernel.reset();
	imguiRenderer.Shutdown();
	ImGui_ImplSDL3_Shutdown();
	ImGui::DestroyContext();
	bgfx::shutdown();
	if (metalView != nullptr)
		SDL_Metal_DestroyView(metalView);
	SDL_DestroyWindow(window);
	SDL_Quit();
	const bool screenshotMissing = !options.screenshot.empty() && callback.Screenshots() == 0;
	if (!options.screenshot.empty())
		std::printf("jpog: %s %s\n", screenshotMissing ? "could not write" : "wrote", options.screenshot.c_str());
	if (options.smoke)
		std::printf("jpog: smoke run finished after %d frames\n", frame);
	return screenshotMissing ? 1 : 0;
}

} // namespace jpog::shell
