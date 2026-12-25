// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/interface/functions.h"

#include "common/fs.h"

#include <algorithm>
#include <memory>
#include <utility>

namespace reluva::zero {

namespace {

constexpr float kOpaque = 0.99f;   // an alpha above it is 1
constexpr int kDefaultHeight = 16; // of a font that isn't there
constexpr float kModelScale = 0.0045f;

// Adds functions that work on an object: the first value given, or without
// one the object being made.
class Adder {
public:
    Adder(ScriptHost &host, const InterfaceContext &context) : _host(host), _context(context) {}

    /** What the script gave after the object. */
    struct Call {
        const ScriptArgs &args;
        int first;

        float number(int i, float other = 0) const { return args.number(first + i, other); }
        bool isNumber(int i) const { return args.isNumber(first + i); }
        bool isTrue(int i) const { return args.isTrue(first + i); }
        std::string text(int i) const { return args.text(first + i); }
        std::u16string wideText(int i) const { return args.wideText(first + i); }
        int count() const { return args.count() - first; }
    };

    /** A function of every kind of object that is a T; for others it does nothing. */
    template<typename T, typename Function>
    void add(const char *name, Function function) {
        InterfaceScreens *screens = &_context.screens;
        _host.add(name, [screens, function](const ScriptArgs &args) -> ScriptResults {
            const bool given = args.kind(0) == ScriptValue::Kind::kObject;
            auto *object = given ? static_cast<InterfaceObject *>(args.object(0)) : screens->current();
            if (!object || (given && !screens->owns(object)))
                return {};
            T *target = dynamic_cast<T *>(object);
            return target ? function(*target, Call{args, given ? 1 : 0}) : ScriptResults();
        });
    }

