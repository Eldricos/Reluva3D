// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_signature.h"

#include "common/content_path_checks.h"
#include "common/content_provenance.h"
#include "common/content_read.h"
#include "common/content_write.h"
#include "common/crypto.h"
#include "common/sha256.h"

#include <monocypher-ed25519.h>
#include <monocypher.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <functional>

namespace reluva {

namespace {

using Bytes = std::vector<uint8_t>;

// minisign's formats, from its documentation: a public key is "Ed", the
// key ID and the key; a signature "Ed" (of the file) or "ED" (of its
// BLAKE2b-512), the key ID and the signature.
constexpr size_t kMinisignKey = 2 + 8 + 32;
constexpr size_t kMinisignSignature = 2 + 8 + 64;
// The secret key: the algorithm, the KDF ("\0\0": not encrypted), the
// checksum's ("B2"), the KDF's salt and limits (32 + 8 + 8), then the key
// ID, the secret key (seed and public key) and the checksum.
constexpr size_t kMinisignSecret = 2 + 2 + 2 + 32 + 8 + 8 + 8 + 64 + 32;
constexpr size_t kSecretKeyAt = 2 + 2 + 2 + 32 + 8 + 8;
constexpr uint64_t kSignatureLimit = 64 * 1024;
constexpr std::string_view kSshNamespace = "reluva-mod";

constexpr std::string_view kAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64(std::span<const uint8_t> bytes, bool pad = true) {
    std::string out;
    for (size_t i = 0; i < bytes.size(); i += 3) {
        const size_t n = std::min<size_t>(3, bytes.size() - i);
        uint32_t v = static_cast<uint32_t>(bytes[i]) << 16;
        if (n > 1)
            v |= static_cast<uint32_t>(bytes[i + 1]) << 8;
        if (n > 2)
            v |= bytes[i + 2];
        for (size_t j = 0; j < 4; ++j) {
            if (j <= n)
                out += kAlphabet[(v >> (18 - 6 * j)) & 63];
            else if (pad)
                out += '=';
        }
    }
    return out;
}

// Strict: padded, every character from the alphabet, no bits left over.
bool unbase64(std::string_view text, Bytes &out) {
    if (text.size() % 4)
        return false;
    out.clear();
    for (size_t i = 0; i < text.size(); i += 4) {
        uint32_t v = 0;
        size_t pads = 0;
        for (size_t j = 0; j < 4; ++j) {
            const char c = text[i + j];
            if (c == '=' && i + 4 == text.size() && j >= 2) {
                ++pads;
                v <<= 6;
                continue;
            }
            const size_t at = kAlphabet.find(c);
            if (at == kAlphabet.npos || pads)
                return false;
            v = v << 6 | static_cast<uint32_t>(at);
        }
        out.push_back(static_cast<uint8_t>(v >> 16));
        if (pads < 2)
            out.push_back(static_cast<uint8_t>(v >> 8));
        if (pads < 1)
            out.push_back(static_cast<uint8_t>(v));
        if ((pads == 1 && (v & 0xFF)) || (pads == 2 && (v & 0xFFFF)))
            return false;
    }
    return true;
}

std::vector<std::string_view> lines(std::string_view text) {
    std::vector<std::string_view> out;
    while (!text.empty()) {
        const size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        out.push_back(line);
        text.remove_prefix(end == text.npos ? text.size() : end + 1);
    }
    return out;
}

std::string hexText(std::string_view bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    for (const char c : bytes) {
        out += kDigits[static_cast<uint8_t>(c) >> 4];
        out += kDigits[static_cast<uint8_t>(c) & 15];
    }
    return out;
}

bool unhex(std::string_view text, std::string &out) {
    if (text.size() % 2)
        return false;
    out.clear();
    for (size_t i = 0; i < text.size(); i += 2) {
        uint8_t b = 0;
        const auto [end, ec] = std::from_chars(text.data() + i, text.data() + i + 2, b, 16);
        if (ec != std::errc() || end != text.data() + i + 2)
            return false;
        out += static_cast<char>(b);
    }
    return true;
}

// minisign shows a key ID as the number its eight bytes are, little-endian, in hex.
std::string keyId(std::span<const uint8_t> id) {
    static constexpr char kDigits[] = "0123456789ABCDEF";
    std::string out;
    for (size_t i = id.size(); i-- > 0;) {
        out += kDigits[id[i] >> 4];
        out += kDigits[id[i] & 15];
    }
    return out;
}

// Every byte of `file`, in order, through `take`.
Error eachChunk(const std::filesystem::path &file, const std::function<void(const uint8_t *, size_t)> &take) {
    std::ifstream in(contentLongPath(file), std::ios::binary);
    if (!in)
        return Error::fail("Can't read " + file.generic_string());
    std::vector<char> buffer(1 << 20);
    while (in.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) || in.gcount() > 0)
        take(reinterpret_cast<const uint8_t *>(buffer.data()), static_cast<size_t>(in.gcount()));
    if (in.bad())
        return Error::fail("Can't read " + file.generic_string());
    return Error::success();
}

Error blake2b512(const std::filesystem::path &file, std::array<uint8_t, 64> &out) {
    crypto_blake2b_ctx context;
    crypto_blake2b_init(&context, out.size());
    if (Error e =
            eachChunk(file, [&](const uint8_t *data, size_t size) { crypto_blake2b_update(&context, data, size); }))
        return e;
    crypto_blake2b_final(&context, out.data());
    return Error::success();
}

Error sha512(const std::filesystem::path &file, std::array<uint8_t, 64> &out) {
    crypto_sha512_ctx context;
    crypto_sha512_init(&context);
    if (Error e =
            eachChunk(file, [&](const uint8_t *data, size_t size) { crypto_sha512_update(&context, data, size); }))
        return e;
    crypto_sha512_final(&context, out.data());
    return Error::success();
}

Bytes sha256Bytes(std::string_view hex) {
    std::string bytes;
    unhex(hex, bytes);
    return {bytes.begin(), bytes.end()};
}

Error sha256(const std::filesystem::path &file, Bytes &out) {
    Sha256 hash;
    if (Error e = eachChunk(file, [&](const uint8_t *data, size_t size) { hash.update(data, size); }))
        return e;
    out = sha256Bytes(hash.hexDigest());
    return Error::success();
}

// A minisign public key, from a key file's text or the line alone.
bool minisignKey(std::string_view text, std::array<uint8_t, kMinisignKey> &out) {
    for (const auto line : lines(text)) {
        Bytes bytes;
        if (unbase64(line, bytes) && bytes.size() == kMinisignKey && bytes[0] == 'E' && bytes[1] == 'd') {
            std::copy(bytes.begin(), bytes.end(), out.begin());
            return true;
        }
    }
    return false;
}

Error checkMinisign(const std::filesystem::path &file, const std::vector<std::string_view> &text,
                    std::span<const std::string> publicKeys, ContentSignatureCheck &out) {
    const auto bad = Error::fail("Not a minisign signature");
    constexpr std::string_view kUntrusted = "untrusted comment: ";
    constexpr std::string_view kTrusted = "trusted comment: ";
    Bytes signature;
    Bytes global;
    if (text.size() < 4 || !text[0].starts_with(kUntrusted) || !unbase64(text[1], signature) ||
        signature.size() != kMinisignSignature || !text[2].starts_with(kTrusted) || !unbase64(text[3], global) ||
        global.size() != 64)
        return bad;
    const bool prehashed = signature[0] == 'E' && signature[1] == 'D';
    if (!prehashed && !(signature[0] == 'E' && signature[1] == 'd'))
        return bad;
    const std::span<const uint8_t> id(signature.data() + 2, 8);
    const std::span<const uint8_t> sig(signature.data() + 10, 64);
    const std::string_view comment = text[2].substr(kTrusted.size());

    ContentSignatureCheck check;
    check.signer.format = "minisign";
    check.signer.id = keyId(id);
    check.comment = validContentProvenanceText(comment, false) ? std::string(comment) : "(not text)";
    // The key: one the caller found, or the one Reluva's signatures name in their untrusted comment.
    std::vector<std::string_view> candidates(publicKeys.begin(), publicKeys.end());
    std::string_view untrusted = text[0].substr(kUntrusted.size());
    while (!untrusted.empty()) {
        const size_t space = untrusted.find(' ');
        candidates.push_back(untrusted.substr(0, space));
        untrusted.remove_prefix(space == untrusted.npos ? untrusted.size() : space + 1);
    }
    std::array<uint8_t, kMinisignKey> key{};
    const bool found = std::any_of(candidates.begin(), candidates.end(), [&](std::string_view candidate) {
        return minisignKey(candidate, key) && std::equal(id.begin(), id.end(), key.begin() + 2);
    });
    if (!found) {
        check.unchecked = "Reluva doesn't have the public key with this ID";
        out = std::move(check);
        return Error::success();
    }
    const uint8_t *publicKey = key.data() + 10;
    bool matches = false;
    if (prehashed) {
        std::array<uint8_t, 64> hash{};
        if (Error e = blake2b512(file, hash))
            return e;
        matches = crypto_ed25519_check(sig.data(), publicKey, hash.data(), hash.size()) == 0;
    } else {
        // Ed25519 of the file itself, hashed as it's read (R, the key, then the file) to not hold it whole.
        crypto_sha512_ctx context;
        crypto_sha512_init(&context);
        crypto_sha512_update(&context, sig.data(), 32);
        crypto_sha512_update(&context, publicKey, 32);
        if (Error e =
                eachChunk(file, [&](const uint8_t *data, size_t size) { crypto_sha512_update(&context, data, size); }))
            return e;
        std::array<uint8_t, 64> hram{};
        crypto_sha512_final(&context, hram.data());
        std::array<uint8_t, 32> reduced{};
        crypto_eddsa_reduce(reduced.data(), hram.data());
        matches = crypto_eddsa_check_equation(sig.data(), publicKey, reduced.data()) == 0;
    }
    Bytes signed2(sig.begin(), sig.end());
    signed2.insert(signed2.end(), comment.begin(), comment.end());
    if (!matches || crypto_ed25519_check(global.data(), publicKey, signed2.data(), signed2.size()) != 0)
        return Error::fail("The signature doesn't match: the package was changed after it was signed, or it's "
                           "another file's signature");
    check.signer.key = base64(key);
    out = std::move(check);
    return Error::success();
}

// SSH's wire forms (RFC 4251): a string is its length (32 bits, big-endian), then its bytes.
class SshReader {
public:
    explicit SshReader(std::span<const uint8_t> bytes) : _bytes(bytes) {}
    bool fixed(size_t size, std::span<const uint8_t> &out) {
        if (_bytes.size() - _at < size)
            return false;
        out = _bytes.subspan(_at, size);
        _at += size;
        return true;
    }
    bool u32(uint32_t &out) {
        std::span<const uint8_t> b;
        if (!fixed(4, b))
            return false;
        out = static_cast<uint32_t>(b[0]) << 24 | static_cast<uint32_t>(b[1]) << 16 | static_cast<uint32_t>(b[2]) << 8 |
              b[3];
        return true;
    }
    bool string(std::span<const uint8_t> &out) {
        uint32_t size = 0;
        return u32(size) && fixed(size, out);
    }
    bool done() const { return _at == _bytes.size(); }

private:
    std::span<const uint8_t> _bytes;
    size_t _at = 0;
};

void sshString(Bytes &out, std::span<const uint8_t> bytes) {
    const auto size = static_cast<uint32_t>(bytes.size());
    out.insert(out.end(), {static_cast<uint8_t>(size >> 24), static_cast<uint8_t>(size >> 16),
                           static_cast<uint8_t>(size >> 8), static_cast<uint8_t>(size)});
    out.insert(out.end(), bytes.begin(), bytes.end());
}

std::string_view text(std::span<const uint8_t> bytes) {
    return {reinterpret_cast<const char *>(bytes.data()), bytes.size()};
}

// The SSHSIG format, from OpenSSH's PROTOCOL.sshsig.
Error checkSsh(const std::filesystem::path &file, const std::vector<std::string_view> &armored,
               ContentSignatureCheck &out) {
    const auto bad = Error::fail("Not an SSH signature");
    std::string joined;
    bool inside = false;
    bool ended = false;
    for (const auto line : armored) {
        if (line == "-----BEGIN SSH SIGNATURE-----" && !inside && !ended) {
            inside = true;
        } else if (line == "-----END SSH SIGNATURE-----" && inside) {
            inside = false;
            ended = true;
        } else if (inside) {
            joined += line;
        } else if (!line.empty()) {
            return bad;
        }
    }
    Bytes blob;
    if (!ended || !unbase64(joined, blob))
        return bad;
    SshReader reader(blob);
    std::span<const uint8_t> magic;
    uint32_t version = 0;
    std::span<const uint8_t> publicKey;
    std::span<const uint8_t> nameSpace;
    std::span<const uint8_t> reserved;
    std::span<const uint8_t> hashName;
    std::span<const uint8_t> signature;
    if (!reader.fixed(6, magic) || text(magic) != "SSHSIG" || !reader.u32(version) || version != 1 ||
        !reader.string(publicKey) || !reader.string(nameSpace) || !reader.string(reserved) ||
        !reader.string(hashName) || !reader.string(signature) || !reader.done())
        return bad;
    SshReader keyReader(publicKey);
    std::span<const uint8_t> keyType;
    if (!keyReader.string(keyType))
        return bad;

    ContentSignatureCheck check;
    check.signer.format = "SSH";
    Sha256 fingerprint;
    fingerprint.update(publicKey.data(), publicKey.size());
    check.signer.id = "SHA256:" + base64(sha256Bytes(fingerprint.hexDigest()), false);
    const std::string type(text(keyType));
    if (validContentProvenanceText(type, false) && type.find(' ') == type.npos)
        check.signer.key = type + " " + base64(publicKey);
    std::span<const uint8_t> point;
    if (type != "ssh-ed25519" || !keyReader.string(point) || point.size() != 32 || !keyReader.done()) {
        check.unchecked = "Reluva checks only Ed25519 SSH keys";
        out = std::move(check);
        return Error::success();
    }
    if (text(nameSpace) != kSshNamespace) {
        check.unchecked = "Signed for another purpose than a Reluva mod (made without -n reluva-mod)";
        out = std::move(check);
        return Error::success();
    }
    Bytes hash;
    if (text(hashName) == "sha512") {
        std::array<uint8_t, 64> digest{};
        if (Error e = sha512(file, digest))
            return e;
        hash.assign(digest.begin(), digest.end());
    } else if (text(hashName) == "sha256") {
        if (Error e = sha256(file, hash))
            return e;
    } else {
        check.unchecked = "Hashed in a way SSH signatures don't use";
        out = std::move(check);
        return Error::success();
    }
    SshReader sigReader(signature);
    std::span<const uint8_t> sigType;
    std::span<const uint8_t> sig;
    if (!sigReader.string(sigType) || text(sigType) != "ssh-ed25519" || !sigReader.string(sig) || sig.size() != 64 ||
        !sigReader.done())
        return bad;
    Bytes message(magic.begin(), magic.end());
    sshString(message, nameSpace);
    sshString(message, reserved);
    sshString(message, hashName);
    sshString(message, hash);
    if (crypto_ed25519_check(sig.data(), point.data(), message.data(), message.size()) != 0)
        return Error::fail("The signature doesn't match: the package was changed after it was signed, or it's "
                           "another file's signature");
    out = std::move(check);
    return Error::success();
}

// An unencrypted minisign secret key: its key ID and its secret (seed, then public key).
Error minisignSecret(std::string_view text, std::array<uint8_t, 8> &id, std::array<uint8_t, 64> &secret) {
    for (const auto line : lines(text)) {
        Bytes bytes;
        if (!unbase64(line, bytes) || bytes.size() != kMinisignSecret || bytes[0] != 'E' || bytes[1] != 'd')
            continue;
        if (bytes[2] != 0 || bytes[3] != 0)
            return Error::fail("This secret key is encrypted: sign with minisign itself, or make a key with "
                               "reluva-tool sign-keygen");
        std::copy_n(bytes.begin() + kSecretKeyAt, 8, id.begin());
        std::copy_n(bytes.begin() + kSecretKeyAt + 8, 64, secret.begin());
        // The key's public half has to be the one its seed gives, or every signature would fail to check.
        std::array<uint8_t, 32> seed{};
        std::copy_n(secret.begin(), 32, seed.begin());
        std::array<uint8_t, 64> derived{};
        std::array<uint8_t, 32> publicKey{};
        crypto_ed25519_key_pair(derived.data(), publicKey.data(), seed.data());
        const bool same = derived == secret;
        crypto_wipe(derived.data(), derived.size());
        crypto_wipe(bytes.data(), bytes.size());
        if (!same)
            return Error::fail("Not a minisign secret key");
        return Error::success();
    }
    return Error::fail("Not a minisign secret key");
}

} // namespace

