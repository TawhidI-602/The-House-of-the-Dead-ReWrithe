// A mod's chapter cards (game/pack_cards.h) drawn while the game's chapter title card is up: black over the window, the
// mod's pictures moved over it, in the game's own card's time (kind 177: 180 frames, a skip after 60; its sounds).
#include "game/hud.h"

#include "assets/pc_loader.h"
#include "game/pack_cards.h"
#include "render/gl.h"
#include "render/gl_backend.h"
#include "util/png_read.h"

#include <algorithm>

namespace hotd::game {

using G = A::G;

void Hud::drawPackCard(const Runtime& rt, int ww, int wh)
{
    port::Mem& mem = rt.mem;
    const bool up = mem.mapped(G::evt_clrgfst_flags) && (mem.u32(G::evt_clrgfst_flags) & 0x20u) != 0;
    if (!up) {
        cardFrom_ = -1;
        return;
    }
    const packcards::Deck* deck = packcards::deck();
    const int chapter = mem.at<int8_t>(G::chapter);
    if (!deck || !packcards::has(*deck, chapter) || !hotd::pcSpanishTextures().empty())   // (the Spanish PC's own cards stay)
        return;
    const long long now = (long long)rt.frameCount;
    if (cardFrom_ < 0 || now < cardFrom_)
        cardFrom_ = now;
    if (cardGeneration_ != packcards::generation()) {
        for (auto& [file, t] : cardTex_)
            if (t.tex) gl::DeleteTextures(1, &t.tex);
        cardTex_.clear();
        cardGeneration_ = packcards::generation();
    }
    static const uint8_t kBlack[3] = {0, 0, 0};
    fillRect(kBlack, ww, wh, 0, wh);
    const float k = std::min(float(ww) / deck->w, float(wh) / deck->h);
    for (const packcards::Quad& q : packcards::at(*deck, chapter, rt.text_region() == 0, int(now - cardFrom_))) {
        auto it = cardTex_.find(q.pic->file);
        if (it == cardTex_.end()) {
            CardTex t;
            std::vector<uint8_t> px;
            std::string err;
            if (readPngRgba(q.pic->file, t.w, t.h, px, err)) {
                gl::GenTextures(1, &t.tex);
                gl::BindTexture(gl::TEXTURE_2D, t.tex);
                gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
                gl::texTag("chapter card");
                gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, t.w, t.h, 0, gl::RGBA, gl::UNSIGNED_BYTE, px.data());
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::LINEAR);
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::CLAMP_TO_EDGE);
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::CLAMP_TO_EDGE);
            }
            it = cardTex_.emplace(q.pic->file, t).first;
        }
        const CardTex& t = it->second;
        if (!t.tex)
            continue;
        const float w = float(t.w) * q.sx * k, h = float(t.h) * q.sy * k;
        const float x = float(ww) / 2.0f + (q.x - deck->w / 2.0f) * k - w / 2.0f;
        const float y = float(wh) / 2.0f + (q.y - deck->h / 2.0f) * k - h / 2.0f;   // (top, window rows)
        gl::Viewport(0, 0, ww, wh);
        gl::Disable(gl::DEPTH_TEST);
        gl::Enable(gl::BLEND);
        gl::BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);
        gl::UseProgram(program_);
        gl::Uniform4f(uRect_, -1.0f + 2.0f * x / float(ww), 1.0f - 2.0f * (y + h) / float(wh), 2.0f * w / float(ww),
                      2.0f * h / float(wh));
        gl::Uniform1f(uFaint_, 1.0f - q.a);
        gl::ActiveTexture(gl::TEXTURE0);
        gl::BindTexture(gl::TEXTURE_2D, t.tex);
        gl::BindVertexArray(vao_);
        gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
        gl::BindVertexArray(0);
        gl::Uniform1f(uFaint_, 0.0f);
    }
}

}   // namespace hotd::game