    /** A function that starts an object, given its full name. */
    template<typename Make>
    void addMaker(const char *name, Make make) {
        InterfaceScreens *screens = &_context.screens;
        _host.add(name, [screens, make](const ScriptArgs &args) -> ScriptResults {
            screens->begin(make(), args.text(0));
            return {};
        });
    }

private:
    ScriptHost &_host;
    const InterfaceContext &_context;
};

using Call = Adder::Call;

uint8_t colorPart(const Call &call, int i) {
    return uint8_t(int(call.number(i, 255)));
}

InterfaceRect rectOf(const Call &call) {
    return {call.number(0), call.number(1), call.number(2), call.number(3)};
}

ScriptResults results(const InterfaceRect &rect) {
    return {rect.left, rect.top, rect.right, rect.bottom};
}

void addMakers(ScriptHost &host, Adder &adder, InterfaceScreens &screens) {
    adder.addMaker("ScriptCB_AddIFContainer", [] { return std::make_unique<InterfaceAnchor>(); });
    adder.addMaker("ScriptCB_AddIFText", [] { return std::make_unique<InterfaceText>(); });
    adder.addMaker("ScriptCB_AddIFFlashyText", [] { return std::make_unique<InterfaceFlashyText>(); });
    adder.addMaker("ScriptCB_AddIFImage", [] { return std::make_unique<InterfaceImage>(); });
    adder.addMaker("ScriptCB_AddIFMaskImage",
                   [] { return std::make_unique<InterfaceImage>(InterfaceKind::kMaskImage); });
    adder.addMaker("ScriptCB_AddIFModel", [] { return std::make_unique<InterfaceModel>(); });
    host.add("ScriptCB_AddIFScreen", [&screens](const ScriptArgs &args) -> ScriptResults {
        screens.begin(std::make_unique<InterfaceAnchor>(), args.text(0));
        screens.end();
        return {};
    });
    host.add("ScriptCB_EndIFObj", [&screens](const ScriptArgs &) -> ScriptResults {
        screens.end();
        return {};
    });
    host.add("ScriptCB_EndIFScreen", [](const ScriptArgs &) { return ScriptResults(); });
    host.add("ScriptCB_IFObj_GetCPointer", [&screens](const ScriptArgs &) -> ScriptResults {
        return {screens.current() ? ScriptValue::of(screens.current()) : ScriptValue()};
    });
    host.add("ScriptCB_IFObj_SetScreenPosition", [&screens](const ScriptArgs &args) -> ScriptResults {
        const bool given = args.kind(0) == ScriptValue::Kind::kObject && screens.owns(args.object(0));
        auto *anchor =
            given ? dynamic_cast<InterfaceAnchor *>(static_cast<InterfaceObject *>(args.object(0))) : screens.anchor();
        if (anchor && args.isNumber(given ? 1 : 0) && args.isNumber(given ? 2 : 1)) {
            anchor->screenX = args.number(given ? 1 : 0);
            anchor->screenY = args.number(given ? 2 : 1);
        }
        return {};
    });
    host.add("ScriptCB_IFObj_SetUseSafezone", [&screens](const ScriptArgs &args) -> ScriptResults {
        if (InterfaceAnchor *anchor = screens.anchor())
            anchor->safeZone = args.number(0) != 0;
        return {};
    });
}

void addPlaces(Adder &adder, InterfaceScreens &screens) {
    adder.add<InterfaceObject>("ScriptCB_IFObj_SetPos", [](InterfaceObject &object, const Call &call) {
        if (call.isNumber(2))
            object.setPosition(call.number(0), call.number(1), call.number(2));
        else
            object.setPosition(call.number(0), call.number(1));
        return ScriptResults();
    });
    adder.add<InterfaceObject>("ScriptCB_IFObj_GetPos", [](InterfaceObject &object, const Call &) {
        return ScriptResults{object.matrix[12], object.matrix[13], object.matrix[14]};
    });
    adder.add<InterfaceObject>("ScriptCB_IFObj_SetRotation", [](InterfaceObject &object, const Call &call) {
        object.rotate(call.number(0), call.number(1), call.number(2));
        return ScriptResults();
    });
    adder.add<InterfaceObject>("ScriptCB_IFObj_SetZOrder", [&screens](InterfaceObject &object, const Call &call) {
        if (!call.isNumber(0))
            return ScriptResults();
        const auto order = uint8_t(int(call.number(0)));
        object.setOrder(order);
        // While it's being made, the container it's in goes with it.
        if (&object == screens.current() && screens.anchor() && screens.anchor() != &object)
            screens.anchor()->setOrder(order);
        return ScriptResults();
    });
    adder.add<InterfaceObject>("ScriptCB_IFObj_GetZOrder",
                               [](InterfaceObject &object, const Call &) { return ScriptResults{int(object.order)}; });
}

void addLooks(Adder &adder) {
    adder.add<InterfaceObject>("ScriptCB_IFObj_SetVis", [](InterfaceObject &object, const Call &call) {
        object.visible = call.isTrue(0);
        return ScriptResults();
    });
    adder.add<InterfaceObject>("ScriptCB_IFObj_GetVis",
                               [](InterfaceObject &object, const Call &) { return ScriptResults{object.visible}; });
    adder.add<InterfaceObject>("ScriptCB_IFObj_SetAlpha", [](InterfaceObject &object, const Call &call) {
        const float alpha = call.number(0);
        object.color[3] = alpha > kOpaque ? uint8_t(255) : uint8_t(int(alpha * 255));
        return ScriptResults();
    });
    adder.add<InterfaceObject>("ScriptCB_IFObj_GetAlpha", [](InterfaceObject &object, const Call &) {
        return ScriptResults{int(object.color[3])};
    });
    adder.add<InterfaceObject>("ScriptCB_IFObj_SetColor", [](InterfaceObject &object, const Call &call) {
        for (int i = 0; i < 3; ++i)
            object.color[size_t(i)] = colorPart(call, i);
        return ScriptResults();
    });
    adder.add<InterfaceObject>("ScriptCB_IFObj_GetColor", [](InterfaceObject &object, const Call &) {
        return ScriptResults{int(object.color[0]), int(object.color[1]), int(object.color[2])};
    });
}

void addHotSpots(Adder &adder, const InterfaceContext &context) {
    adder.add<InterfaceObject>("ScriptCB_IFObj_CreateHotSpot", [](InterfaceObject &object, const Call &call) {
        if (call.count() >= 4) {
            object.hotSpot = rectOf(call);
        } else if (call.count() >= 2) {
            object.hotSpot = InterfaceRect{0, 0, call.number(0), call.number(1)};
        } else {
            const float border = call.number(0);
            InterfaceRect rect = object.displayRect();
            rect = {rect.left + border, rect.top + border, rect.right - border, rect.bottom - border};
            object.hotSpot = rect;
        }
        return ScriptResults();
    });
    adder.add<InterfaceObject>("ScriptCB_IFObj_RemoveHotSpot", [](InterfaceObject &object, const Call &) {
        object.hotSpot.reset();
        return ScriptResults();
    });
    const auto over = [width = context.width, height = context.height](const InterfaceObject &object, float x,
                                                                       float y) -> ScriptResults {
        const auto at = object.hotSpot ? onPlane(object, x, y, width, height) : std::nullopt;
        if (!at)
            return {ScriptValue(), 0, 0};
        const InterfaceRect &spot = *object.hotSpot;
        const auto [u, v] = *at;
        const bool within = u >= spot.left && u <= spot.right && v >= spot.top && v <= spot.bottom;
        const float wide = spot.right - spot.left;
        const float high = spot.bottom - spot.top;
        return {within, wide != 0 ? (u - spot.left) / wide : 0.0f, high != 0 ? (v - spot.top) / high : 0.0f};
    };
    adder.add<InterfaceObject>("ScriptCB_IFObj_MouseOver", [over](InterfaceObject &object, const Call &call) {
        return over(object, call.number(0), call.number(1));
    });
    InterfaceScreens *screens = &context.screens;
    adder.add<InterfaceObject>("ScriptCB_IFObj_TestHotSpot", [over, screens](InterfaceObject &object, const Call &) {
        const std::array<int, 2> mouse = screens->mouse();
        return ScriptResults{over(object, float(mouse[0]), float(mouse[1])).front()};
    });
}

void addTexts(Adder &adder, const InterfaceContext &context) {
    adder.add<InterfaceText>("ScriptCB_IFText_SetString",
                             [localize = context.localize](InterfaceText &text, const Call &call) {
                                 text.text = localize(call.text(0));
                                 return ScriptResults();
                             });
    adder.add<InterfaceText>("ScriptCB_IFText_SetUString", [](InterfaceText &text, const Call &call) {
        text.text = call.wideText(0);
        return ScriptResults();
    });
    InterfaceFonts *fonts = &context.fonts;
    adder.add<InterfaceText>("ScriptCB_IFText_SetFont", [fonts](InterfaceText &text, const Call &call) {
        text.font = fonts->find(call.text(0));
        return ScriptResults();
    });
    adder.add<InterfaceText>("ScriptCB_IFText_SetTextBox", [](InterfaceText &text, const Call &call) {
        text.boxWidth = std::max(0, int(call.number(0)));
        text.boxHeight = std::max(0, int(call.number(1)));
        return ScriptResults();
    });
    adder.add<InterfaceText>("ScriptCB_IFText_SetJustify", [](InterfaceText &text, const Call &call) {
        const std::string across = fs::toLower(call.text(0));
        const std::string down = fs::toLower(call.text(1));
        text.across = across == "hcenter" ? InterfaceText::Across::kCentre
                      : across == "right" ? InterfaceText::Across::kRight
                                          : InterfaceText::Across::kLeft;
        text.down = down == "vcenter"  ? InterfaceText::Down::kCentre
                    : down == "bottom" ? InterfaceText::Down::kBottom
                                       : InterfaceText::Down::kTop;
        return ScriptResults();
    });
    adder.add<InterfaceText>("ScriptCB_IFText_SetTextBreak", [](InterfaceText &text, const Call &call) {
        using Break = InterfaceText::Break;
        const std::string how = fs::toLower(call.text(0));
        text.breaks = how == "none"            ? Break::kNone
                      : how == "none_reformat" ? Break::kNoneReformat
                      : how == "word_reformat" ? Break::kWordReformat
                                               : Break::kWord;
        return ScriptResults();
    });
    adder.add<InterfaceText>("ScriptCB_IFText_SetTextScale", [](InterfaceText &text, const Call &call) {
        text.scaleX = call.number(0, 1);
        text.scaleY = call.number(1, 1);
        return ScriptResults();
    });
    adder.add<InterfaceText>("ScriptCB_IFText_SetTextStyle", [](InterfaceText &text, const Call &call) {
        const std::string style = fs::toLower(call.text(0));
        if (style == "normal")
            text.style = InterfaceText::Style::kNormal;
        else if (style == "shadow" || style == "glow" || style == "big_glow")
            text.style = InterfaceText::Style::kGlow;
        else if (style == "selected")
            text.style = InterfaceText::Style::kSelected;
        return ScriptResults();
    });
    adder.add<InterfaceText>("ScriptCB_IFText_SetLeading", [](InterfaceText &text, const Call &call) {
        text.leading = int(call.number(0));
        return ScriptResults();
    });
    adder.add<InterfaceText>("ScriptCB_IFText_SetIntercharacterSpacing", [](InterfaceText &text, const Call &call) {
        text.spacing = int(call.number(0));
        return ScriptResults();
    });
    adder.add<InterfaceText>("ScriptCB_IFText_GetTextExtent",
                             [](InterfaceText &text, const Call &) { return ScriptResults{text.extent()}; });
    adder.add<InterfaceText>("ScriptCB_IFText_GetDisplayRect",
                             [](InterfaceText &text, const Call &) { return results(text.displayRect()); });
}

void addFlashyTexts(Adder &adder) {
    adder.add<InterfaceFlashyText>("ScriptCB_IFFlashyText_Setup", [](InterfaceFlashyText &text, const Call &call) {
        text.startDelay = call.number(0);
        text.flipped = call.isTrue(1);
        text.width = int(call.number(2));
        text.mirrored = call.isTrue(3);
        text.tail = int(call.number(4));
        return ScriptResults();
    });
    adder.add<InterfaceFlashyText>("ScriptCB_IFFlashyText_SetTextColor",
                                   [](InterfaceFlashyText &text, const Call &call) {
                                       for (int i = 0; i < 3; ++i)
                                           text.textColor[size_t(i)] = colorPart(call, i);
                                       return ScriptResults();
                                   });
    adder.add<InterfaceFlashyText>("ScriptCB_IFFlashyText_SetBackground",
                                   [](InterfaceFlashyText &text, const Call &call) {
                                       text.background = !call.text(0).empty();
                                       if (text.background) {
                                           text.left = call.text(0);
                                           text.middle = call.text(1);
                                           text.right = call.text(2);
                                       }
                                       return ScriptResults();
                                   });
    adder.add<InterfaceFlashyText>("ScriptCB_IFFlashyText_SetBackgroundSize",
                                   [](InterfaceFlashyText &text, const Call &call) {
                                       constexpr std::array<int, 4> kAdded{-2, 1, 4, 3};
                                       for (int i = 0; i < 4; ++i)
                                           text.margins[size_t(i)] = int8_t(int(call.number(i)) + kAdded[size_t(i)]);
                                       return ScriptResults();
                                   });
    adder.add<InterfaceFlashyText>("ScriptCB_IFFlashyText_SetBackgroundRightJustify",
                                   [](InterfaceFlashyText &text, const Call &call) {
                                       text.rightJustified = call.isTrue(0);
                                       return ScriptResults();
                                   });
    adder.add<InterfaceFlashyText>("ScriptCB_IFFlashyText_StartFlashiness",
                                   [](InterfaceFlashyText &text, const Call &) {
                                       text.start();
                                       return ScriptResults();
                                   });
}

void addPictures(Adder &adder) {
    adder.add<InterfaceImage>("ScriptCB_IFImage_SetTexture", [](InterfaceImage &image, const Call &call) {
        image.texture = call.text(0);
        return ScriptResults();
    });
    adder.add<InterfaceImage>("ScriptCB_IFImage_SetRect", [](InterfaceImage &image, const Call &call) {
        image.rect = rectOf(call);
        return ScriptResults();
    });
    adder.add<InterfaceImage>("ScriptCB_IFImage_GetRect",
                              [](InterfaceImage &image, const Call &) { return results(image.rect); });
    adder.add<InterfaceImage>("ScriptCB_IFImage_SetTexCoords", [](InterfaceImage &image, const Call &call) {
        image.part = rectOf(call);
        image.turned = call.isTrue(4);
        return ScriptResults();
    });
    adder.add<InterfaceImage>("ScriptCB_IFImage_GetTexCoords",
                              [](InterfaceImage &image, const Call &) { return results(image.part); });
    adder.add<InterfaceImage>("ScriptCB_IFMaskImage_SetMaskTexture", [](InterfaceImage &image, const Call &call) {
        if (image.kind == InterfaceKind::kMaskImage)
            image.mask = call.text(0);
        return ScriptResults();
    });
}

void addModels(Adder &adder) {
    adder.add<InterfaceModel>("ScriptCB_IFModel_SetModel", [](InterfaceModel &model, const Call &call) {
        model.model = call.text(0);
        return ScriptResults();
    });
    // The scale is a depth too: the last of the two set stays (0x422520).
    adder.add<InterfaceModel>("ScriptCB_IFModel_SetScale", [](InterfaceModel &model, const Call &call) {
        const float scale = call.number(0);
        if (scale > 0)
            model.depth = kModelScale / scale;
        return ScriptResults();
    });
    adder.add<InterfaceModel>("ScriptCB_IFModel_SetDepth", [](InterfaceModel &model, const Call &call) {
        model.depth = call.number(0);
        return ScriptResults();
    });
    adder.add<InterfaceModel>("ScriptCB_IFModel_SetOmegaY", [](InterfaceModel &model, const Call &call) {
        model.speed = call.number(0);
        return ScriptResults();
    });
    adder.add<InterfaceModel>("ScriptCB_IFModel_SetLighting", [](InterfaceModel &model, const Call &call) {
        model.lit = call.isTrue(0);
        return ScriptResults();
    });
}

void addScreens(ScriptHost &host, InterfaceScreens &screens) {
    host.add("ScriptCB_SetIFScreen", [&screens](const ScriptArgs &args) -> ScriptResults {
        screens.set(args.text(0));
        return {};
    });
    host.add("ScriptCB_PushScreen", [&screens](const ScriptArgs &args) -> ScriptResults {
        screens.push(args.text(0));
        return {};
    });
    host.add("ScriptCB_PopScreen", [&screens](const ScriptArgs &args) -> ScriptResults {
        screens.pop(args.text(0));
        return {};
    });
    host.add("ScriptCB_OpenPopup", [&screens](const ScriptArgs &args) -> ScriptResults {
        screens.openPopup(args.text(0));
        return {};
    });
    host.add("ScriptCB_ClosePopup", [&screens](const ScriptArgs &) -> ScriptResults {
        screens.closePopup();
        return {};
    });
    host.add("ScriptCB_IsPopupOpen",
             [&screens](const ScriptArgs &) -> ScriptResults { return {!screens.popup().empty()}; });
    host.add("ScriptCB_OpenErrorBox", [&screens](const ScriptArgs &args) -> ScriptResults {
        screens.openError(int(args.number(0)), args.wideText(1));
        return {};
    });
    host.add("ScriptCB_CloseErrorBox", [&screens](const ScriptArgs &) -> ScriptResults {
        screens.closeError();
        return {};
    });
    host.add("ScriptCB_IsErrorBoxOpen",
             [&screens](const ScriptArgs &) -> ScriptResults { return {!screens.error().empty()}; });
    host.add("ScriptCB_SetIgnoreInputs", [&screens](const ScriptArgs &args) -> ScriptResults {
        screens.ignoreInput(int(args.number(0)));
        return {};
    });
    host.add("ScriptCB_ReadAllControllers", [&screens](const ScriptArgs &args) -> ScriptResults {
        screens.tellPlayer(args.isTrue(0));
        return {};
    });
}

} // namespace

void addInterfaceFunctions(ScriptHost &host, const InterfaceContext &context) {
    Adder adder(host, context);
    addMakers(host, adder, context.screens);
    addPlaces(adder, context.screens);
    addLooks(adder);
    addHotSpots(adder, context);
    addTexts(adder, context);
    addFlashyTexts(adder);
    addPictures(adder);
    addModels(adder);
    addScreens(host, context.screens);
    host.add("ScriptCB_GetFontHeight", [fonts = &context.fonts](const ScriptArgs &args) -> ScriptResults {
        const Font *font = fonts->find(args.text(0));
        return {font ? font->lineHeight : kDefaultHeight};
    });
    // The whole screen, and what a television shows of it: on the PC, the same.
    const float width = context.width;
    const float height = context.height;
    host.add("ScriptCB_GetScreenInfo",
             [width, height](const ScriptArgs &) -> ScriptResults { return {width, height, 1, 1}; });
    host.add("ScriptCB_GetSafeScreenInfo",
             [width, height](const ScriptArgs &) -> ScriptResults { return {width, height, 1}; });
}

} // namespace reluva::zero