Error checkContentSignature(const std::filesystem::path &file, std::string_view signature,
                            std::span<const std::string> publicKeys, ContentSignatureCheck &out) {
    if (signature.size() > kSignatureLimit)
        return Error::fail("Not a signature: too long");
    const auto text = lines(signature);
    if (!text.empty() && text[0].starts_with("-----BEGIN SSH SIGNATURE-----"))
        return checkSsh(file, text, out);
    return checkMinisign(file, text, publicKeys, out);
}

Error makeContentSigningKey(std::string &secretKey, std::string &publicKey) {
    const auto seedKey = crypto::randomKey();
    const auto idKey = crypto::randomKey();
    std::array<uint8_t, 32> seed{};
    std::copy(seedKey.begin(), seedKey.end(), seed.begin());
    std::array<uint8_t, 64> secret{};
    std::array<uint8_t, 32> point{};
    crypto_ed25519_key_pair(secret.data(), point.data(), seed.data());

    Bytes key{'E', 'd'};
    key.insert(key.end(), idKey.begin(), idKey.begin() + 8);
    key.insert(key.end(), point.begin(), point.end());

    Bytes file{'E', 'd', 0, 0, 'B', '2'};
    file.resize(kSecretKeyAt, 0);
    file.insert(file.end(), idKey.begin(), idKey.begin() + 8);
    file.insert(file.end(), secret.begin(), secret.end());
    std::array<uint8_t, 32> checksum{};
    crypto_blake2b_ctx context;
    crypto_blake2b_init(&context, checksum.size());
    crypto_blake2b_update(&context, file.data(), 2);
    crypto_blake2b_update(&context, file.data() + kSecretKeyAt, 8 + 64);
    crypto_blake2b_final(&context, checksum.data());
    file.insert(file.end(), checksum.begin(), checksum.end());

    secretKey = "untrusted comment: minisign secret key, not encrypted: keep this file private\n" + base64(file) + "\n";
    publicKey = "untrusted comment: minisign public key " + keyId({idKey.data(), 8}) + "\n" + base64(key) + "\n";
    crypto_wipe(secret.data(), secret.size());
    crypto_wipe(file.data(), file.size());
    return Error::success();
}

