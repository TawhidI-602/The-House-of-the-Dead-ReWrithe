#include "render/shader_warm.h"

#include "render/gl.h"
#include "render/gl_backend.h"
#include "render/renderer.h"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace hotd::shaderwarm {

#ifdef _WIN32
namespace {
HANDLE gChild = nullptr;
uint64_t gSince = 0;
std::string gFile;
}
#endif

void start(const std::string& noteFile)
{
#ifdef _WIN32
    if (gl::isES() || gChild || std::getenv("HOTD_NO_SHADER_WARM")) return;
    auto text = [](gl::GLenum what) {
        const auto* s = reinterpret_cast<const char*>(gl::GetString(what));
        return std::string(s ? s : "");
    };
    const std::string now = text(gl::VENDOR) + "|" + text(gl::RENDERER) + "|" + text(gl::VERSION) + "|" + Renderer::programsKey();
    {
        std::ifstream f(noteFile, std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(f), {}) == now) {
            std::error_code ec;   // (the game before this one ended first: what its copy handed over)
            const std::filesystem::path left = std::filesystem::u8path(noteFile + ".bin");
            if (std::filesystem::exists(left, ec)) {
                Renderer::readPrograms(noteFile + ".bin");
                std::filesystem::remove(left, ec);
            }
            return;
        }
    }
    if (std::ofstream f(noteFile, std::ios::binary); !(f << now).flush()) return;   // (nowhere to note it: not at every start)
    wchar_t exe[MAX_PATH * 2];
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH * 2)) return;
    gFile = noteFile + ".bin";
    std::wstring file(size_t(MultiByteToWideChar(CP_UTF8, 0, gFile.c_str(), -1, nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, gFile.c_str(), -1, file.data(), int(file.size()));
    if (!file.empty()) file.pop_back();
    std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --warm-shaders \"" + file + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi)) return;
    CloseHandle(pi.hThread);
    gChild = pi.hProcess;
    gSince = SDL_GetTicks();
    SDL_Log("shaders: this PC's first start with this graphics driver: compiling them in the background");
#else
    (void)noteFile;
#endif
}

bool ready()
{
#ifdef _WIN32
    if (gChild && WaitForSingleObject(gChild, 0) != WAIT_OBJECT_0 && SDL_GetTicks() - gSince < 60000) return false;
    if (gChild) {
        SDL_Log("shaders: compiled after %llu ms", (unsigned long long)(SDL_GetTicks() - gSince));
        CloseHandle(gChild);
        gChild = nullptr;
        Renderer::readPrograms(gFile);
        std::error_code ec;
        std::filesystem::remove(std::filesystem::u8path(gFile), ec);   // (from the next start on the driver has them itself)
    }
#endif
    return true;
}

void wait()
{
    while (!ready()) SDL_Delay(10);
}

int child(const std::string& file)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    gl::contextAttributes();
    SDL_Window* w = SDL_CreateWindow("ReWrithe", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    std::string err;
    if (!w || !gl::createContext(w, gl::kBackendGL, err)) return 1;
    const bool ok = Renderer::writePrograms(file);
    SDL_Quit();
    return ok ? 0 : 1;
}

} // namespace hotd::shaderwarm
