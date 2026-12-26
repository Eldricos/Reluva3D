// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/database.h"

#include "common/text.h"
#include "engines/stlegacy/formats/c_tokens.h"

#include <charconv>
#include <system_error>

namespace reluva::stlegacy {

size_t DbClass::columns() const {
    size_t n = 1;
    for (const DbMember &m : members)
        n += m.user ? 0 : 1;
    return n;
}

Error parseDbHeader(std::string_view data, DbHeader &out) {
    out = DbHeader();
    std::vector<CToken> t;
    if (Error err = tokenizeC(data, t))
        return err;
    size_t i = 0;
    auto fail = [&](const std::string &what) {
        const int line = i < t.size() ? t[i].line : t.empty() ? 1 : t.back().line;
        return Error::fail("line " + std::to_string(line) + ": " + what);
    };
    auto name = [&](std::string &into) {
        if (i >= t.size() || t[i].kind != CToken::Kind::kName)
            return false;
        into = t[i++].text;
        return true;
    };
    auto punct = [&](char c) {
        if (i >= t.size() || !t[i].punct(c))
            return false;
        ++i;
        return true;
    };
    while (i < t.size()) {
        const CToken &tok = t[i];
        if (tok.kind == CToken::Kind::kDirective) {
            std::vector<CToken> words;
            if (Error err = tokenizeC(tok.text, words))
                return err;
            if (words.size() >= 2 && words[0].text == "include" && words[1].kind == CToken::Kind::kString)
                out.includes.push_back(words[1].text);
            ++i;
        } else if (tok.is(CToken::Kind::kName, "ENUM")) {
            ++i;
            DbEnum e;
            if (!name(e.name) || !punct('{'))
                return fail("an ENUM without a name and '{'");
            while (!punct('}')) {
                std::string value;
                if (!name(value))
                    return fail("an ENUM's value that isn't a name");
                e.values.push_back(value);
                if (!punct(',') && !(i < t.size() && t[i].punct('}')))
                    return fail("',' or '}' expected in an ENUM");
            }
            punct(';');
            out.enums.push_back(std::move(e));
        } else if (tok.is(CToken::Kind::kName, "DATACLASS") || tok.is(CToken::Kind::kName, "DATACLASS_INHERIT")) {
            const bool inherits = tok.text == "DATACLASS_INHERIT";
            ++i;
            DbClass c;
            if (!punct('(') || !name(c.name) || (inherits && (!punct(',') || !name(c.parent))) || !punct(')'))
                return fail("a DATACLASS without its name in parentheses");
            for (;;) {
                if (i >= t.size())
                    return fail("a DATACLASS without its ENDCLASS");
                if (t[i].is(CToken::Kind::kName, "ENDCLASS")) {
                    ++i;
                    break;
                }
                DbMember m;
                if (t[i].is(CToken::Kind::kName, "USER")) {
                    m.user = true;
                    ++i;
                }
                // Every word up to the ';' is the type's, but the last, which is the name.
                std::vector<std::string> words;
                while (i < t.size() && !t[i].punct(';')) {
                    if (t[i].kind == CToken::Kind::kDirective || t[i].is(CToken::Kind::kName, "ENDCLASS"))
                        return fail("a member without its ';'");
                    words.push_back(t[i++].text);
                }
                ++i;
                const char first = words.empty() ? '\0' : words.back()[0];
                if (words.size() < 2 ||
                    !(first == '_' || (first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z')))
                    return fail("a member without a type and a name");
                m.name = words.back();
                words.pop_back();
                for (const std::string &w : words)
                    m.type += (m.type.empty() ? "" : " ") + w;
                c.members.push_back(std::move(m));
            }
            out.classes.push_back(std::move(c));
        } else {
            return fail("'" + tok.text + "', which isn't an ENUM or a DATACLASS");
        }
    }
    return Error::success();
}

DbTable parseDbTable(std::string_view data) {
    DbTable table;
    int line = 0;
    for (const std::string &raw : text::split(data, '\n')) {
        ++line;
        const std::string row = text::trim(raw);
        if (row.empty() || row.rfind("//", 0) == 0)
            continue;
        std::vector<std::string> fields = text::split(row, ',');
        for (std::string &f : fields)
            f = text::trim(f);
        DbRow r;
        r.name = fields[0];
        r.fields.assign(fields.begin() + 1, fields.end());
        r.line = line;
        table.rows.push_back(std::move(r));
    }
    return table;
}

bool dbFieldFits(std::string_view field, const DbMember &member, const std::vector<DbEnum> &enums) {
    if (field.empty())
        return true;
    const std::string &type = member.type;
    if (type == "float" || type == "double") {
        double v = 0;
        const size_t from = field[0] == '+' ? 1 : 0;
        const auto [end, error] = std::from_chars(field.data() + from, field.data() + field.size(), v);
        return error == std::errc() && end == field.data() + field.size();
    }
    if (type == "int") {
        int32_t v = 0;
        const size_t from = field[0] == '+' ? 1 : 0;
        const auto [end, error] = std::from_chars(field.data() + from, field.data() + field.size(), v);
        return error == std::errc() && end == field.data() + field.size();
    }
    if (type == "bool")
        return text::equalsIgnoreCase(field, "true") || text::equalsIgnoreCase(field, "false") || field == "0" ||
               field == "1";
    if (type.rfind("enum ", 0) == 0) {
        const std::string_view enumName = std::string_view(type).substr(5);
        for (const DbEnum &e : enums)
            if (e.name == enumName)
                for (const std::string &v : e.values)
                    if (v == field ||
                        (v.size() > field.size() && v.compare(v.size() - field.size(), field.size(), field) == 0 &&
                         v[v.size() - field.size() - 1] == '_'))
                        return true;
        return false;
    }
    return true;
}

} // namespace reluva::stlegacy
