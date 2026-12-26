// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/text_letters.h"

#include "common/archive.h"
#include "common/translation_files.h"

namespace reluva {

TextLetters::TextLetters(std::shared_ptr<const BitmapLetters> letters, text::CodePage textCodePage,
                         std::shared_ptr<const MadeLetters> made)
    : _letters(std::move(letters)), _codePage(textCodePage), _made(std::move(made)) {
}

namespace {
// What codePageCodePoint gives a byte its code page has no letter for.
constexpr uint32_t kNoLetter = 0xFFFD;
} // namespace

const BitmapGlyph *TextLetters::glyph(uint8_t byte) const {
    const uint32_t c = letter(byte);
    if (_letters)
        if (const BitmapGlyph *own = _letters->glyph(c))
            return own;
    // A byte the code page has no letter for is never in the text: no use making its glyph.
    return _made && c != kNoLetter ? _made->glyph(c) : nullptr;
}

bool TextLetters::made(uint8_t byte) const {
    const uint32_t c = letter(byte);
    return (!_letters || !_letters->has(c)) && _made && c != kNoLetter && _made->glyph(c);
}

std::shared_ptr<const MadeLetters> madeLettersFor(std::shared_ptr<ttf::Font> font, const BitmapLetters &letters) {
    if (!font)
        return nullptr;
    const auto measure = measureBitmapFont([&letters](uint32_t c) { return letters.glyph(c); }, letters.clear());
    if (!measure)
        return nullptr;
    return std::make_shared<MadeLetters>(std::move(font), *measure);
}

TextLetters FontLettering::textLetters(std::shared_ptr<const BitmapLetters> letters) const {
    std::shared_ptr<const MadeLetters> forFont = letters ? madeLettersFor(made, *letters) : nullptr;
    return TextLetters(std::move(letters), text, std::move(forFont));
}

FontLettering fontLettering(const TranslationLettering &lettering, std::shared_ptr<ttf::Font> made,
                            std::string_view file) {
    return {lettering.codePage(), lettering.fontCodePage(file), std::move(made)};
}

Error lettersFont(const TranslationAdapter &adapter, std::shared_ptr<ttf::Font> &out) {
    out.reset();
    return adapter.pack() ? packLettersFont(*adapter.pack(), out) : Error::success();
}

std::function<bool(uint32_t)> translationFontLetters(const TranslationAdapter &adapter,
                                                     std::shared_ptr<const BitmapLetters> letters,
                                                     std::shared_ptr<ttf::Font> made) {
    std::shared_ptr<const MadeLetters> forFont = letters ? madeLettersFor(std::move(made), *letters) : nullptr;
    return [letters = std::move(letters), forFont = std::move(forFont), codePage = adapter.codePage()](uint32_t c) {
        return text::codePageHas(codePage, c) && ((letters && letters->has(c)) || (forFont && forFont->glyph(c)));
    };
}

} // namespace reluva