Error signContentFile(const std::filesystem::path &file, std::string_view secretKey, std::string_view trustedComment,
                      std::string &signature) {
    if (!validContentProvenanceText(trustedComment, false))
        return Error::fail("A trusted comment is one line of text");
    std::array<uint8_t, 8> id{};
    std::array<uint8_t, 64> secret{};
    if (Error e = minisignSecret(secretKey, id, secret))
        return e;
    std::array<uint8_t, 64> hash{};
    if (Error e = blake2b512(file, hash)) {
        crypto_wipe(secret.data(), secret.size());
        return e;
    }
    Bytes sig{'E', 'D'};
    sig.insert(sig.end(), id.begin(), id.end());
    sig.resize(kMinisignSignature);
    crypto_ed25519_sign(sig.data() + 10, secret.data(), hash.data(), hash.size());
    Bytes signed2(sig.begin() + 10, sig.end());
    signed2.insert(signed2.end(), trustedComment.begin(), trustedComment.end());
    std::array<uint8_t, 64> global{};
    crypto_ed25519_sign(global.data(), secret.data(), signed2.data(), signed2.size());
    Bytes key{'E', 'd'};
    key.insert(key.end(), id.begin(), id.end());
    key.insert(key.end(), secret.begin() + 32, secret.end());
    crypto_wipe(secret.data(), secret.size());
    signature = "untrusted comment: signature from Reluva, public key " + base64(key) + "\n" + base64(sig) +
                "\ntrusted comment: " + std::string(trustedComment) + "\n" + base64(global) + "\n";
    return Error::success();
}

