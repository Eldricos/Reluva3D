// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// XML 1.0 documents read into a tree of elements, their attributes and
// their text, from the W3C's Recommendation. No DTD is read and nothing is
// validated against one. See docs/common/xml.md.

#include "common/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::xml {

/** An attribute, its value with references replaced and white space made spaces. */
struct Attribute {
    std::string name;
    std::string value;
};

/** An element: its name, attributes and the elements and text in it. */
struct Element {
    std::string name;
    /** In the order the document gives them. */
    std::vector<Attribute> attributes;
    std::vector<Element> children;
    /**
     * The character data directly in it, CDATA sections included, all of it
     * run together in the document's order (its children's text isn't),
     * with line ends made LF and references replaced; white space is kept.
     */
    std::string text;
    /** The line its start tag begins on, from 1. */
    int line = 0;

    /** An attribute's value; null when it has none of that name. */
    ///@{
    const std::string *attribute(std::string_view attributeName) const;
    /** The same, the name's ASCII letters matched in either case. */
    const std::string *attributeIgnoreCase(std::string_view attributeName) const;
    ///@}
    /** The first child of a name; null when there's none. */
    const Element *child(std::string_view childName) const;
};

/** A whole document. */
struct Document {
    /** As its declaration gives them; empty when it has none, or says none. */
    ///@{
    std::string version;
    std::string encoding;
    ///@}
    Element root;
};

/** How a document is read. */
struct ReadOptions {
    /**
     * The encoding of a document whose declaration names none: XML's
     * default is UTF-8, but older programs' files are often in their code
     * page without saying so.
     */
    std::string_view defaultEncoding = "utf-8";
    /** How deep elements may nest before the document is refused. */
    int maxDepth = 256;
};

/**
 * Whether read() takes text in an encoding: UTF-8, US-ASCII, ISO-8859-1
 * and Windows-1252, by any case of their names.
 */
bool isSupportedEncoding(std::string_view name);

/**
 * Reads a document whole. All names and text come out as UTF-8, whatever
 * the document's encoding. A document type declaration is passed over, its
 * internal subset too, so an entity it declares is refused where it's used.
 * @return An error, with its line, for a document that isn't well formed,
 *         one in an encoding not supported (UTF-16 among them), or one
 *         nested deeper than `options.maxDepth`.
 */
Error read(std::string_view data, Document &out, const ReadOptions &options = {});

} // namespace reluva::xml
