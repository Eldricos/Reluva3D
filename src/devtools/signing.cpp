// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool sign-keygen, sign and sign-check: an author's minisign key
// and signatures for their mod's packages (common/content_signature.h),
// so they need no other program.

#include "common/content_read.h"
#include "common/content_signature.h"
#include "devtools/tool.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;

bool readText(const char *path, std::string &out) {
    std::vector<uint8_t> bytes;
    std::error_code ec;
    if (reluva::Error e = reluva::readContentFile(std::filesystem::absolute(path, ec), 64 * 1024, bytes)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    out.assign(bytes.begin(), bytes.end());
    return true;
}

// Written only where nothing is, so a key is never written over.
bool writeNew(const std::filesystem::path &path, const std::string &text) {
    std::error_code ec;
    if (std::filesystem::exists(std::filesystem::symlink_status(path, ec))) {
        std::fprintf(stderr, "%s is there already\n", path.string().c_str());
        return false;
    }
    std::ofstream out(path, std::ios::binary);
    out << text;
    if (!out.flush()) {
        std::fprintf(stderr, "Can't write %s\n", path.string().c_str());
        return false;
    }
    return true;
}

int cmdKeygen(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool sign-keygen <secret key file> <public key file>\n");
        return 1;
    }
    std::string secret;
    std::string publicKey;
    if (reluva::Error e = reluva::makeContentSigningKey(secret, publicKey)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    if (!writeNew(argv[3], publicKey) || !writeNew(argv[2], secret))
        return 1;
    std::error_code ec;
    std::filesystem::permissions(argv[2], std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                                 std::filesystem::perm_options::replace, ec);
    std::printf("%s: keep it private, as anyone with it can sign as you; it has no password\n%s: post it where "
                "players can compare it with what Reluva shows\n%s",
                argv[2], argv[3], publicKey.c_str());
    return 0;
}

int cmdSign(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool sign <secret key file> <package> [trusted comment]\n");
        return 1;
    }
    std::string secret;
    if (!readText(argv[2], secret))
        return 1;
    const std::filesystem::path package = argv[3];
    const std::string comment = argc > 4 ? argv[4] : package.filename().string();
    std::string signature;
    if (reluva::Error e = reluva::signContentFile(package, secret, comment, signature)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    const auto out = std::filesystem::path(package) += ".minisig";
    std::ofstream file(out, std::ios::binary);
    file << signature;
    if (!file.flush()) {
        std::fprintf(stderr, "Can't write %s\n", out.string().c_str());
        return 1;
    }
    std::printf("%s: put it beside the package when you share it\n", out.string().c_str());
    return 0;
}

int cmdCheck(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool sign-check <package> <signature> [public key file]...\n");
        return 1;
    }
    std::string signature;
    if (!readText(argv[3], signature))
        return 1;
    std::vector<std::string> keys;
    for (int i = 4; i < argc; ++i) {
        keys.emplace_back();
        if (!readText(argv[i], keys.back()))
            return 1;
    }
    reluva::ContentSignatureCheck check;
    if (reluva::Error e = reluva::checkContentSignature(argv[2], signature, keys, check)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::printf("%s key %s\n", check.signer.format.c_str(), check.signer.id.c_str());
    if (!check.signer.key.empty())
        std::printf("  key: %s\n", check.signer.key.c_str());
    if (!check.comment.empty())
        std::printf("  trusted comment: %s\n", check.comment.c_str());
    std::printf("%s\n", check.unchecked.empty() ? "matches" : ("not checked: " + check.unchecked).c_str());
    return check.unchecked.empty() ? 0 : 2;
}

const Commands kCommands("", {
                                 {"sign-keygen", "<secret key file> <public key file>",
                                  "make a minisign key for signing your mods' packages (no password: keep it private)",
                                  cmdKeygen},
                                 {"sign", "<secret key file> <package> [trusted comment]",
                                  "sign a mod's package as <package>.minisig, with the public key in it", cmdSign},
                                 {"sign-check", "<package> <signature> [public key file]...",
                                  "check a minisign or SSH signature as Reluva does on import", cmdCheck},
                             });

} // namespace
