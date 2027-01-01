// Scripted scenes: hotd --scene <mod folder> --render (game/scene_cli.h)
#include "game/scene_cli.h"

#include "game/subtitles.h"
#include "render/gl.h"
#include "render/gl_backend.h"
#include "util/png.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace hotd::game {

int sceneCli(const SceneCliArgs& a)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) { std::fprintf(stderr, "scene: SDL_Init: %s\n", SDL_GetError()); return 1; }
    gl::contextAttributes();
    gl::prepareWindow(a.renderer);
    SDL_Window* win = SDL_CreateWindow("hotd --scene", a.width, a.height, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    std::string err = win ? std::string() : std::string(SDL_GetError());
    SDL_GLContext ctx = win ? gl::createContext(win, a.renderer, err) : nullptr;
    if (!ctx) { std::fprintf(stderr, "scene: no context: %s\n", err.c_str()); return 1; }
    const int w = a.width, h = a.height;
    gl::GLuint fbo = 0, color = 0, depth = 0;
    gl::GenFramebuffers(1, &fbo);
    gl::BindFramebuffer(gl::FRAMEBUFFER, fbo);
    gl::GenTextures(1, &color);
    gl::BindTexture(gl::TEXTURE_2D, color);
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, w, h, 0, gl::RGBA, gl::UNSIGNED_BYTE, nullptr);
    gl::FramebufferTexture2D(gl::FRAMEBUFFER, gl::COLOR_ATTACHMENT0, gl::TEXTURE_2D, color, 0);
    gl::GenRenderbuffers(1, &depth);
    gl::BindRenderbuffer(gl::RENDERBUFFER, depth);
    gl::RenderbufferStorage(gl::RENDERBUFFER, gl::DEPTH_COMPONENT24, w, h);
    gl::FramebufferRenderbuffer(gl::FRAMEBUFFER, gl::DEPTH_ATTACHMENT, gl::RENDERBUFFER, depth);
    if (gl::CheckFramebufferStatus(gl::FRAMEBUFFER) != gl::FRAMEBUFFER_COMPLETE) { std::fprintf(stderr, "scene: framebuffer incomplete\n"); return 1; }
    int rc = 0;
    if (!a.subtitleFont.empty()) subs::setModFont(a.subtitleFont);
    {
        ScenePlayer player;
        if (!player.open(a.modDir, a.options, err)) {
            std::fprintf(stderr, "scene: %s: %s\n", a.modDir.c_str(), err.c_str());
            rc = 1;
        } else {
            for (const std::string& n : player.notes()) std::printf("scene: note: %s\n", n.c_str());
            std::printf("scene: %s: %d frames, %zu pieces, %zu cameras, %zu actors, %zu sounds\n", player.script().name.c_str(),
                        player.length(), player.script().pieces.size(), player.script().cameras.size(), player.script().actors.size(),
                        player.script().sounds.size());
            std::error_code ec;
            std::filesystem::create_directories(a.shotDir, ec);
            const uint64_t last = a.shotAt.empty() ? 0 : *std::max_element(a.shotAt.begin(), a.shotAt.end());
            std::vector<uint8_t> rgb(size_t(w) * size_t(h) * 3), rows(rgb.size());
            for (uint64_t f = 0; f <= last && !player.done(); ++f) {
                if (std::find(a.shotAt.begin(), a.shotAt.end(), f) != a.shotAt.end()) {
                    gl::BindFramebuffer(gl::FRAMEBUFFER, fbo);
                    player.draw(w, h);
                    gl::PixelStorei(gl::PACK_ALIGNMENT, 1);
                    gl::ReadPixels(0, 0, w, h, gl::RGB, gl::UNSIGNED_BYTE, rgb.data());
                    for (int y = 0; y < h; ++y)
                        std::copy_n(&rgb[size_t(h - 1 - y) * size_t(w) * 3], size_t(w) * 3, &rows[size_t(y) * size_t(w) * 3]);
                    const std::string file = (std::filesystem::path(a.shotDir) / ("scene_f" + std::to_string(f) + ".png")).string();
                    std::printf("scene: frame %llu -> %s\n", (unsigned long long)f, writePng(file, w, h, rows) ? file.c_str() : "(write failed)");
                }
                player.step();
            }
            player.close();
        }
    }
    gl::DeleteFramebuffers(1, &fbo);
    gl::DeleteTextures(1, &color);
    gl::DeleteRenderbuffers(1, &depth);
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}

} // namespace hotd::game
