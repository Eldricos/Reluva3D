// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/profile.h"

#include "engines/tgb/interface/interface.h"

#include <algorithm>
#include <cstddef>

namespace reluva::tgb {

namespace {

const char *const kDefault = "GuiDefaultProfile";

// The program's own names for some of the places among a profile's colours.
void addFontColour(Fields &fields, std::string_view name, size_t place) {
    fields.add(name, {[place](const Object &object, std::string_view) {
                          return colourText(static_cast<const Profile &>(object).fontColours[place]);
                      },
                      [place](Object &object, std::string_view, const std::string &value) {
                          Colour &colour = static_cast<Profile &>(object).fontColours[place];
                          colour = textColour(value, colour);
                      }});
}

size_t placeAt(std::string_view index) {
    return size_t(std::clamp(textInteger(index), 0, int32_t(TextColours().size()) - 1));
}

} // namespace

Profile::Profile(Name className, const Fields &fields, Interface &interface)
    : FieldObject(className, fields), _interface(interface) {
    fontColours[kTextOver] = {32, 100, 100, 255};
    fontColours[kTextSelected] = {200, 200, 200, 255};
    // A new one starts as the default is, once there is one, but for its
    // sounds, `mouseOverSelected` and `profileForChildren`.
    const auto *const model = dynamic_cast<const Profile *>(interface.machine().objects().find(kDefault));
    if (!model)
        return;
    tab = model->tab;
    takesKeys = model->takesKeys;
    isModal = model->isModal;
    isOpaque = model->isOpaque;
    fill = model->fill;
    fillOver = model->fillOver;
    fillOff = model->fillOff;
    border = model->border;
    borderThickness = model->borderThickness;
    borderColour = model->borderColour;
    borderColourOver = model->borderColourOver;
    borderColourOff = model->borderColourOff;
    fontName = model->fontName;
    fontSize = model->fontSize;
    fontColours = model->fontColours;
    justify = model->justify;
    textOffset = model->textOffset;
    cursorColour = model->cursorColour;
    fitsWidth = model->fitsWidth;
    fitsHeight = model->fitsHeight;
    returnIsTab = model->returnIsTab;
    numbersOnly = model->numbersOnly;
    charset = model->charset;
    bitmap = model->bitmap;
}

void Profile::describe(Fields &fields) {
    fields.add("tab", &Profile::tab);
    fields.add("canKeyFocus", &Profile::takesKeys);
    fields.add("mouseOverSelected", &Profile::overIsSelected);
    fields.add("Modal", &Profile::isModal);
    fields.add("opaque", &Profile::isOpaque);
    fields.add("fillColor", &Profile::fill);
    fields.add("fillColorHL", &Profile::fillOver);
    fields.add("fillColorNA", &Profile::fillOff);
    fields.add("border", &Profile::border);
    fields.add("borderThickness", &Profile::borderThickness);
    fields.add("borderColor", &Profile::borderColour);
    fields.add("borderColorHL", &Profile::borderColourOver);
    fields.add("borderColorNA", &Profile::borderColourOff);
    fields.add("cursorColor", &Profile::cursorColour);
    fields.add("fontType", &Profile::fontName);
    fields.add("fontSize", &Profile::fontSize);
    fields.add("fontCharset", &Profile::charset);
    fields.add("fontColors", {[](const Object &object, std::string_view index) {
                                  return colourText(static_cast<const Profile &>(object).fontColours[placeAt(index)]);
                              },
                              [](Object &object, std::string_view index, const std::string &value) {
                                  Colour &colour = static_cast<Profile &>(object).fontColours[placeAt(index)];
                                  colour = textColour(value, colour);
                              },
                              int(TextColours().size())});
    addFontColour(fields, "fontColor", kText);
    addFontColour(fields, "fontColorHL", kTextOver);
    addFontColour(fields, "fontColorNA", kTextOff);
    addFontColour(fields, "fontColorSEL", kTextSelected);
    addFontColour(fields, "fontColorLink", kLink);
    addFontColour(fields, "fontColorLinkHL", kLinkOver);
    fields.add("justify", &Profile::justify, {"left", "right", "center"});
    fields.add("textOffset", &Profile::textOffset);
    fields.add("autoSizeWidth", &Profile::fitsWidth);
    fields.add("autoSizeHeight", &Profile::fitsHeight);
    fields.add("returnTab", &Profile::returnIsTab);
    fields.add("numbersOnly", &Profile::numbersOnly);
    fields.add("bitmap", &Profile::bitmap);
    fields.add("soundButtonDown", &Profile::soundDown);
    fields.add("soundButtonOver", &Profile::soundOver);
    fields.add("profileForChildren", &Profile::profileForChildren);
}

const Font *Profile::font() const {
    return _interface.resources().font(fontName, fontSize);
}

std::shared_ptr<const image::Image> Profile::theme() const {
    return _interface.resources().picture(bitmap.path);
}

const std::vector<Rect> &Profile::themeParts() const {
    if (_partsOf != bitmap.path) {
        const std::shared_ptr<const image::Image> picture = theme();
        _parts = picture ? pictureParts(*picture) : std::vector<Rect>();
        _partsOf = bitmap.path;
    }
    return _parts;
}

void PointerObject::describe(Fields &fields) {
    fields.add("hotSpot", &PointerObject::hotSpot);
    fields.add("bitmapName", &PointerObject::bitmap);
    fields.add("renderOffset", {[](const Object &object, std::string_view) {
                                    const float *const offset = static_cast<const PointerObject &>(object).renderOffset;
                                    return fixedText(double(offset[0]), 3) + " " + fixedText(double(offset[1]), 3);
                                },
                                [](Object &object, std::string_view, const std::string &value) {
                                    float *const offset = static_cast<PointerObject &>(object).renderOffset;
                                    offset[0] = textNumber(value);
                                    const size_t space = value.find(' ');
                                    offset[1] = space == std::string::npos ? 0 : textNumber(value.substr(space + 1));
                                }});
}

} // namespace reluva::tgb
