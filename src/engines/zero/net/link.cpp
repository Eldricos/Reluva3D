// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/net/link.h"

#include "common/bytes.h"
#include "common/md5.h"

#include <algorithm>
#include <array>

namespace reluva::zero {

namespace {

constexpr size_t kHeader = 3 + 4 + 4; // the magic and kind, the link's id, the datagram's number
constexpr size_t kMostMessages = 700; // bytes of them in one datagram, but for one that's longer

} // namespace

crypto::Key linkKey(const crypto::Key &mine, const crypto::Key &theirs, const crypto::Key &guest,
                    const crypto::Key &host, const std::string &password) {
    const crypto::Key shared = crypto::x25519(mine, theirs);
    std::vector<uint8_t> said(guest.begin(), guest.end());
    said.insert(said.end(), host.begin(), host.end());
    said.insert(said.end(), password.begin(), password.end());
    crypto::Key out{};
    for (uint8_t half = 0; half < 2; ++half) {
        said.push_back(half);
        const auto part = hmacMd5(shared.data(), shared.size(), said.data(), said.size());
        std::copy(part.begin(), part.end(), out.begin() + half * 16);
    }
    return out;
}

uint32_t Link::idOf(const std::vector<uint8_t> &datagram) {
    return datagram.size() > kHeader && datagram[2] == kSealed ? readLE32(&datagram[3]) : 0;
}

MemoryWriteStream Link::begin(uint64_t nowMs) {
    MemoryWriteStream out;
    out.writeUint32LE(uint32_t(nowMs));
    // Their clock, with the time since it was heard.
    out.writeUint32LE(_theirTime == 0 ? 0 : _theirTime + uint32_t(nowMs - _heardMs));
    out.writeUint32LE(_expected);
    out.writeUint32LE(_firstPosted);
    size_t count = 0;
    for (size_t bytes = 0; count < _posted.size() && count < 255; ++count) {
        bytes += _posted[count].size() + 2;
        if (count > 0 && bytes > kMostMessages)
            break;
    }
    out.writeByte(uint8_t(count));
    for (size_t i = 0; i < count; ++i) {
        out.writeUint16LE(uint16_t(_posted[i].size()));
        out.write(_posted[i].data(), uint32_t(_posted[i].size()));
    }
    return out;
}

std::vector<uint8_t> Link::seal(const MemoryWriteStream &datagram) {
    MemoryWriteStream head;
    head.write(kMagic, sizeof(kMagic));
    head.writeByte(kSealed);
    head.writeUint32LE(_id);
    head.writeUint32LE(++_sent);
    // The two ends' numbers are the same, so each end has nonces of its own.
    crypto::Nonce nonce{};
    nonce[0] = _isHost ? 1 : 2;
    writeLE32(&nonce[4], _sent);
    std::vector<uint8_t> out = head.data();
    const std::vector<uint8_t> sealed =
        crypto::seal(_key, nonce, out.data(), out.size(), datagram.data().data(), datagram.size());
    out.insert(out.end(), sealed.begin(), sealed.end());
    return out;
}

bool Link::isNew(uint32_t number) {
    if (number > _latest) {
        const uint32_t by = number - _latest;
        _received = by >= 64 ? 0 : _received << by;
        _received |= 1;
        _latest = number;
        return true;
    }
    const uint32_t ago = _latest - number;
    if (ago >= 64 || (_received >> ago & 1) != 0)
        return false;
    _received |= uint64_t(1) << ago;
    return true;
}

bool Link::open(const std::vector<uint8_t> &datagram, uint64_t nowMs, std::vector<uint8_t> &rest) {
    if (idOf(datagram) != _id)
        return false;
    const uint32_t number = readLE32(&datagram[7]);
    crypto::Nonce nonce{};
    nonce[0] = _isHost ? 2 : 1;
    writeLE32(&nonce[4], number);
    std::vector<uint8_t> plain;
    if (!crypto::open(_key, nonce, datagram.data(), kHeader, &datagram[kHeader], datagram.size() - kHeader, plain) ||
        !isNew(number))
        return false;
    MemoryReadStream in(std::move(plain));
    const uint32_t theirTime = in.readUint32LE();
    const uint32_t echo = in.readUint32LE();
    const uint32_t taken = in.readUint32LE();
    const uint32_t first = in.readUint32LE();
    std::vector<std::vector<uint8_t>> messages(in.readByte());
    for (std::vector<uint8_t> &message : messages) {
        message.resize(in.readUint16LE());
        if (in.read(message.data(), uint32_t(message.size())) != message.size())
            return false;
    }
    if (in.eos())
        return false;
    // One that overtook a later one says nothing new of the time.
    if (number == _latest) {
        _heardMs = nowMs;
        _theirTime = std::max(theirTime, 1u);
        if (const auto trip = float(uint32_t(nowMs) - echo); echo != 0 && trip < 60000)
            _ping = _ping == 0 ? trip : _ping + (trip - _ping) * 0.1f;
    }
    for (; !_posted.empty() && int32_t(taken - _firstPosted) > 0; ++_firstPosted)
        _posted.pop_front();
    for (size_t i = 0; i < messages.size(); ++i)
        if (first + uint32_t(i) == _expected) {
            _come.push_back(std::move(messages[i]));
            ++_expected;
        }
    rest = in.readAll();
    return true;
}

} // namespace reluva::zero
