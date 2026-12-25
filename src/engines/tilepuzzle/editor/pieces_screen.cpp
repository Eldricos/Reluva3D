// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/pieces_screen.h"

#include "engines/tilepuzzle/editor/dialogs.h"
#include "engines/tilepuzzle/editor/pieces.h"
#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/render/view.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

constexpr int kRowHeight = 16;
constexpr size_t kRows = 20;
constexpr Rect kList{40, 74, 270, 74 + int(kRows) * kRowHeight};
constexpr Rect kPicture{290, 74, kEditorWidth - 40, kList.bottom};

class PiecesScreen : public Dialog {
public:
    PiecesScreen(std::optional<Level> copied, std::function<void(const Level &)> picked)
        : _copied(std::move(copied)), _picked(std::move(picked)) {}

    void shown(Context &ctx) override { look(ctx); }

    void event(Context &ctx, const Event &ev) override {
        if (ev.type == EventType::kFocusGained) {
            look(ctx);
        } else if (ev.type == EventType::kMouseWheel) {
            _first = size_t(std::clamp(int(_first) - ev.wheelY, 0, std::max(0, int(_pieces.size()) - int(kRows))));
        } else if (clicked(ev) && kList.contains(ev.mouseX, ev.mouseY)) {
            const size_t at = _first + size_t((ev.mouseY - kList.top) / kRowHeight);
            if (at >= _pieces.size())
                return;
            pick(at);
            if (ev.clicks > 1)
                use(ctx);
        } else if (ev.type == EventType::kKeyDown) {
            key(ctx, ev);
        }
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        text::panel(out, {24, 24, out.w - 24, out.h - 24}, ega::kBlue, ega::kLightCyan);
        text::draw(out, 44, 40, "Pieces", ega::kYellow, 2);
        for (size_t i = _first; i < std::min(_pieces.size(), _first + kRows); ++i) {
            const int top = kList.top + int(i - _first) * kRowHeight;
            if (i == _at)
                draw::fillRect(out, kList.left, top, kList.width(), kRowHeight - 1, ega::kCyan);
            const Piece &p = _pieces[i];
            const std::string size =
                p.problem.empty() ? std::to_string(p.cells.width()) + " x " + std::to_string(p.cells.height()) : "!";
            const int right = kList.right - 6 - text::width(size);
            text::draw(out, right, top + 4, size,
                       !p.problem.empty() ? ega::kLightRed
                       : i == _at         ? ega::kWhite
                                          : ega::kGrey);
            text::draw(out, kList.left + 6, top + 4, text::fitted(p.name, right - kList.left - 16), ega::kWhite);
        }
        draw::fillRect(out, kPicture.left, kPicture.top, kPicture.width(), kPicture.height(), ega::kBlack);
        std::string message = _message;
        if (_pieces.empty()) {
            int y = kList.top + 4;
            for (const std::string &line : text::wrapped(
                     "None yet. Copy a piece of a level (C), then keep it here for the game's other levels.", 36))
                text::draw(out, kList.left + 6, std::exchange(y, y + text::kLineHeight), line, ega::kWhite);
        } else if (const Piece &p = _pieces[_at]; p.problem.empty()) {
            drawPiece(out, ctx.art, p.cells, kPicture);
        } else if (message.empty()) {
            message = p.problem;
        }
        text::draw(out, 44, out.h - 64, text::fitted(message, out.w - 88), ega::kLightRed);
        text::draw(out, 44, out.h - 46,
                   std::string(_pieces.empty() ? "" : "Enter: put it down   Del: delete   ") +
                       (_copied ? "K: keep what you copied   " : "") + "Esc: back",
                   ega::kLightGreen);
    }

private:
    struct Piece {
        std::string name;
        Level cells{1, 1};
        std::string problem; // why its file can't be read
    };

    void look(const Context &ctx) {
        const std::string was = _pieces.empty() ? std::string() : _pieces[_at].name;
        _pieces.clear();
        for (std::string &name : pieceNames(ctx.pack.folder)) {
            Piece p;
            p.name = std::move(name);
            if (Error err = loadPiece(ctx.pack.folder, p.name, p.cells))
                p.problem = "It can't be read: " + err.message;
            _pieces.push_back(std::move(p));
        }
        const std::string &wanted = _kept.empty() ? was : _kept;
        const auto at =
            std::find_if(_pieces.begin(), _pieces.end(), [&wanted](const Piece &p) { return p.name == wanted; });
        const size_t last = _pieces.empty() ? 0 : _pieces.size() - 1;
        show(at == _pieces.end() ? std::min(_at, last) : size_t(at - _pieces.begin()));
        _kept.clear();
    }

    void pick(size_t at) {
        show(at);
        _message.clear();
    }

    void show(size_t at) {
        _at = at;
        _first = std::clamp(_first, at < kRows ? 0 : at - kRows + 1, at);
    }

    void key(Context &ctx, const Event &ev) {
        if (ev.key == key::kUp && _at > 0)
            return pick(_at - 1);
        if (ev.key == key::kDown && _at + 1 < _pieces.size())
            return pick(_at + 1);
        // The rest do something once, however long they're held.
        if (ev.repeat)
            return;
        if (ev.key == key::kEscape)
            ctx.pop();
        else if (ev.key == key::kReturn || ev.key == key::kKpEnter)
            use(ctx);
        else if (ev.key == 'k')
            keep(ctx);
        else if ((ev.key == key::kDelete || ev.key == key::kBackspace) && !_pieces.empty())
            ctx.push(makeQuestion("Delete the piece \"" + _pieces[_at].name + "\"? It can't be brought back.",
                                  {"Leave It", "Delete It"},
                                  [this, name = _pieces[_at].name](Context &c, size_t answer) {
                                      if (answer != 1)
                                          return;
                                      const Error err = deletePiece(c.pack.folder, name);
                                      _message = err ? err.message : std::string();
                                  }));
    }

    void use(Context &ctx) {
        if (_pieces.empty() || !_pieces[_at].problem.empty())
            return;
        // Leaving takes this screen away, and what it holds.
        const auto picked = _picked;
        const Level piece = _pieces[_at].cells;
        ctx.pop();
        picked(piece);
    }

    void keep(Context &ctx) {
        if (!_copied) {
            _message = "There's nothing to keep yet: copy a piece of the level first (C).";
            return;
        }
        std::vector<Field> fields = {
            {"Name", "", "Its file has the name, too: pieces/<name>.txt in the game's folder."}};
        ctx.push(
            makeForm("Keep a piece", std::move(fields), [this](Context &c, const std::vector<Field> &f) -> std::string {
                const std::string &name = f[0].text;
                if (std::string problem = pieceNameProblem(name); !problem.empty())
                    return problem;
                if (hasPiece(c.pack.folder, name))
                    return "There's a piece of that name already.";
                if (Error err = savePiece(c.pack.folder, name, *_copied))
                    return "Not kept: " + err.message + ".";
                _kept = name;
                return {};
            }));
    }

    std::optional<Level> _copied;
    std::function<void(const Level &)> _picked;
    std::vector<Piece> _pieces;
    std::string _kept; // the one just written, to be picked once this is back
    std::string _message;
    size_t _at = 0;
    size_t _first = 0; // the first in view
};

} // namespace

std::unique_ptr<Screen> makePiecesScreen(std::optional<Level> copied, std::function<void(const Level &)> picked) {
    return std::make_unique<PiecesScreen>(std::move(copied), std::move(picked));
}

} // namespace reluva::tilepuzzle
