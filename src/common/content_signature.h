// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/**
 * The key that signed a package, as its author would post it, so a
 * player can compare the two. Proves who holds the key, not who they are.
 */
struct ContentSigner {
    /** "minisign" or "SSH". */
    std::string format;
    /** minisign's key ID ("B2FF1E45E6228E8A"), or SSH's SHA256 fingerprint ("SHA256:jIBD..."). */
    std::string id;
    /** minisign's public key line ("RWS..."), or SSH's ("ssh-ed25519 AAAA..."); empty if Reluva hasn't it. */
    std::string key;
    bool operator==(const ContentSigner &) const = default;
};

/** What a package's signature says, once checked against the package. */
struct ContentSignatureCheck {
    ContentSigner signer;
    /** minisign's trusted comment, which the signature covers; empty for SSH. */
    std::string comment;
    /**
     * Why the signature couldn't be checked: its key unknown, an SSH key
     * of another type, made for another purpose. Empty: it matched.
     */
    std::string unchecked;
    bool operator==(const ContentSignatureCheck &) const = default;
};

/**
 * Check `file` against `signature`, a minisign signature (.minisig) or
 * an SSH one (.sig, made with `ssh-keygen -Y sign -n reluva-mod`).
 * A minisign signature names its key only by ID: the key is looked for
 * among `publicKeys` (public key files' text) and in the signature's
 * own untrusted comment, where Reluva's signatures carry it.
 * @return A failure for text that isn't a signature, or a signature
 *     that doesn't match the file (changed since it was signed, or the
 *     signature of another file). One that can't be checked succeeds,
 *     with `out.unchecked` saying why.
 */
Error checkContentSignature(const std::filesystem::path &file, std::string_view signature,
                            std::span<const std::string> publicKeys, ContentSignatureCheck &out);

/**
 * A new minisign key pair from the system's random source, as the text
 * of its two files. The secret key isn't encrypted, so its file must be
 * kept private.
 */
Error makeContentSigningKey(std::string &secretKey, std::string &publicKey);

/**
 * `file`'s minisign signature (prehashed, as minisign makes by default)
 * by `secretKey` (an unencrypted minisign secret key file's text), with
 * `trustedComment` signed with it. Its untrusted comment carries the
 * public key, so Reluva can check it with nothing else.
 */
Error signContentFile(const std::filesystem::path &file, std::string_view secretKey, std::string_view trustedComment,
                      std::string &signature);

/** The signer a mod's packages were signed by first, by the mod's name or package ID. */
using ContentSignerPins = std::map<std::string, ContentSigner>;

/** Read the pins; none for a file that isn't there. */
Error loadContentSignerPins(const std::filesystem::path &file, ContentSignerPins &out);
Error saveContentSignerPins(const std::filesystem::path &file, const ContentSignerPins &pins);

} // namespace reluva