Error loadContentSignerPins(const std::filesystem::path &file, ContentSignerPins &out) {
    std::error_code ec;
    if (std::filesystem::symlink_status(contentLongPath(file), ec).type() == std::filesystem::file_type::not_found) {
        out = {};
        return Error::success();
    }
    std::vector<uint8_t> bytes;
    if (Error e = readContentFile(file, 16ull * 1024 * 1024, bytes))
        return e;
    const std::string_view all(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    const auto bad = [&] { return Error::fail(file.generic_string() + ": not Reluva's signers"); };
    if (!all.ends_with('\n'))
        return bad();
    const auto rows = lines(all);
    if (rows.empty() || rows[0] != "reluva-signers 1")
        return bad();
    ContentSignerPins pins;
    for (size_t i = 1; i < rows.size(); ++i) {
        std::vector<std::string_view> fields;
        std::string_view line = rows[i];
        for (;;) {
            const size_t space = line.find(' ');
            fields.push_back(line.substr(0, space));
            if (space == line.npos)
                break;
            line.remove_prefix(space + 1);
        }
        std::string mod;
        ContentSigner signer;
        if (fields.size() != 5 || fields[0] != "pin" || !unhex(fields[1], mod) || mod.empty() ||
            !validContentProvenanceText(mod, false) || (fields[2] != "minisign" && fields[2] != "SSH") ||
            !unhex(fields[3], signer.id) || signer.id.empty() || !validContentProvenanceText(signer.id, false) ||
            !unhex(fields[4], signer.key) || signer.key.empty() || !validContentProvenanceText(signer.key, false))
            return bad();
        signer.format = fields[2];
        if (!pins.emplace(std::move(mod), std::move(signer)).second)
            return bad();
    }
    out = std::move(pins);
    return Error::success();
}

Error saveContentSignerPins(const std::filesystem::path &file, const ContentSignerPins &pins) {
    std::string text = "reluva-signers 1\n";
    for (const auto &[mod, signer] : pins) {
        if (mod.empty() || !validContentProvenanceText(mod, false) ||
            (signer.format != "minisign" && signer.format != "SSH") || signer.id.empty() ||
            !validContentProvenanceText(signer.id, false) || signer.key.empty() ||
            !validContentProvenanceText(signer.key, false))
            return Error::fail("A signer can't be kept as it is");
        text +=
            "pin " + hexText(mod) + " " + signer.format + " " + hexText(signer.id) + " " + hexText(signer.key) + "\n";
    }
    return replaceContentRecord(file, text);
}

} // namespace reluva
