// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IDirectPlay2, IDirectPlay3 and IDirectPlay4, in their Unicode and ANSI
// forms, as the DirectX SDKs' dplay.h declares them, and the protocol Reluva plays
// their sessions over (docs/common/x86/dplay.md); and the lobby,
// IDirectPlayLobby and IDirectPlayLobby2 as dplobby.h declares them, for a
// program no lobby started.

#include "emulation/x86/dplay.h"

#include "emulation/x86/com.h"

#include <algorithm>
#include <atomic>
#include <array>
#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>

namespace reluva::x86 {

namespace {

const char *const kClsidDirectPlay = "{d1eb6d20-8923-11d0-9d97-00a0c90a43cb}";
const char *const kClsidLobby = "{2fe8f810-b2a5-11d0-a787-0000f803abfc}";
const char *const kIidDirectPlay2 = "{2b74f7c0-9154-11cf-a9cd-00aa006886e3}";
const char *const kIidDirectPlay2A = "{9d460580-a822-11cf-960c-0080c7534e82}";
const char *const kIidDirectPlay3 = "{133efe40-32dc-11d0-9cfb-00a0c90a43cb}";
const char *const kIidDirectPlay3A = "{133efe41-32dc-11d0-9cfb-00a0c90a43cb}";
const char *const kIidDirectPlay4 = "{0ab1c530-4745-11d1-a7a1-0000f803abfc}";
const char *const kIidDirectPlay4A = "{0ab1c531-4745-11d1-a7a1-0000f803abfc}";
// The TCP/IP service provider, and the address chunks naming it.
const char *const kTcpIp = "{36e95ee0-8577-11cf-960c-0080c7534e82}";
const char *const kAddressTotalSize = "{1318f560-912c-11d0-9daa-00a0c90a43cb}";
const char *const kAddressServiceProvider = "{07d916c0-e0af-11cf-9c4e-00a0c905425e}";
const char *const kAddressInet = "{c4a54da0-e0af-11cf-9c4e-00a0c905425e}";  // the host's name or IP, ANSI
const char *const kAddressInetW = "{e63232a0-9dbf-11d0-9cc1-00a0c905425e}"; // the same in UTF-16
const char *const kIidLobby = "{af465c71-9588-11cf-a020-00aa006157ac}";
const char *const kIidLobbyA = "{26c66a70-b367-11cf-a024-00aa006157ac}";
const char *const kIidLobby2 = "{0194c220-a303-11d0-9c4f-00a0c905425e}";
const char *const kIidLobby2A = "{1bb4af80-a303-11d0-9c4f-00a0c905425e}";

// IDirectPlay4's methods, which begin with IDirectPlay3's, and those with IDirectPlay2's.
const std::vector<ComInterface::Method> kDirectPlay4 = {
    {"QueryInterface", 2},
    {"AddRef", 0},
    {"Release", 0},
    {"AddPlayerToGroup", 2},
    {"Close", 0},
    {"CreateGroup", 5},
    {"CreatePlayer", 6},
    {"DeletePlayerFromGroup", 2},
    {"DestroyGroup", 1},
    {"DestroyPlayer", 1},
    {"EnumGroupPlayers", 5},
    {"EnumGroups", 4},
    {"EnumPlayers", 4},
    {"EnumSessions", 5},
    {"GetCaps", 2},
    {"GetGroupData", 4},
    {"GetGroupName", 3},
    {"GetMessageCount", 2},
    {"GetPlayerAddress", 3},
    {"GetPlayerCaps", 3},
    {"GetPlayerData", 4},
    {"GetPlayerName", 3},
    {"GetSessionDesc", 2},
    {"Initialize", 1},
    {"Open", 2},
    {"Receive", 5},
    {"Send", 5},
    {"SetGroupData", 4},
    {"SetGroupName", 3},
    {"SetPlayerData", 4},
    {"SetPlayerName", 3},
    {"SetSessionDesc", 2},
    {"AddGroupToGroup", 2}, // IDirectPlay3
    {"CreateGroupInGroup", 6},
    {"DeleteGroupFromGroup", 2},
    {"EnumConnections", 4},
    {"EnumGroupsInGroup", 5},
    {"GetGroupConnectionSettings", 4},
    {"InitializeConnection", 2},
    {"SecureOpen", 4},
    {"SendChatMessage", 4},
    {"SetGroupConnectionSettings", 3},
    {"StartSession", 2},
    {"GetGroupFlags", 2},
    {"GetGroupParent", 2},
    {"GetPlayerAccount", 4},
    {"GetPlayerFlags", 2},
    {"GetGroupOwner", 2}, // IDirectPlay4
    {"SetGroupOwner", 2},
    {"SendEx", 9},
    {"GetMessageQueue", 5},
    {"CancelMessage", 2},
    {"CancelPriority", 3},
};
constexpr size_t kDirectPlay2Methods = 32;
constexpr size_t kDirectPlay3Methods = 47;

// IDirectPlayLobby2's methods; IDirectPlayLobby's are all but the last.
const std::vector<ComInterface::Method> kLobby2 = {
    {"QueryInterface", 2},
    {"AddRef", 0},
    {"Release", 0},
    {"Connect", 3},
    {"CreateAddress", 6},
    {"EnumAddress", 4},
    {"EnumAddressTypes", 4},
    {"EnumLocalApplications", 3},
    {"GetConnectionSettings", 3},
    {"ReceiveLobbyMessage", 5},
    {"RunApplication", 4},
    {"SendLobbyMessage", 4},
    {"SetConnectionSettings", 3},
    {"SetLobbyMessageEvent", 3},
    {"CreateCompoundAddress", 4}, // IDirectPlayLobby2
};

ComInterface makeInterface(const char *name, const char *iid, size_t methods) {
    return {name, iid, std::vector<ComInterface::Method>(kDirectPlay4.begin(), kDirectPlay4.begin() + long(methods))};
}

// DirectPlay's HRESULTs: 0x88770000 and the code dplay.h gives.
constexpr uint32_t dpError(uint32_t code) {
    return 0x88770000u | code;
}
constexpr uint32_t kAlreadyInitialized = dpError(5);
constexpr uint32_t kAccessDenied = dpError(10);
constexpr uint32_t kBufferTooSmall = dpError(30);
constexpr uint32_t kCantAddPlayer = dpError(40);
constexpr uint32_t kInvalidPlayer = dpError(150);
constexpr uint32_t kInvalidGroup = dpError(155);
constexpr uint32_t kNoConnection = dpError(170);
constexpr uint32_t kNoMessages = dpError(190);
constexpr uint32_t kNoSessions = dpError(220);
constexpr uint32_t kSendTooBig = dpError(230);
constexpr uint32_t kTimeout = dpError(240);
constexpr uint32_t kUnavailable = dpError(250);
constexpr uint32_t kCannotCreateServer = dpError(290);
constexpr uint32_t kSessionLost = dpError(310);
constexpr uint32_t kUninitialized = dpError(320);
constexpr uint32_t kNoNewPlayers = dpError(330);
constexpr uint32_t kInvalidPassword = dpError(340);
constexpr uint32_t kUnknownApplication = dpError(1050);
constexpr uint32_t kNotLobbied = dpError(1070);
constexpr uint32_t kUnsupported = kENotImpl;     // DPERR_UNSUPPORTED
constexpr uint32_t kNoAggregation = 0x80040110u; // CLASS_E_NOAGGREGATION

// Flags and message types, from dplay.h.
constexpr uint32_t kOpenJoin = 1;
constexpr uint32_t kOpenCreate = 2;
constexpr uint32_t kEnumAvailable = 1;
constexpr uint32_t kEnumAsync = 0x10;
constexpr uint32_t kEnumStopAsync = 0x20;
constexpr uint32_t kEnumPasswordRequired = 0x40;
constexpr uint32_t kTimedOut = 1; // DPESC_TIMEDOUT
constexpr uint32_t kPlayersLocal = 8;
constexpr uint32_t kPlayersRemote = 0x10;
constexpr uint32_t kPlayersGroup = 0x20;
constexpr uint32_t kPlayersSession = 0x80;
constexpr uint32_t kSessionNewPlayersDisabled = 1;
constexpr uint32_t kSessionMigrateHost = 4;
constexpr uint32_t kSessionNoDataMessages = 0x80;
constexpr uint32_t kSessionSecureServer = 0x100;
constexpr uint32_t kSessionJoinDisabled = 0x20;
constexpr uint32_t kSessionPasswordRequired = 0x400;
constexpr uint32_t kSendGuaranteed = 1;
constexpr uint32_t kSendAsync = 0x200;
constexpr uint32_t kReceiveToPlayer = 2;
constexpr uint32_t kReceiveFromPlayer = 4;
constexpr uint32_t kReceivePeek = 8;
constexpr uint32_t kCapsIsHost = 2;
constexpr uint32_t kCapsLocal = 0x800;      // DPPLAYERCAPS_LOCAL
constexpr uint32_t kDataLocal = 1;          // DPSET_LOCAL and DPGET_LOCAL: this end's own, never sent
constexpr uint32_t kGroupsShortcut = 0x400; // DPENUMGROUPS_SHORTCUT: a group added to another
constexpr uint32_t kTypeGroup = 0;          // DPPLAYERTYPE_GROUP
constexpr uint32_t kTypePlayer = 1;
constexpr uint32_t kSysCreate = 3;
constexpr uint32_t kSysDestroy = 5;
constexpr uint32_t kSysAddToGroup = 7;
constexpr uint32_t kSysDeleteFromGroup = 0x21;
constexpr uint32_t kSysSessionLost = 0x31;
constexpr uint32_t kSysHost = 0x101;
constexpr uint32_t kSysSetData = 0x102;
constexpr uint32_t kSysSetName = 0x103;
constexpr uint32_t kSysSetSessionDesc = 0x104;
constexpr uint32_t kSysAddGroupToGroup = 0x105;
constexpr uint32_t kSysDeleteGroupFromGroup = 0x106;
constexpr uint32_t kSysChat = 0x109;
constexpr uint32_t kSessionDescSize = 0x50;

// What a message may hold: about what a UDP datagram carries unbroken,
// less the protocol's header.
constexpr uint32_t kMaxMessage = 1300;
// The letters taken of a text the program gives: a name, a password, a chat.
constexpr uint32_t kMostText = 256;

// The protocol's timings, in milliseconds.
constexpr uint64_t kResendMs = 250; // doubled each time to one that has gone quiet
constexpr uint64_t kMostResendMs = 2000;
constexpr uint64_t kKeepAliveMs = 1000;
constexpr uint64_t kLostMs = 15000;
// How long an event waits for one link while others wait for the room it
// takes: less than the 2 * kLostMs an end that joined gives its host.
constexpr uint64_t kMostHeldMs = 22500;
constexpr uint64_t kStuckMs = 2000; // how long a link may take over an event before the others go on without it
constexpr uint64_t kEnumEveryMs = 1000;
constexpr uint64_t kFoundForMs = 5000;
constexpr uint64_t kJoinResendMs = 500;
constexpr uint64_t kAskEveryMs = 50;      // how often those who haven't answered are gone through
constexpr uint64_t kJoinTimeoutMs = 5000; // without the other end's first answer
constexpr uint64_t kMostJoinMs = 120000;  // for all of it: twice what the largest takes on a poor line
constexpr uint64_t kCloseMs = 2000;       // Close's wait for what's guaranteed to arrive
constexpr uint64_t kEnumWaitMs = 1500;    // a synchronous EnumSessions' wait when it names none

// What's taken from the network, more than any game has: a stranger, or
// hundreds of them, mustn't use up the memory or the time, nor keep others
// out (docs/common/x86/dplay.md). First what there may be in all.
constexpr size_t kMostLinks = 256;
constexpr size_t kMostMembers = 2048; // with the next, what one who joins is sent: a few MB
constexpr size_t kMostMemberships = 4096;
constexpr size_t kMostFound = 256;
constexpr size_t kMostJoining = 8192;    // twice what a system's buffer for a socket lets through in a quarter second
constexpr std::ptrdiff_t kMostOfIP = 64; // links, or sessions found, with one IP: more than play behind one router
// In bytes: what waits for Receive, which a program may leave for as long
// as a level takes to load, guaranteed (and the system's) and not; and
// what waits to be acknowledged, passed on for others.
constexpr size_t kMostQueuedBytes = 16u << 20;
constexpr size_t kMostLooseBytes = 8u << 20;
constexpr size_t kMostPassedBytes = 8u << 20;
// This end's own: past it, it waits.
constexpr size_t kMostUnackedBytes = 1u << 20;
// What's on its way to an end at once: what a system's buffer for a socket
// holds. What's kept ahead of its turn, of all links', is much more, as ends
// of the protocol's first form send all they have over and over.
constexpr size_t kWindowBytes = 192u << 10;
constexpr size_t kMostEarlyBytes = 4u << 20;
// What an event counts for besides its bytes: its keep here, and that of
// its datagram in the systems' buffers; and for each link it goes over.
constexpr size_t kEventCost = 512;
constexpr size_t kLinkCost = 40;
constexpr size_t kMostEvent = 2048; // larger than any an end sends: a player with names and data
// What's kept of the room for bytes for each link with little of its own:
// some messages waiting for Receive, and one event passed on to every link.
constexpr size_t kQueuedShare = 16u << 10;
constexpr size_t kPassedShare = kMostEvent + kEventCost + kMostLinks * kLinkCost;
// How many datagrams are sent again: some on trust, each time what's on
// its way is late, and some for each event acknowledged. So a line that
// loses many gets all it needs, and a slow one isn't filled with them.
constexpr size_t kResentUnasked = 8;
constexpr size_t kResentForEach = 4;
constexpr size_t kMostResent = 1024; // some windows of small ones
constexpr int kTries = 2;            // before a link has gone quiet: an acknowledgement may be lost too
// The answer to a search is a datagram that goes unbroken. An address that
// asks may be forged, so only so many a second list the players too.
constexpr size_t kMostAnswer = kMaxMessage;
constexpr uint32_t kMostAnswers = 64;
// Nor is an IP sent more a second, in bytes, however many ask in its name.
constexpr size_t kMostToIP = 16u << 10;
constexpr size_t kMostIPs = 8192; // then all are counted afresh: to ask in so many names costs more than it gains
// How long an update may go on, in ms; what's left waits for the next.
constexpr uint64_t kUpdateMs = 15;
// How long a guaranteed message is refused for want of room in the
// program's queue: well within kLostMs, or its sender would give this end up.
constexpr uint64_t kRefuseMs = kLostMs / 2;

uint64_t steadyMs() {
    return uint64_t(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

// Whether there's room for `cost` more of what there may be `most` of, of
// which `all` is taken, `its()` by the link that asks. It goes to whoever
// comes first, but a share more is kept for each link with little.
template<typename Its>
bool roomFor(size_t cost, size_t all, size_t most, size_t share, Its its) {
    return all + cost <= most || (all + cost <= most + kMostLinks * share && its() + cost <= share);
}

/** How much is held of each link's, in bytes mostly, by its number. */
class Held {
public:
    void add(uint32_t link, size_t much) {
        _of[link] += much;
        _all += much;
    }
    void remove(uint32_t link, size_t much) {
        const auto it = _of.find(link);
        it->second -= much;
        _all -= much;
        if (!it->second)
            _of.erase(it);
    }
    size_t of(uint32_t link) const {
        const auto it = _of.find(link);
        return it == _of.end() ? 0 : it->second;
    }
    size_t all() const { return _all; }
    /** The links with the most, as many as hold `much` together. */
    std::set<uint32_t> largest(size_t much) const {
        std::vector<std::pair<size_t, uint32_t>> links;
        for (const auto &[link, held] : _of)
            links.emplace_back(held, link);
        std::stable_sort(links.rbegin(), links.rend());
        std::set<uint32_t> most;
        size_t held = 0;
        for (auto l = links.begin(); l != links.end() && held < much; ++l) {
            most.insert(l->second);
            held += l->first;
        }
        return most;
    }
    void clear() { *this = {}; }

private:
    std::map<uint32_t, size_t> _of;
    size_t _all = 0;
};

using Guid = std::array<uint8_t, 16>;

Guid readGuid(Cpu &c, uint32_t a) {
    Guid g{};
    for (size_t i = 0; i < 16; ++i)
        g[i] = c.read8(a + uint32_t(i));
    return g;
}

void writeGuid(Cpu &c, uint32_t a, const Guid &g) {
    for (size_t i = 0; i < 16; ++i)
        c.write8(a + uint32_t(i), g[i]);
}

Guid randomGuid() {
    static std::mt19937 random{std::random_device{}()};
    Guid g{};
    for (uint8_t &b : g)
        b = uint8_t(random());
    return g;
}

// A string the program gave, ANSI or UTF-16 by the interface it called
// (only its low bytes kept).
std::string readText(Cpu &c, uint32_t a, bool wide) {
    if (!a)
        return {};
    if (!wide)
        return c.string(a, kMostText);
    std::string s;
    for (uint32_t i = 0; i < kMostText; ++i) {
        const uint16_t ch = c.read16(a + 2 * i);
        if (!ch)
            break;
        s += char(ch < 0x100 ? ch : '?');
    }
    return s;
}

uint32_t textBytes(const std::string &s, bool wide) {
    return uint32_t(s.size() + 1) * (wide ? 2 : 1);
}

void writeText(Cpu &c, uint32_t a, const std::string &s, bool wide) {
    if (!wide) {
        c.writeString(a, s, uint32_t(s.size() + 1));
        return;
    }
    for (size_t i = 0; i < s.size(); ++i)
        c.write16(a + 2 * uint32_t(i), uint8_t(s[i]));
    c.write16(a + 2 * uint32_t(s.size()), 0);
}

// The protocol's datagrams: "RvDP", its version, then the kind.
enum Kind : uint8_t {
    kEnumRequest = 1, // application guid
    kSessionFound,    // session, then its players
    kJoin,            // instance guid, password, nonce
    kRefused,         // nonce, HRESULT
    kWelcome,         // nonce, link, session, the host's link
    kReliable,        // sequence, event
    kAck,             // every sequence up to this one
    kData,            // from, to, bytes
    kBye,
    kKeepAlive,
};
// What a reliable datagram carries.
enum Event : uint8_t {
    kEventPlayer = 1, // player: made
    kEventDestroy,    // id
    kEventJoinGroup,  // group, player
    kEventLeaveGroup, // group, player
    kEventSession,    // session
    kEventData,       // from, to, bytes
    kEventSynced,     // the session as it was when joined has all come
    kEventName,       // id, short name, long name
    kEventMemberData, // id, bytes
    kEventSubgroup,   // parent group, group, added (1) or taken out (0)
    kEventChat,       // from, to, text
    kEventPeer,       // link, IP, port: another who joined, where a new host would be
    kEventPeerGone,   // link
};
constexpr uint8_t kVersion = 1;

struct Writer {
    std::vector<uint8_t> b;
    explicit Writer(uint8_t kind) { b = {'R', 'v', 'D', 'P', kVersion, kind}; }
    Writer() = default;
    void u8(uint8_t v) { b.push_back(v); }
    void u32(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            b.push_back(uint8_t(v >> (8 * i)));
    }
    void guid(const Guid &g) { b.insert(b.end(), g.begin(), g.end()); }
    void bytes(const std::vector<uint8_t> &v) {
        u32(uint32_t(v.size()));
        b.insert(b.end(), v.begin(), v.end());
    }
    void text(const std::string &s) { bytes(std::vector<uint8_t>(s.begin(), s.end())); }
};

struct Reader {
    const std::vector<uint8_t> &b;
    size_t at = 0;
    bool ok = true;
    uint8_t u8() {
        if (at + 1 > b.size()) {
            ok = false;
            return 0;
        }
        return b[at++];
    }
    uint32_t u32() {
        if (at + 4 > b.size()) {
            ok = false;
            return 0;
        }
        const uint32_t v = b[at] | b[at + 1] << 8 | b[at + 2] << 16 | uint32_t(b[at + 3]) << 24;
        at += 4;
        return v;
    }
    Guid guid() {
        Guid g{};
        if (at + 16 > b.size()) {
            ok = false;
            return g;
        }
        std::copy(b.begin() + long(at), b.begin() + long(at + 16), g.begin());
        at += 16;
        return g;
    }
    // Bytes and text, no more than an end of ours sends: a longer one fails.
    std::vector<uint8_t> bytes(uint32_t most = kMaxMessage) {
        const uint32_t n = u32();
        if (!ok || n > most || n > b.size() - at) {
            ok = false;
            return {};
        }
        std::vector<uint8_t> v(b.begin() + long(at), b.begin() + long(at + n));
        at += n;
        return v;
    }
    std::string text() {
        const std::vector<uint8_t> v = bytes(kMostText);
        return {v.begin(), v.end()};
    }
};

/** A session as DPSESSIONDESC2 has it. */
struct SessionInfo {
    uint32_t flags = 0;
    Guid instance{};
    Guid application{};
    uint32_t maxPlayers = 0; // 0: no limit
    uint32_t currentPlayers = 0;
    std::array<uint32_t, 4> user{};
    std::string name;
    std::string password; // the host's only; others learn that there is one (flags)

    void write(Writer &w) const {
        w.u32(flags | (password.empty() ? 0 : kSessionPasswordRequired));
        w.guid(instance);
        w.guid(application);
        w.u32(maxPlayers);
        w.u32(currentPlayers);
        for (uint32_t u : user)
            w.u32(u);
        w.text(name);
    }
    void read(Reader &r) {
        flags = r.u32();
        instance = r.guid();
        application = r.guid();
        maxPlayers = r.u32();
        currentPlayers = r.u32();
        for (uint32_t &u : user)
            u = r.u32();
        name = r.text();
    }
    bool full() const { return maxPlayers && currentPlayers >= maxPlayers; }
};

/** What a message or a list tells of a player or group. */
struct MemberInfo {
    uint32_t id = 0;   // its link, and a number in the low 16 bits
    uint32_t link = 0; // whose: the link it was made on
    bool group = false;
    std::string shortName;
    std::string longName;
    std::vector<uint8_t> data;      // shared with everyone (DPSET_REMOTE)
    uint32_t parent = 0;            // the group a group was made in (CreateGroupInGroup)
    uint32_t flags = 0;             // as made: DPPLAYER_SPECTATOR, DPPLAYER_SERVERPLAYER...
    std::vector<uint8_t> localData; // DPSET_LOCAL: this end's alone, never sent

    void write(Writer &w, bool withData = true) const {
        w.u32(id);
        w.u32(link);
        w.u8(group ? 1 : 0);
        w.text(shortName);
        w.text(longName);
        w.bytes(withData ? data : std::vector<uint8_t>());
    }
    void read(Reader &r) {
        id = r.u32();
        link = r.u32();
        group = r.u8() != 0;
        shortName = r.text();
        longName = r.text();
        data = r.bytes();
    }
};

/** A player or group of the session. */
struct Member : MemberInfo {
    std::set<uint32_t> members;      // a group's players, and the groups added to it (AddGroupToGroup)
    std::map<uint32_t, uint32_t> in; // the groups it's in, and the link that put it there
    uint32_t event = 0;              // a local player's Win32 event, set when a message comes for it
};

/** A message waiting for Receive: the program's own, or the system's. */
struct Message {
    uint32_t from = 0; // 0: the system's (DPID_SYSMSG)
    uint32_t to = 0;
    std::vector<uint8_t> data;
    uint32_t type = 0;  // a system message's DPSYS_ type
    bool loose = false; // it wasn't guaranteed
    uint32_t link = 0;  // whose doing it is: its sender's, or the link a guaranteed one came by
    MemberInfo member;  // the player or group it's about
    uint32_t group = 0; // the group of a membership, or a chat's group
    uint32_t currentPlayers = 0;
    uint32_t chatTo = 0; // the player a chat was sent to, if it went to one
    std::string text;    // a chat's
    SessionInfo session; // DPSYS_SETSESSIONDESC's

    /** The memory it takes, near enough. */
    size_t held() const {
        return sizeof *this + data.size() + member.shortName.size() + member.longName.size() + member.data.size() +
               member.localData.size() + text.size() + session.name.size();
    }
};

/** An event a link hasn't acknowledged. */
struct Outgoing {
    std::shared_ptr<const std::vector<uint8_t>> event; // shared by the links it goes over
    uint32_t origin = 0;                               // the link whose it is
    uint64_t queuedMs = 0;
    uint64_t firstSentMs = 0;
    uint64_t sentMs = 0;
};

/** What an event counts for, on its way or ahead of its turn. */
size_t costOf(const std::vector<uint8_t> &event) {
    return event.size() + kEventCost;
}

/** The other end of a session: the host, for one who joined; each who joined, for the host. */
struct Link {
    net::Address address;
    bool answered = false; // it has acknowledged something, so its address isn't made up
    uint32_t acked = 0;    // the last event it acknowledged; `unacked` holds those after it
    std::deque<Outgoing> unacked;
    Held waiting;       // their bytes, by whose they are
    bool stuck = false; // it hasn't acknowledged one for kStuckMs, nor caught up since
    size_t sent = 0;    // how many of them, from the first, are on their way, and their cost
    size_t sentBytes = 0;
    uint64_t resendMs = kResendMs;
    size_t mayResend = 0; // how many datagrams may be sent again
    int tries = 0;        // how often the first was late since it acknowledged anything
    uint64_t tookMs = 0;  // when it last acknowledged something, or had nothing to
    bool owed = false;    // an acknowledgement, of what has come
    uint32_t nextReceive = 1;
    std::map<uint32_t, std::vector<uint8_t>> early; // arrived ahead of their turn, or waiting for room
    size_t earlyBytes = 0;
    uint64_t heardMs = 0;
    uint64_t sentMs = 0;
    bool viaListen = false; // reached on a migrated host's second socket, DirectPlay's port
    // One who joined: how far it has been told of the session.
    enum class Told { kNothing, kPeers, kMembers, kMemberships, kAll } told = Told::kAll;
    uint32_t toldTo = 0;   // the link, member or group
    uint32_t toldToIn = 0; // of the group's members
};

/**
 * One who was welcomed and hasn't answered yet. Its address may be made up,
 * so it's no link till it does, and takes none of their room.
 */
struct Joining {
    uint32_t nonce = 0; // its join's
    uint32_t link = 0;  // the number it will have
    uint64_t welcomedMs = 0;
    uint64_t sentMs = 0;
    bool viaListen = false; // as a Link's
};

/** A session found by EnumSessions. */
struct Found {
    SessionInfo session;
    std::vector<MemberInfo> players;
    net::Address host;
    uint64_t heardMs = 0;
    bool again = false; // heard of more than once
};

} // namespace

struct DirectPlay::State {
    ComHost com;
    ComInterface directPlay2 = makeInterface("IDirectPlay2", kIidDirectPlay2, kDirectPlay2Methods);
    ComInterface directPlay2A = makeInterface("IDirectPlay2A", kIidDirectPlay2A, kDirectPlay2Methods);
    ComInterface directPlay3 = makeInterface("IDirectPlay3", kIidDirectPlay3, kDirectPlay3Methods);
    ComInterface directPlay3A = makeInterface("IDirectPlay3A", kIidDirectPlay3A, kDirectPlay3Methods);
    ComInterface directPlay4 = makeInterface("IDirectPlay4", kIidDirectPlay4, kDirectPlay4.size());
    ComInterface directPlay4A = makeInterface("IDirectPlay4A", kIidDirectPlay4A, kDirectPlay4.size());
    ComInterface lobby = {"IDirectPlayLobby", kIidLobby, {kLobby2.begin(), kLobby2.end() - 1}};
    ComInterface lobbyA = {"IDirectPlayLobbyA", kIidLobbyA, {kLobby2.begin(), kLobby2.end() - 1}};
    ComInterface lobby2 = {"IDirectPlayLobby2", kIidLobby2, kLobby2};
    ComInterface lobby2A = {"IDirectPlayLobby2A", kIidLobby2A, kLobby2};
    DirectPlay &owner;
    std::recursive_mutex lock;
    std::vector<std::weak_ptr<ComObject>> objects;
    DirectPlay::Traffic traffic;
    std::atomic<bool> inSession{false};
    State(Win32Process &p, DirectPlay &o) : com(p), owner(o) {}
};

namespace {

class Play : public ComObject {
public:
    DirectPlay::State *s = nullptr;

    const ComInterface *query(const std::string &iid) override {
        for (const ComInterface *f :
             {&s->directPlay4A, &s->directPlay4, &s->directPlay3A, &s->directPlay3, &s->directPlay2A, &s->directPlay2})
            if (iid == f->iid)
                return f;
        return nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    void update();
    bool open() const { return _role == Role::kHost || _role == Role::kJoined; }

private:
    enum class Role { kNone, kHost, kJoining, kJoined };
    enum class MemberKind { kPlayer, kGroup };
    bool _connection = false; // InitializeConnection called
    // The host its address named, the only one to look for sessions at; empty: wherever the network says.
    std::string _searchHost;
    std::unique_ptr<net::UdpSocket> _socket;
    // A host by migration's second socket, on DirectPlay's port, where
    // those still to join look for it; null if the port can't be had.
    std::unique_ptr<net::UdpSocket> _listen;
    bool _viaListen = false; // the datagram being answered came to _listen
    Role _role = Role::kNone;
    SessionInfo _session;
    std::map<uint32_t, Member> _members;
    uint32_t _players = 0; // how many of them aren't groups
    Held _memberships;     // how many each link made
    uint32_t _myLink = 0;
    uint32_t _hostLink = 0; // the host's link number; one who joined reaches it as _links[1]
    uint32_t _lastLink = 1; // the last given; the first host is link 1
    uint32_t _lastId = 0;
    // Events not acknowledged, by the link whose they are; each counts till
    // the last link lets go of it, so it's here before them.
    Held _unacked;
    std::map<uint32_t, Link> _links;
    std::map<net::Address, Joining> _joining;
    uint64_t _askedMs = 0; // when they were last asked again
    // One who joined: the others who joined, by link, as the host has them.
    std::map<uint32_t, net::Address> _peers;
    std::deque<Message> _queue;
    Held _kept;               // the guaranteed messages in it and the system's, by the link whose they are
    Held _loose;              // the others
    uint64_t _refusingMs = 0; // since when there was no room for the first and nothing has been read; 0: something has
    bool _synced = false;
    bool _lost = false;
    // Joining: the nonce sent, the host, and its refusal if it refused.
    uint32_t _joinNonce = 0;
    net::Address _joinHost;
    uint32_t _refusal = 0;
    // Enumerating.
    std::map<Guid, Found> _found;
    uint64_t _enumSentMs = 0;
    bool _enumerating = false;
    Guid _enumApplication{};
    // In the second _answersAt: how many searches were answered, and the
    // bytes sent to addresses that may be made up, by their IP.
    uint64_t _answersAt = 0;
    uint32_t _answers = 0;
    std::map<uint32_t, uint32_t> _sentToIPs;
    bool _heldUp = false; // something waits for room among what isn't acknowledged
    uint64_t _until = 0;  // when this update, or this call's sending, should end

    bool wide(const ComInterface &iface) const {
        return &iface == &s->directPlay4 || &iface == &s->directPlay3 || &iface == &s->directPlay2;
    }
    Win32Process &process() const { return s->com.process(); }
    uint32_t alloc(uint32_t size) { return process().memory().alloc(std::max(size, 4u)); }
    void free(uint32_t a) { process().memory().free(a); }

    // Calls.
    uint32_t enumConnections(Cpu &c, bool wide);
    uint32_t initializeConnection(Cpu &c);
    uint32_t enumSessions(Cpu &c, bool wide);
    uint32_t open(Cpu &c, bool wide);
    uint32_t secureOpen(Cpu &c, bool wide);
    uint32_t close();
    uint32_t createMember(Cpu &c, bool wide, MemberKind kind, bool inGroup);
    uint32_t destroyMember(uint32_t id, bool group);
    uint32_t changeMembership(uint32_t group, uint32_t id, MemberKind kind, bool join);
    uint32_t enumPlayers(Cpu &c, bool wide);
    uint32_t enumGroups(Cpu &c, bool wide);
    uint32_t enumGroupsInGroup(Cpu &c, bool wide);
    uint32_t enumGroupPlayers(Cpu &c, bool wide);
    uint32_t enumerate(Cpu &c, bool wide, uint32_t callback, uint32_t context,
                       const std::vector<std::pair<MemberInfo, uint32_t>> &list);
    uint32_t getSessionDesc(Cpu &c, bool wide);
    uint32_t setSessionDesc(Cpu &c, bool wide);
    uint32_t getCaps(Cpu &c);
    uint32_t getPlayerCaps(Cpu &c);
    uint32_t getData(Cpu &c, bool group);
    uint32_t setData(Cpu &c, bool group);
    uint32_t getName(Cpu &c, bool wide, bool group);
    uint32_t setName(Cpu &c, bool wide, bool group);
    uint32_t getPlayerAddress(Cpu &c, bool wide);
    uint32_t getFlags(Cpu &c, bool group);
    uint32_t getGroupParent(Cpu &c);
    uint32_t getPlayerAccount(Cpu &c);
    uint32_t send(Cpu &c);
    uint32_t sendEx(Cpu &c);
    uint32_t sendChat(Cpu &c, bool wide);
    uint32_t receive(Cpu &c, bool wide);
    uint32_t getMessageCount(Cpu &c);
    uint32_t onlyGroup(uint32_t group);

    // Memory the program reads.
    static uint32_t nameBytes(const MemberInfo &m, bool wide);
    static void writeNameAt(Cpu &c, uint32_t a, const MemberInfo &m, bool wide);
    uint32_t writeName(Cpu &c, const MemberInfo &m, bool wide); // a DPNAME, freed by the caller
    uint32_t sessionDescBytes(const SessionInfo &d, bool wide) const;
    void writeSessionDesc(Cpu &c, uint32_t a, const SessionInfo &d, bool wide);
    SessionInfo readSessionDesc(Cpu &c, uint32_t a, bool wide);
    uint32_t systemBytes(const Message &m, bool wide) const;
    void writeSystem(Cpu &c, uint32_t a, const Message &m, bool wide);
    void writeCaps(Cpu &c, uint32_t a, uint32_t flags) const;

    // The network.
    bool openSocket(uint16_t port);
    bool viaListen(const net::Address &to) const;
    void sendBytes(const net::Address &to, const std::vector<uint8_t> &b, bool viaListen);
    void sendTo(const net::Address &to, const Writer &w);
    // An event over `links`, counted as `origin`'s till they've acknowledged it.
    void sendReliable(const std::vector<uint32_t> &links, const Writer &event, uint32_t origin);
    void sendEventToAll(const Writer &event, uint32_t origin); // but `origin` itself
    void share(const Writer &event, uint32_t origin);
    void transmit(Link &l, size_t index); // unacked[index]
    void sendNext(Link &l);
    void resend(Link &l); // what may have been lost
    void acknowledged(Link &l, uint32_t upTo);
    bool gone(const Link &l) const; // it's silent, or so slow that it holds everyone up
    // Something small for an end to acknowledge before anything else goes to
    // it, as the address may be made up: a peer event it passes over, being
    // about itself or sent to a host.
    void probe(uint32_t link, uint32_t number);
    void probe(const net::Address &to, Joining &j);
    void askAgain();                 // those who haven't answered yet
    void tell(uint32_t id, Link &l); // more of the session, to one who joined
    Writer nextToTell(Link &l) const;
    void receiveAll(net::UdpSocket *socket, bool listen);
    void handle(const net::Address &from, const std::vector<uint8_t> &packet);
    void keepEvent(Link &l, uint32_t seq, std::vector<uint8_t> event);
    // For an event of a link's ahead of its turn: whoever has the most of
    // them gives up its last, which come again; false if that's the link itself.
    bool makeEarlyRoom(const Link &l, size_t cost);
    void takeEvents(uint32_t link); // those whose turn it is
    // Whether there's room to take an event of a link's, and for one that costs so much to pass on.
    bool canTake(uint32_t link, const std::vector<uint8_t> &event);
    bool canPassOn(uint32_t link, size_t cost) const;
    void handleEvent(uint32_t link, const std::vector<uint8_t> &event);
    void handleJoin(const net::Address &from, Reader &r);
    void letIn(const net::Address &from); // one who was welcomed and has answered
    bool taken(uint32_t link) const;      // the number
    uint32_t freeLink();
    void answerSearch(const net::Address &from, Reader &r);
    // To an address that may be made up; false if its IP has been sent enough this second.
    bool answer(const net::Address &to, const Writer &w);
    void sessionFound(const net::Address &from, Reader &r);
    void route(uint32_t origin, uint32_t from, uint32_t to, const std::vector<uint8_t> &data, bool guaranteed,
               bool chat);
    void linkLost(uint32_t link);
    void migrate();
    bool addMember(const Member &m, uint32_t origin); // false if there's no room for it
    void removeMember(uint32_t id, uint32_t origin);  // and, for a group, the groups in it
    bool removeOne(uint32_t id, uint32_t origin);     // whether it was a group
    // A player or group into or out of a group; false if there's no room for it, or no such two.
    bool membership(uint32_t group, uint32_t id, MemberKind kind, bool join, uint32_t origin);
    void changed(uint8_t event, uint32_t id, uint32_t origin);
    // To the program: `origin` is the link whose doing it is.
    void post(const Message &m, uint32_t origin);
    bool queueRoom(uint32_t link); // for a guaranteed message, or the system's
    bool stoppedReading() const { return _refusingMs && nowMs() - _refusingMs > kRefuseMs; }
    template<typename Which>
    void dropMessages(Which which);
    uint32_t linkOf(const net::Address &a) const;
    const net::Address *addressOf(uint32_t link) const;
    void sendEnumRequests();
    void wait() const;
    void reset();
    void log(const std::string &line) const {
        if (s->owner.log)
            s->owner.log(line);
    }
    uint64_t nowMs() const { return s->owner.clock ? s->owner.clock() : steadyMs(); }
    bool inTime() const { return nowMs() < _until; }
    // Whether it's open for a change of this end's, or a guaranteed message:
    // waits, as DirectPlay's own calls did on TCP, while too many aren't
    // acknowledged. A link that takes too few is lost, which ends it.
    bool openForChange();
    // Whether one more player, group or membership goes in, of what there
    // may be `most` of. One who joined goes by what the host has let in.
    template<typename Its>
    bool mayAdd(size_t all, size_t most, uint32_t origin, Its its) const {
        const size_t share = most / 4 / kMostLinks;
        return _role == Role::kHost || origin == _myLink ? roomFor(1, all, most, share, its)
                                                         : all < most + kMostLinks * share;
    }
    bool local(const MemberInfo &m) const { return m.link == _myLink; }
    // No more players may be made; a session of no most (0) is never full.
    bool full() const { return _session.maxPlayers && _players >= _session.maxPlayers; }
    uint32_t closed() const { return _lost ? kSessionLost : kNoConnection; }
    // The player or group `id`, if it's of `kind`; null if not.
    Member *find(uint32_t id, MemberKind kind);
};

// The memory a DirectPlay address of the TCP/IP connection takes: its total
// size, and the service provider.
constexpr uint32_t kConnectionBytes = 2 * 20 + 4 + 16;

// A DirectPlay address's chunks naming its size (`total`) and the TCP/IP
// service provider; others may follow.
void writeConnection(Cpu &c, uint32_t a, uint32_t total) {
    ComHost::writeGuid(c, a, kAddressTotalSize);
    c.write32(a + 16, 4);
    c.write32(a + 20, total);
    ComHost::writeGuid(c, a + 24, kAddressServiceProvider);
    c.write32(a + 40, 16);
    ComHost::writeGuid(c, a + 44, kTcpIp);
}

std::string ipText(uint32_t ip) {
    return std::to_string(ip >> 24) + "." + std::to_string(ip >> 16 & 0xff) + "." + std::to_string(ip >> 8 & 0xff) +
           "." + std::to_string(ip & 0xff);
}

uint32_t Play::enumConnections(Cpu &c, bool wide) {
    const uint32_t callback = c.arg(2);
    const uint32_t context = c.arg(3);
    if (!s->owner.network.open)
        return kSOk;
    // EnumConnectionsCallback(guid*, connection, size, DPNAME*, flags, context)
    const uint32_t guid = alloc(16);
    const uint32_t address = alloc(kConnectionBytes);
    ComHost::writeGuid(c, guid, kTcpIp);
    writeConnection(c, address, kConnectionBytes);
    MemberInfo named;
    named.shortName = "TCP/IP (Internet and local network)";
    const uint32_t name = writeName(c, named, wide);
    uint32_t keepGoing = 0;
    const Error e =
        c.call(callback, {guid, address, kConnectionBytes, name, 1 /* DPCONNECTION_DIRECTPLAY */, context}, keepGoing);
    free(name);
    free(address);
    free(guid);
    return e ? kEFail : kSOk;
}

uint32_t Play::initializeConnection(Cpu &c) {
    const uint32_t address = c.arg(1);
    if (_connection)
        return kAlreadyInitialized;
    if (!s->owner.network.open || !c.valid(address, 20))
        return kUnavailable;
    // Its chunks, after one saying how large it is: a GUID naming each, its size, its data.
    bool tcpIp = false;
    std::string host;
    for (uint32_t at = address, n = 0; n < 8 && c.valid(at, 20); ++n) {
        if (ComHost::guid(c, address) == kAddressTotalSize && at - address >= c.read32(address + 20))
            break;
        const std::string type = ComHost::guid(c, at);
        const uint32_t size = c.read32(at + 16);
        if (!c.valid(at + 20, size))
            return kUnavailable;
        if (type == kAddressServiceProvider && size == 16) {
            if (ComHost::guid(c, at + 20) != kTcpIp)
                return kUnavailable;
            tcpIp = true;
        } else if ((type == kAddressInet || type == kAddressInetW) && size) {
            host = readText(c, at + 20, type == kAddressInetW);
        }
        at += 20 + size;
    }
    if (!tcpIp)
        return kUnavailable;
    _connection = true;
    _searchHost = host;
    log("looks for sessions " + (host.empty() ? "nearby" : "at " + host));
    return kSOk;
}

bool Play::openSocket(uint16_t port) {
    if (_socket && (port == 0 || _socket->port() == port))
        return true;
    _socket = s->owner.network.open ? s->owner.network.open(port) : nullptr;
    return _socket != nullptr;
}

bool Play::viaListen(const net::Address &to) const {
    if (const uint32_t l = linkOf(to))
        return _links.at(l).viaListen;
    const auto j = _joining.find(to);
    return j != _joining.end() ? j->second.viaListen : _viaListen;
}

void Play::sendBytes(const net::Address &to, const std::vector<uint8_t> &b, bool viaListen) {
    net::UdpSocket *socket = viaListen && _listen ? _listen.get() : _socket.get();
    if (socket && socket->send(to, b))
        ++s->traffic.sent;
}

void Play::sendTo(const net::Address &to, const Writer &w) {
    sendBytes(to, w.b, viaListen(to));
}

void Play::sendEnumRequests() {
    Writer w(kEnumRequest);
    w.guid(_enumApplication);
    if (_searchHost.empty()) {
        for (const net::Address &a : s->owner.network.search)
            sendTo(a, w);
    } else {
        uint32_t ip = 0;
        if (s->owner.network.resolve && s->owner.network.resolve(_searchHost, ip))
            sendTo({ip, kDirectPlayPort}, w);
    }
    _enumSentMs = nowMs();
}

uint32_t Play::enumSessions(Cpu &c, bool wide) {
    const uint32_t desc = c.arg(1);
    uint32_t timeout = c.arg(2);
    const uint32_t callback = c.arg(3);
    const uint32_t context = c.arg(4);
    const uint32_t flags = c.arg(5);
    if (!_connection)
        return kUninitialized;
    if (flags & kEnumStopAsync) {
        _enumerating = false;
        return kSOk;
    }
    if (!c.valid(desc, kSessionDescSize))
        return kEInvalidArg;
    if (!openSocket(0))
        return kNoConnection;
    _enumApplication = readGuid(c, desc + 0x18);
    _enumerating = (flags & kEnumAsync) != 0;
    update();
    if (nowMs() - _enumSentMs >= kEnumEveryMs)
        sendEnumRequests();
    if (!(flags & kEnumAsync)) {
        const uint64_t until = nowMs() + (timeout ? timeout : kEnumWaitMs);
        while (nowMs() < until) {
            wait();
            update();
        }
    }
    const uint64_t now = nowMs();
    std::erase_if(_found, [&](const auto &f) { return now - f.second.heardMs > kFoundForMs; });
    const Guid none{};
    // What's found may change while the callback runs, as the network is answered then too.
    std::vector<SessionInfo> list;
    for (const auto &[instance, f] : _found) {
        const SessionInfo &d = f.session;
        if (_enumApplication != none && d.application != _enumApplication)
            continue;
        if ((flags & kEnumAvailable) && (d.full() || (d.flags & (kSessionNewPlayersDisabled | kSessionJoinDisabled))))
            continue;
        if ((d.flags & kSessionPasswordRequired) && !(flags & kEnumPasswordRequired))
            continue;
        list.push_back(d);
    }
    const uint32_t timeoutAt = alloc(4);
    c.write32(timeoutAt, timeout);
    for (const SessionInfo &d : list) {
        const uint32_t a = alloc(sessionDescBytes(d, wide));
        writeSessionDesc(c, a, d, wide);
        uint32_t keepGoing = 0;
        const Error e = c.call(callback, {a, timeoutAt, 0, context}, keepGoing);
        free(a);
        if (e || !keepGoing) {
            free(timeoutAt);
            return e ? kEFail : kSOk;
        }
    }
    uint32_t ignored = 0;
    const Error e = c.call(callback, {0, timeoutAt, kTimedOut, context}, ignored);
    free(timeoutAt);
    return e ? kEFail : kSOk;
}

void Play::wait() const {
    if (s->owner.waiting)
        s->owner.waiting();
    else
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
}

uint32_t Play::open(Cpu &c, bool wide) {
    const uint32_t desc = c.arg(1);
    const uint32_t flags = c.arg(2);
    if (!_connection)
        return kUninitialized;
    if (_role != Role::kNone)
        return kAlreadyInitialized;
    if (!c.valid(desc, kSessionDescSize))
        return kEInvalidArg;
    if (flags & kOpenCreate) {
        if (!openSocket(kDirectPlayPort))
            return kCannotCreateServer;
        _session = readSessionDesc(c, desc, wide);
        _session.instance = randomGuid();
        _session.currentPlayers = 0;
        _role = Role::kHost;
        _myLink = 1;
        _hostLink = 1;
        _synced = true;
        _lost = false;
        _enumerating = false;
        log("hosting \"" + _session.name + "\" on port " + std::to_string(_socket->port()));
        return kSOk;
    }
    if (!(flags & kOpenJoin))
        return kEInvalidArg;
    const auto found = _found.find(readGuid(c, desc + 8));
    if (found == _found.end())
        return kNoSessions;
    if (!openSocket(0))
        return kNoConnection;
    _joinHost = found->second.host;
    _joinNonce = uint32_t(std::random_device{}()) | 1;
    _refusal = 0;
    _role = Role::kJoining;
    _synced = false;
    _lost = false;
    const std::string password = readText(c, c.read32(desc + 0x34), wide);
    Writer w(kJoin);
    w.guid(found->first);
    w.text(password);
    w.u32(_joinNonce);
    const uint64_t start = nowMs();
    uint64_t sent = 0;
    uint64_t cameMs = start; // when the last of the session came
    uint32_t next = 0;
    while (true) {
        const uint64_t now = nowMs();
        if (const auto host = _links.find(1); host != _links.end() && host->second.nextReceive != next) {
            next = host->second.nextReceive;
            cameMs = now;
        }
        if (_role == Role::kJoined && _synced) {
            // It was let in with it: a host by migration asks it of those still to join.
            _session.password = password;
            _enumerating = false;
            log("joined \"" + _session.name + "\" at " + _joinHost.toString());
            return kSOk;
        }
        if (_refusal || now - cameMs > (_role == Role::kJoined ? kLostMs : kJoinTimeoutMs) ||
            now - start > kMostJoinMs) {
            const uint32_t r = _refusal ? _refusal : kTimeout;
            if (_role == Role::kJoined) {
                Writer bye(kBye);
                sendTo(_joinHost, bye);
            }
            reset();
            return r;
        }
        if (_role == Role::kJoining && now - sent >= kJoinResendMs) {
            sendTo(_joinHost, w);
            sent = now;
        }
        wait();
        update();
    }
}

uint32_t Play::secureOpen(Cpu &c, bool wide) {
    // SecureOpen(desc, flags, security, credentials): without security,
    // Open; a secure session it can't make. Credentials for a session
    // without security aren't asked for.
    const uint32_t desc = c.arg(1);
    const uint32_t flags = c.arg(2);
    const uint32_t security = c.arg(3);
    if ((flags & kOpenCreate) && (security || (c.valid(desc, 8) && (c.read32(desc + 4) & kSessionSecureServer))))
        return kUnsupported;
    return open(c, wide);
}

void Play::reset() {
    _role = Role::kNone;
    _members.clear();
    _players = 0;
    _memberships.clear();
    _links.clear();
    _joining.clear();
    _peers.clear();
    _listen.reset();
    _queue.clear();
    _kept.clear();
    _loose.clear();
    _refusingMs = 0;
    _myLink = 0;
    _hostLink = 0;
    _lastLink = 1;
    _synced = false;
    _joinNonce = 0;
}

uint32_t Play::close() {
    // What was sent guaranteed by now has a little time to arrive, as the system gave it with TCP.
    const uint64_t until = nowMs() + kCloseMs;
    std::map<uint32_t, uint32_t> last;
    for (const auto &[id, link] : _links)
        last[id] = link.acked + uint32_t(link.unacked.size());
    const auto onItsWay = [&](const auto &link) { return link.second.acked < last[link.first]; };
    while (open() && std::any_of(_links.begin(), _links.end(), onItsWay) && nowMs() < until) {
        wait();
        update();
    }
    if (open())
        log("left the session");
    Writer bye(kBye);
    for (const auto &[id, link] : _links)
        sendTo(link.address, bye);
    for (const auto &[address, j] : _joining)
        sendTo(address, bye);
    reset();
    _lost = false;
    _socket.reset();
    return kSOk;
}

bool Play::openForChange() {
    _until = nowMs() + kUpdateMs;
    // With no more room for what comes to it, the program has to get back to
    // reading: ends that all send much at once would wait for each other.
    while (open() && _unacked.of(_myLink) >= (_refusingMs ? kMostQueuedBytes : kMostUnackedBytes)) {
        _heldUp = true;
        wait();
        update();
    }
    return open();
}

Member *Play::find(uint32_t id, MemberKind kind) {
    const auto it = _members.find(id);
    if (it == _members.end() || it->second.group != (kind == MemberKind::kGroup))
        return nullptr;
    return &it->second;
}

uint32_t Play::createMember(Cpu &c, bool wide, MemberKind kind, bool inGroup) {
    // CreatePlayer(id*, DPNAME*, event, data, size, flags),
    // CreateGroup(id*, DPNAME*, data, size, flags), and
    // CreateGroupInGroup(parent, id*, DPNAME*, data, size, flags).
    const bool group = kind == MemberKind::kGroup;
    const uint32_t at = inGroup ? 2 : 1;
    const uint32_t out = c.arg(at);
    const uint32_t name = c.arg(at + 1);
    const uint32_t event = group ? 0 : c.arg(at + 2);
    const uint32_t data = c.arg(group ? at + 2 : at + 3);
    const uint32_t size = c.arg(group ? at + 3 : at + 4);
    const uint32_t flags = c.arg(group ? at + 4 : at + 5);
    if (!openForChange())
        return closed();
    if (!c.valid(out, 4) || (size && !c.valid(data, size)))
        return kEInvalidArg;
    if (inGroup && !find(c.arg(1), MemberKind::kGroup))
        return kInvalidGroup;
    if (!group && full())
        return kCantAddPlayer;
    if (size > kMaxMessage)
        return kSendTooBig;
    do {
        _lastId = _lastId % 0xffff + 1;
    } while (_members.count(_myLink << 16 | _lastId));
    Member m;
    m.id = _myLink << 16 | _lastId;
    m.link = _myLink;
    m.group = group;
    m.parent = inGroup ? c.arg(1) : 0;
    m.flags = flags & ~kPlayersLocal;
    if (name && c.valid(name, 16)) {
        m.shortName = readText(c, c.read32(name + 8), wide);
        m.longName = readText(c, c.read32(name + 12), wide);
    }
    for (uint32_t i = 0; i < size; ++i)
        m.data.push_back(c.read8(data + i));
    m.event = event;
    if (!addMember(m, _myLink))
        return kCantAddPlayer;
    if (event) // tracked, so a wait on it finds it unset until a message comes
        process().trackEvent(event);
    c.write32(out, m.id);
    return kSOk;
}

void Play::share(const Writer &event, uint32_t origin) {
    // The host passes a change on to all but whose it was; one who joined
    // tells the host of its own.
    if (_role == Role::kHost)
        sendEventToAll(event, origin);
    else if (origin == _myLink)
        sendReliable({1}, event, origin);
}

template<typename Which>
void Play::dropMessages(Which which) {
    std::erase_if(_queue, [&](const Message &m) {
        const bool drop = which(m);
        if (drop)
            (m.loose ? _loose : _kept).remove(m.link, m.held());
        return drop;
    });
}

bool Play::queueRoom(uint32_t link) {
    const bool room = roomFor(sizeof(Message) + kMostEvent, _kept.all(), kMostQueuedBytes, kQueuedShare,
                              [&] { return _kept.of(link); });
    if (!room && !_refusingMs)
        _refusingMs = nowMs();
    return room;
}

void Play::post(const Message &m, uint32_t origin) {
    // At an end that joined all come by the host's link, whoever sent them.
    const uint32_t link = _members.count(m.from) ? m.from >> 16 : origin;
    if (m.loose) {
        // A flood pushes out its own: those of whoever has the most waiting,
        // and enough of them that it isn't gone through again for each.
        if (_loose.all() >= kMostLooseBytes) {
            const std::set<uint32_t> most = _loose.largest(kMostLooseBytes / 16);
            dropMessages([&](const Message &q) { return q.loose && most.count(q.link); });
        }
    } else if (!queueRoom(link)) {
        if (origin == _myLink)
            return;
        // Others' were let in by canTake, or tell of a link's end, and are
        // kept while the program may yet read them. Then they push out those
        // of whoever has the most, as above.
        if (stoppedReading()) {
            const std::set<uint32_t> most = _kept.largest(kMostQueuedBytes / 16);
            if (most.count(link))
                return;
            dropMessages([&](const Message &q) { return !q.loose && most.count(q.link); });
        }
    }
    _queue.push_back(m);
    _queue.back().link = link;
    (m.loose ? _loose : _kept).add(link, m.held());
    // A player's event is set by a message for it; the system's are for all.
    for (auto p = _members.lower_bound(_myLink << 16); p != _members.end() && local(p->second); ++p)
        if (p->second.event && (m.to == 0 || m.to == p->first))
            process().setEvent(p->second.event);
}

Writer playerEvent(const Member &m) {
    // A group's parent and the flags follow the player as it was, which a
    // peer that doesn't know them passes over.
    Writer event;
    event.u8(kEventPlayer);
    m.write(event);
    event.u32(m.parent);
    event.u32(m.flags);
    return event;
}

Writer destroyEvent(uint32_t id) {
    Writer event;
    event.u8(kEventDestroy);
    event.u32(id);
    return event;
}

Writer membershipEvent(uint32_t group, const Member &m, bool join) {
    Writer event;
    event.u8(m.group ? kEventSubgroup : join ? kEventJoinGroup : kEventLeaveGroup);
    event.u32(group);
    event.u32(m.id);
    if (m.group)
        event.u8(join ? 1 : 0);
    return event;
}

Writer sessionEvent(const SessionInfo &session) {
    Writer event;
    event.u8(kEventSession);
    session.write(event);
    return event;
}

// Where another who joined is, for a new host should this one go.
Writer peerEvent(uint32_t link, const net::Address &a) {
    Writer event;
    event.u8(kEventPeer);
    event.u32(link);
    event.u32(a.ip);
    event.u32(a.port);
    return event;
}

bool Play::addMember(const Member &m, uint32_t origin) {
    const auto its = [&] {
        return size_t(std::count_if(_members.begin(), _members.end(),
                                    [&](const auto &other) { return other.second.link == m.link; }));
    };
    if (!mayAdd(_members.size(), kMostMembers, origin, its))
        return false;
    _members[m.id] = m;
    _players += m.group ? 0 : 1;
    log(std::string(m.group ? "group " : "player ") + std::to_string(m.id) + " \"" + m.shortName + "\" made" +
        (origin == _myLink ? " here" : ""));
    if (_role == Role::kHost)
        _session.currentPlayers = _players;
    share(playerEvent(m), origin);
    if (origin != _myLink && _synced) {
        Message msg;
        msg.type = kSysCreate;
        msg.member = m;
        msg.currentPlayers = _players;
        post(msg, origin);
    }
    return true;
}

uint32_t Play::destroyMember(uint32_t id, bool group) {
    if (!openForChange())
        return closed();
    const Member *m = find(id, group ? MemberKind::kGroup : MemberKind::kPlayer);
    if (!m || !local(*m))
        return group ? kInvalidGroup : kInvalidPlayer;
    removeMember(id, _myLink);
    return kSOk;
}

void Play::removeMember(uint32_t id, uint32_t origin) {
    // A group's own groups go with it, at each end alike.
    std::vector<uint32_t> going = {id};
    while (!going.empty()) {
        const uint32_t next = going.back();
        going.pop_back();
        if (!removeOne(next, origin))
            continue;
        const size_t from = going.size();
        for (const auto &[cid, child] : _members)
            if (child.group && child.parent == next)
                going.push_back(cid);
        std::reverse(going.begin() + std::ptrdiff_t(from), going.end()); // the lowest first
    }
}

bool Play::removeOne(uint32_t id, uint32_t origin) {
    const auto it = _members.find(id);
    if (it == _members.end())
        return false;
    const Member m = std::move(it->second);
    _members.erase(it);
    _players -= m.group ? 0 : 1;
    log(std::string(m.group ? "group " : "player ") + std::to_string(id) + " \"" + m.shortName + "\" gone");
    for (const auto &[group, by] : m.in) {
        _members.at(group).members.erase(id);
        _memberships.remove(by, 1);
    }
    for (uint32_t member : m.members) {
        const auto in = _members.at(member).in.extract(id);
        _memberships.remove(in.mapped(), 1);
    }
    if (_role == Role::kHost)
        _session.currentPlayers = _players;
    share(destroyEvent(id), origin);
    if (origin != _myLink && _synced) {
        Message msg;
        msg.type = kSysDestroy;
        msg.member = m;
        post(msg, origin);
    }
    if (local(m))
        dropMessages([&](const Message &q) { return q.type == 0 && q.to == id; });
    return m.group;
}

uint32_t Play::changeMembership(uint32_t group, uint32_t id, MemberKind kind, bool join) {
    if (!openForChange())
        return closed();
    const Member *g = find(group, MemberKind::kGroup);
    if (!g)
        return kInvalidGroup;
    if (!find(id, kind))
        return kind == MemberKind::kGroup ? kInvalidGroup : kInvalidPlayer;
    if (kind == MemberKind::kGroup && (group == id || (!join && !g->members.count(id))))
        return kInvalidGroup;
    return membership(group, id, kind, join, _myLink) ? kSOk : kCantAddPlayer;
}

bool Play::membership(uint32_t group, uint32_t id, MemberKind kind, bool join, uint32_t origin) {
    Member *g = find(group, MemberKind::kGroup);
    Member *m = find(id, kind);
    if (!g || !m || g == m)
        return false;
    if (join && !m->in.count(group)) {
        if (!mayAdd(_memberships.all(), kMostMemberships, origin, [&] { return _memberships.of(origin); }))
            return false;
        g->members.insert(id);
        m->in[group] = origin;
        _memberships.add(origin, 1);
    } else if (!join && m->in.count(group)) {
        _memberships.remove(m->in[group], 1);
        m->in.erase(group);
        g->members.erase(id);
    }
    share(membershipEvent(group, *m, join), origin);
    if (origin != _myLink && _synced) {
        Message msg;
        msg.type = m->group ? (join ? kSysAddGroupToGroup : kSysDeleteGroupFromGroup)
                            : (join ? kSysAddToGroup : kSysDeleteFromGroup);
        msg.group = group;
        msg.member.id = id;
        post(msg, origin);
    }
    return true;
}

void Play::changed(uint8_t event, uint32_t id, uint32_t origin) {
    const auto it = _members.find(id);
    if (it == _members.end())
        return;
    const Member &m = it->second;
    Writer w;
    w.u8(event);
    w.u32(id);
    if (event == kEventName) {
        w.text(m.shortName);
        w.text(m.longName);
    } else {
        w.bytes(m.data);
    }
    share(w, origin);
    if (origin != _myLink && _synced && !(_session.flags & kSessionNoDataMessages)) {
        Message msg;
        msg.type = event == kEventName ? kSysSetName : kSysSetData;
        msg.member = m;
        post(msg, origin);
    }
}

uint32_t Play::nameBytes(const MemberInfo &m, bool wide) {
    return 16 + textBytes(m.shortName, wide) + textBytes(m.longName, wide);
}

void Play::writeNameAt(Cpu &c, uint32_t a, const MemberInfo &m, bool wide) {
    // DPNAME: size, flags, short name, long name; the names follow it.
    const uint32_t shortAt = a + 16;
    const uint32_t longAt = shortAt + textBytes(m.shortName, wide);
    c.write32(a, 16);
    c.write32(a + 4, 0);
    c.write32(a + 8, shortAt);
    c.write32(a + 12, longAt);
    writeText(c, shortAt, m.shortName, wide);
    writeText(c, longAt, m.longName, wide);
}

uint32_t Play::writeName(Cpu &c, const MemberInfo &m, bool wide) {
    const uint32_t a = alloc(nameBytes(m, wide));
    writeNameAt(c, a, m, wide);
    return a;
}

uint32_t Play::enumPlayers(Cpu &c, bool wide) {
    // EnumPlayers(instance guid*, callback(id, type, DPNAME*, flags, context), context, flags)
    const uint32_t instance = c.arg(1);
    const uint32_t callback = c.arg(2);
    const uint32_t context = c.arg(3);
    const uint32_t flags = c.arg(4);
    std::vector<MemberInfo> list;
    if (flags & kPlayersSession) {
        if (!c.valid(instance, 16))
            return kEInvalidArg;
        const auto f = _found.find(readGuid(c, instance));
        if (f == _found.end())
            return kNoSessions;
        list = f->second.players;
    } else {
        if (!open())
            return closed();
        for (const auto &[id, m] : _members)
            list.push_back(m);
    }
    for (const MemberInfo &m : list) {
        const bool isLocal = !(flags & kPlayersSession) && local(m);
        if (m.group && !(flags & kPlayersGroup))
            continue;
        if (((flags & kPlayersLocal) && !isLocal) || ((flags & kPlayersRemote) && isLocal))
            continue;
        const uint32_t name = writeName(c, m, wide);
        uint32_t keepGoing = 0;
        const Error e =
            c.call(callback,
                   {m.id, m.group ? kTypeGroup : kTypePlayer, name, isLocal ? kPlayersLocal : kPlayersRemote, context},
                   keepGoing);
        free(name);
        if (e)
            return kEFail;
        if (!keepGoing)
            break;
    }
    return kSOk;
}

uint32_t Play::enumGroupPlayers(Cpu &c, bool wide) {
    // EnumGroupPlayers(group, instance guid*, callback, context, flags)
    const uint32_t group = c.arg(1);
    const uint32_t callback = c.arg(3);
    const uint32_t context = c.arg(4);
    if (!open())
        return closed();
    const auto g = _members.find(group);
    if (g == _members.end() || !g->second.group)
        return kInvalidGroup;
    const std::set<uint32_t> ids = g->second.members;
    for (uint32_t id : ids) {
        const auto p = _members.find(id);
        if (p == _members.end() || p->second.group)
            continue;
        const uint32_t name = writeName(c, p->second, wide);
        uint32_t keepGoing = 0;
        const Error e = c.call(
            callback, {id, kTypePlayer, name, local(p->second) ? kPlayersLocal : kPlayersRemote, context}, keepGoing);
        free(name);
        if (e)
            return kEFail;
        if (!keepGoing)
            break;
    }
    return kSOk;
}

uint32_t Play::enumerate(Cpu &c, bool wide, uint32_t callback, uint32_t context,
                         const std::vector<std::pair<MemberInfo, uint32_t>> &list) {
    // EnumPlayersCallback2(id, type, DPNAME*, flags, context), until it answers FALSE.
    for (const auto &[m, flags] : list) {
        const uint32_t name = writeName(c, m, wide);
        uint32_t keepGoing = 0;
        const Error e = c.call(callback, {m.id, m.group ? kTypeGroup : kTypePlayer, name, flags, context}, keepGoing);
        free(name);
        if (e)
            return kEFail;
        if (!keepGoing)
            break;
    }
    return kSOk;
}

uint32_t Play::enumGroups(Cpu &c, bool wide) {
    // EnumGroups(instance guid*, callback, context, flags): the groups not
    // made in another.
    const uint32_t instance = c.arg(1);
    const uint32_t flags = c.arg(4);
    if (flags & kPlayersSession) {
        // A listed session tells its players, not its groups.
        if (!c.valid(instance, 16))
            return kEInvalidArg;
        return _found.count(readGuid(c, instance)) ? kSOk : kNoSessions;
    }
    if (!open())
        return closed();
    std::vector<std::pair<MemberInfo, uint32_t>> list;
    for (const auto &[id, m] : _members) {
        const bool isLocal = local(m);
        if (!m.group || m.parent || ((flags & kPlayersLocal) && !isLocal) || ((flags & kPlayersRemote) && isLocal))
            continue;
        list.emplace_back(m, isLocal ? kPlayersLocal : kPlayersRemote);
    }
    return enumerate(c, wide, c.arg(2), c.arg(3), list);
}

uint32_t Play::enumGroupsInGroup(Cpu &c, bool wide) {
    // EnumGroupsInGroup(group, instance guid*, callback, context, flags):
    // those made in it, then those added to it, as shortcuts.
    const uint32_t group = c.arg(1);
    const uint32_t flags = c.arg(5);
    if (!open())
        return closed();
    const Member *g = find(group, MemberKind::kGroup);
    if (!g)
        return kInvalidGroup;
    std::vector<std::pair<MemberInfo, uint32_t>> list;
    auto add = [&](const Member &m, uint32_t extra) {
        const bool isLocal = local(m);
        if (((flags & kPlayersLocal) && !isLocal) || ((flags & kPlayersRemote) && isLocal))
            return;
        list.emplace_back(m, (isLocal ? kPlayersLocal : kPlayersRemote) | extra);
    };
    for (const auto &[id, m] : _members)
        if (m.group && m.parent == group)
            add(m, 0);
    for (uint32_t id : g->members)
        if (const Member *m = find(id, MemberKind::kGroup))
            add(*m, kGroupsShortcut);
    return enumerate(c, wide, c.arg(3), c.arg(4), list);
}

uint32_t Play::sessionDescBytes(const SessionInfo &d, bool wide) const {
    return kSessionDescSize + textBytes(d.name, wide);
}

void Play::writeSessionDesc(Cpu &c, uint32_t a, const SessionInfo &d, bool wide) {
    for (uint32_t i = 0; i < kSessionDescSize; i += 4)
        c.write32(a + i, 0);
    c.write32(a, kSessionDescSize);
    c.write32(a + 4, d.flags | (d.password.empty() ? 0 : kSessionPasswordRequired));
    writeGuid(c, a + 8, d.instance);
    writeGuid(c, a + 0x18, d.application);
    c.write32(a + 0x28, d.maxPlayers);
    c.write32(a + 0x2c, d.currentPlayers);
    c.write32(a + 0x30, a + kSessionDescSize);
    writeText(c, a + kSessionDescSize, d.name, wide);
    for (uint32_t i = 0; i < 4; ++i)
        c.write32(a + 0x40 + 4 * i, d.user[i]);
}

SessionInfo Play::readSessionDesc(Cpu &c, uint32_t a, bool wide) {
    SessionInfo d;
    d.flags = c.read32(a + 4) & ~kSessionPasswordRequired;
    d.instance = readGuid(c, a + 8);
    d.application = readGuid(c, a + 0x18);
    d.maxPlayers = c.read32(a + 0x28);
    d.currentPlayers = c.read32(a + 0x2c);
    d.name = readText(c, c.read32(a + 0x30), wide);
    d.password = readText(c, c.read32(a + 0x34), wide);
    for (uint32_t i = 0; i < 4; ++i)
        d.user[i] = c.read32(a + 0x40 + 4 * i);
    return d;
}

uint32_t Play::getSessionDesc(Cpu &c, bool wide) {
    const uint32_t buffer = c.arg(1);
    const uint32_t sizeAt = c.arg(2);
    if (!open())
        return closed();
    if (!c.valid(sizeAt, 4))
        return kEInvalidArg;
    SessionInfo d = _session;
    d.password.clear();
    d.currentPlayers = _players;
    d.flags |= _session.password.empty() ? 0 : kSessionPasswordRequired;
    const uint32_t need = sessionDescBytes(d, wide);
    if (!buffer || c.read32(sizeAt) < need || !c.valid(buffer, need)) {
        c.write32(sizeAt, need);
        return kBufferTooSmall;
    }
    writeSessionDesc(c, buffer, d, wide);
    c.write32(sizeAt, need);
    return kSOk;
}

uint32_t Play::setSessionDesc(Cpu &c, bool wide) {
    const uint32_t desc = c.arg(1);
    if (!openForChange())
        return closed();
    if (_role != Role::kHost)
        return kAccessDenied;
    if (!c.valid(desc, kSessionDescSize))
        return kEInvalidArg;
    const SessionInfo d = readSessionDesc(c, desc, wide);
    _session.flags = d.flags;
    _session.maxPlayers = d.maxPlayers;
    _session.name = d.name;
    _session.password = d.password;
    _session.user = d.user;
    sendEventToAll(sessionEvent(_session), _myLink);
    return kSOk;
}

void Play::writeCaps(Cpu &c, uint32_t a, uint32_t flags) const {
    // DPCAPS: size, flags, largest message, queue, players, speed (100 baud),
    // latency (ms), local players, header bytes, timeout (ms): a local
    // network's, as the protocol has them.
    const uint32_t values[] = {0x28, flags, kMaxMessage, 0, 0, 100000, 50, 0, 26, uint32_t(kLostMs)};
    for (uint32_t i = 0; i < 10; ++i)
        c.write32(a + 4 * i, values[i]);
}

uint32_t Play::getCaps(Cpu &c) {
    const uint32_t caps = c.arg(1);
    if (!c.valid(caps, 0x28) || c.read32(caps) < 0x28)
        return kEInvalidArg;
    if (!open())
        return closed();
    writeCaps(c, caps, _role == Role::kHost ? kCapsIsHost : 0u);
    return kSOk;
}

uint32_t Play::getPlayerCaps(Cpu &c) {
    // GetPlayerCaps(player, caps, flags): the session's, and whether the
    // player is the host's and this end's.
    const uint32_t caps = c.arg(2);
    if (!c.valid(caps, 0x28) || c.read32(caps) < 0x28)
        return kEInvalidArg;
    if (!open())
        return closed();
    const Member *m = find(c.arg(1), MemberKind::kPlayer);
    if (!m)
        return kInvalidPlayer;
    writeCaps(c, caps, (m->link == _hostLink ? kCapsIsHost : 0u) | (local(*m) ? kCapsLocal : 0u));
    return kSOk;
}

uint32_t Play::getData(Cpu &c, bool group) {
    // GetPlayerData and GetGroupData(id, buffer, size*, flags).
    const uint32_t buffer = c.arg(2);
    const uint32_t sizeAt = c.arg(3);
    if (!c.valid(sizeAt, 4))
        return kEInvalidArg;
    if (!open())
        return closed();
    const Member *m = find(c.arg(1), group ? MemberKind::kGroup : MemberKind::kPlayer);
    if (!m)
        return group ? kInvalidGroup : kInvalidPlayer;
    const std::vector<uint8_t> &data = (c.arg(4) & kDataLocal) ? m->localData : m->data;
    const uint32_t need = uint32_t(data.size());
    if (need && (!buffer || c.read32(sizeAt) < need || !c.valid(buffer, need))) {
        c.write32(sizeAt, need);
        return kBufferTooSmall;
    }
    for (uint32_t i = 0; i < need; ++i)
        c.write8(buffer + i, data[i]);
    c.write32(sizeAt, need);
    return kSOk;
}

uint32_t Play::setData(Cpu &c, bool group) {
    // SetPlayerData and SetGroupData(id, data, size, flags). This end's
    // own data may be kept for anyone's; the data everyone sees only its
    // owner may set.
    const uint32_t data = c.arg(2);
    const uint32_t size = c.arg(3);
    const uint32_t flags = c.arg(4);
    if (size && !c.valid(data, size))
        return kEInvalidArg;
    if (!openForChange())
        return closed();
    Member *m = find(c.arg(1), group ? MemberKind::kGroup : MemberKind::kPlayer);
    if (!m)
        return group ? kInvalidGroup : kInvalidPlayer;
    if (!(flags & kDataLocal) && !local(*m))
        return kAccessDenied;
    std::vector<uint8_t> bytes(size);
    for (uint32_t i = 0; i < size; ++i)
        bytes[i] = c.read8(data + i);
    if (flags & kDataLocal) {
        m->localData = bytes;
        return kSOk;
    }
    if (size > kMaxMessage)
        return kSendTooBig;
    m->data = bytes;
    changed(kEventMemberData, m->id, _myLink);
    return kSOk;
}

uint32_t Play::getName(Cpu &c, bool wide, bool group) {
    // GetPlayerName and GetGroupName(id, buffer, size*): a DPNAME, the
    // names after it.
    const uint32_t buffer = c.arg(2);
    const uint32_t sizeAt = c.arg(3);
    if (!c.valid(sizeAt, 4))
        return kEInvalidArg;
    if (!open())
        return closed();
    const Member *m = find(c.arg(1), group ? MemberKind::kGroup : MemberKind::kPlayer);
    if (!m)
        return group ? kInvalidGroup : kInvalidPlayer;
    const uint32_t need = nameBytes(*m, wide);
    if (!buffer || c.read32(sizeAt) < need || !c.valid(buffer, need)) {
        c.write32(sizeAt, need);
        return kBufferTooSmall;
    }
    writeNameAt(c, buffer, *m, wide);
    c.write32(sizeAt, need);
    return kSOk;
}

uint32_t Play::setName(Cpu &c, bool wide, bool group) {
    // SetPlayerName and SetGroupName(id, DPNAME*, flags): the owner's to change.
    const uint32_t name = c.arg(2);
    if (name && !c.valid(name, 16))
        return kEInvalidArg;
    if (!openForChange())
        return closed();
    Member *m = find(c.arg(1), group ? MemberKind::kGroup : MemberKind::kPlayer);
    if (!m)
        return group ? kInvalidGroup : kInvalidPlayer;
    if (!local(*m))
        return kAccessDenied;
    m->shortName = name ? readText(c, c.read32(name + 8), wide) : "";
    m->longName = name ? readText(c, c.read32(name + 12), wide) : "";
    changed(kEventName, m->id, _myLink);
    return kSOk;
}

const net::Address *Play::addressOf(uint32_t link) const {
    if (_role == Role::kHost) {
        const auto l = _links.find(link);
        return l == _links.end() ? nullptr : &l->second.address;
    }
    if (link == _hostLink) {
        const auto l = _links.find(1);
        return l == _links.end() ? nullptr : &l->second.address;
    }
    const auto p = _peers.find(link);
    return p == _peers.end() ? nullptr : &p->second;
}

uint32_t Play::getPlayerAddress(Cpu &c, bool wide) {
    // GetPlayerAddress(player, buffer, size*): a DirectPlay address of the
    // TCP/IP service provider and the IP the player's end is reached at
    // from here. This end's own isn't known to it (the network gives no
    // socket's own address), nor is that of an end it has no word of.
    const uint32_t buffer = c.arg(2);
    const uint32_t sizeAt = c.arg(3);
    if (!c.valid(sizeAt, 4))
        return kEInvalidArg;
    if (!open())
        return closed();
    const Member *m = find(c.arg(1), MemberKind::kPlayer);
    if (!m)
        return kInvalidPlayer;
    const net::Address *at = local(*m) ? nullptr : addressOf(m->link);
    if (!at)
        return kUnavailable;
    const std::string ip = ipText(at->ip);
    const uint32_t ipBytes = textBytes(ip, wide);
    const uint32_t need = kConnectionBytes + 20 + ipBytes;
    if (!buffer || c.read32(sizeAt) < need || !c.valid(buffer, need)) {
        c.write32(sizeAt, need);
        return kBufferTooSmall;
    }
    writeConnection(c, buffer, need);
    ComHost::writeGuid(c, buffer + kConnectionBytes, wide ? kAddressInetW : kAddressInet);
    c.write32(buffer + kConnectionBytes + 16, ipBytes);
    writeText(c, buffer + kConnectionBytes + 20, ip, wide);
    c.write32(sizeAt, need);
    return kSOk;
}

uint32_t Play::getFlags(Cpu &c, bool group) {
    // GetPlayerFlags and GetGroupFlags(id, flags*): as made, and whether it's this end's.
    const uint32_t out = c.arg(2);
    if (!c.valid(out, 4))
        return kEInvalidArg;
    if (!open())
        return closed();
    const Member *m = find(c.arg(1), group ? MemberKind::kGroup : MemberKind::kPlayer);
    if (!m)
        return group ? kInvalidGroup : kInvalidPlayer;
    c.write32(out, m->flags | (local(*m) ? kPlayersLocal : 0u));
    return kSOk;
}

uint32_t Play::getGroupParent(Cpu &c) {
    const uint32_t out = c.arg(2);
    if (!c.valid(out, 4))
        return kEInvalidArg;
    if (!open())
        return closed();
    const Member *m = find(c.arg(1), MemberKind::kGroup);
    if (!m)
        return kInvalidGroup;
    c.write32(out, m->parent);
    return kSOk;
}

uint32_t Play::getPlayerAccount(Cpu &c) {
    // GetPlayerAccount(player, flags, buffer, size*): a secure session's
    // only, and the sessions here never are.
    if (!open())
        return closed();
    if (!find(c.arg(1), MemberKind::kPlayer))
        return kInvalidPlayer;
    return kUnsupported;
}

uint32_t Play::onlyGroup(uint32_t group) {
    // Get/SetGroupConnectionSettings and StartSession: for a lobby's
    // staging areas, which a session without a lobby hasn't.
    if (!open())
        return closed();
    if (!find(group, MemberKind::kGroup))
        return kInvalidGroup;
    return kUnsupported;
}

uint32_t Play::send(Cpu &c) {
    // Send(from, to, flags, data, size)
    const uint32_t from = c.arg(1);
    const uint32_t to = c.arg(2);
    const uint32_t flags = c.arg(3);
    const uint32_t data = c.arg(4);
    const uint32_t size = c.arg(5);
    const bool guaranteed = (flags & kSendGuaranteed) != 0;
    update();
    if (guaranteed ? !openForChange() : !open())
        return closed();
    const auto f = _members.find(from);
    if (f == _members.end() || f->second.group || !local(f->second))
        return kInvalidPlayer;
    if (to && !_members.count(to))
        return kInvalidPlayer;
    if (size > kMaxMessage) {
        log("a message of " + std::to_string(size) + " bytes is too long to send");
        return kSendTooBig;
    }
    if (size && !c.valid(data, size))
        return kEInvalidArg;
    std::vector<uint8_t> bytes(size);
    for (uint32_t i = 0; i < size; ++i)
        bytes[i] = c.read8(data + i);
    route(_myLink, from, to, bytes, guaranteed, false);
    return kSOk;
}

uint32_t Play::sendEx(Cpu &c) {
    // SendEx(from, to, flags, data, size, priority, timeout, context, id*):
    // all goes in the order it's sent, so a priority is nothing here. One
    // not waited for would be told of when it's sent, which isn't done.
    if (c.arg(3) & kSendAsync)
        return kUnsupported;
    return send(c);
}

uint32_t Play::sendChat(Cpu &c, bool wide) {
    // SendChatMessage(from, to, flags, DPCHAT*): a DPCHAT is its size,
    // flags and the text. Chat always goes guaranteed.
    const uint32_t from = c.arg(1);
    const uint32_t to = c.arg(2);
    const uint32_t chat = c.arg(4);
    if (!c.valid(chat, 12) || c.read32(chat) < 12)
        return kEInvalidArg;
    update();
    if (!openForChange())
        return closed();
    const Member *f = find(from, MemberKind::kPlayer);
    if (!f || !local(*f))
        return kInvalidPlayer;
    if (to && !_members.count(to))
        return kInvalidPlayer;
    const std::string text = readText(c, c.read32(chat + 8), wide);
    if (text.size() > kMaxMessage)
        return kSendTooBig;
    route(_myLink, from, to, std::vector<uint8_t>(text.begin(), text.end()), true, true);
    return kSOk;
}

void Play::route(uint32_t origin, uint32_t from, uint32_t to, const std::vector<uint8_t> &data, bool guaranteed,
                 bool chat) {
    // Who it's for: everyone but the sender, a player, or a group's players.
    std::vector<uint32_t> here;
    std::vector<uint32_t> links;
    const auto add = [&](const Member &m) {
        // One who joined reaches the others through the host. Ids go up by
        // link, so those of one come together.
        const uint32_t link = _role == Role::kHost ? m.link : 1;
        if (local(m))
            here.push_back(m.id);
        else if (link != origin && (links.empty() || links.back() != link))
            links.push_back(link);
    };
    const auto t = _members.find(to);
    const bool toGroup = t != _members.end() && t->second.group;
    if (to == 0) {
        for (const auto &[id, m] : _members)
            if (!m.group && id != from)
                add(m);
    } else if (toGroup) {
        for (uint32_t id : t->second.members)
            if (const Member *m = find(id, MemberKind::kPlayer); m && id != from)
                add(*m);
    } else if (t != _members.end()) {
        add(t->second);
    }
    Message msg;
    msg.loose = !guaranteed;
    if (chat) {
        // DPSYS_CHAT, from the system: who sent it, and to whom.
        msg.type = kSysChat;
        msg.member.id = from;
        msg.chatTo = toGroup ? 0 : to;
        msg.group = toGroup ? to : 0;
        msg.text = std::string(data.begin(), data.end());
    } else {
        msg.from = from;
        msg.data = data;
    }
    for (uint32_t id : here) {
        msg.to = id;
        post(msg, origin);
    }
    if (links.empty())
        return;
    Writer w;
    if (guaranteed) {
        w.u8(chat ? kEventChat : kEventData);
    } else {
        w = Writer(kData);
    }
    w.u32(from);
    w.u32(to);
    w.bytes(data);
    if (guaranteed) {
        sendReliable(links, w, origin);
        return;
    }
    for (uint32_t link : links) {
        const auto l = _links.find(link);
        if (l == _links.end() || !l->second.answered)
            continue;
        sendTo(l->second.address, w);
        l->second.sentMs = nowMs();
    }
}

uint32_t Play::systemBytes(const Message &m, bool wide) const {
    const MemberInfo &p = m.member;
    switch (m.type) {
    case kSysCreate:
        return 48 + uint32_t(p.data.size()) + textBytes(p.shortName, wide) + textBytes(p.longName, wide);
    case kSysDestroy:
        return 52 + uint32_t(p.localData.size() + p.data.size()) + textBytes(p.shortName, wide) +
               textBytes(p.longName, wide);
    case kSysAddToGroup:
    case kSysDeleteFromGroup:
    case kSysAddGroupToGroup:
    case kSysDeleteGroupFromGroup:
        return 12;
    case kSysSetData:
        return 20 + uint32_t(p.data.size());
    case kSysSetName:
        return 12 + nameBytes(p, wide);
    case kSysSetSessionDesc:
        return 4 + sessionDescBytes(m.session, wide);
    case kSysChat:
        return 36 + textBytes(m.text, wide);
    default:
        return 4;
    }
}

void Play::writeSystem(Cpu &c, uint32_t a, const Message &m, bool wide) {
    const uint32_t size = systemBytes(m, wide);
    const MemberInfo &p = m.member;
    for (uint32_t i = 0; i + 4 <= size; i += 4)
        c.write32(a + i, 0);
    c.write32(a, m.type);
    switch (m.type) {
    case kSysAddToGroup:
    case kSysDeleteFromGroup:
    case kSysAddGroupToGroup:
    case kSysDeleteGroupFromGroup:
        // The group, then the player or group added to it or taken from it.
        c.write32(a + 4, m.group);
        c.write32(a + 8, p.id);
        return;
    case kSysSetData:
        // DPMSG_SETPLAYERORGROUPDATA: type, player type, id, data, size.
        c.write32(a + 4, p.group ? kTypeGroup : kTypePlayer);
        c.write32(a + 8, p.id);
        c.write32(a + 12, p.data.empty() ? 0 : a + 20);
        c.write32(a + 16, uint32_t(p.data.size()));
        for (size_t i = 0; i < p.data.size(); ++i)
            c.write8(a + 20 + uint32_t(i), p.data[i]);
        return;
    case kSysSetName:
        // DPMSG_SETPLAYERORGROUPNAME: type, player type, id, DPNAME.
        c.write32(a + 4, p.group ? kTypeGroup : kTypePlayer);
        c.write32(a + 8, p.id);
        writeNameAt(c, a + 12, p, wide);
        return;
    case kSysSetSessionDesc:
        // DPMSG_SETSESSIONDESC: type, DPSESSIONDESC2.
        writeSessionDesc(c, a + 4, m.session, wide);
        return;
    case kSysChat:
        // DPMSG_CHAT: type, flags, from, to player (0 if to a group or
        // everyone), to group, DPCHAT*; then the DPCHAT (size, flags,
        // text) and the text.
        c.write32(a + 8, p.id);
        c.write32(a + 12, m.chatTo);
        c.write32(a + 16, m.group);
        c.write32(a + 20, a + 24);
        c.write32(a + 24, 12);
        c.write32(a + 32, a + 36);
        writeText(c, a + 36, m.text, wide);
        return;
    case kSysCreate:
    case kSysDestroy:
        break;
    default:
        return;
    }
    // DPMSG_CREATEPLAYERORGROUP: type, player type, id, players, data,
    // size, DPNAME, parent, flags; DPMSG_DESTROYPLAYERORGROUP: type,
    // player type, id, local data and size, remote data and size, DPNAME,
    // parent, flags. What they point to follows them.
    const bool create = m.type == kSysCreate;
    const uint32_t fixed = create ? 48 : 52;
    const uint32_t localAt = a + fixed;
    const uint32_t dataAt = localAt + (create ? 0 : uint32_t(p.localData.size()));
    const uint32_t shortAt = dataAt + uint32_t(p.data.size());
    const uint32_t longAt = shortAt + textBytes(p.shortName, wide);
    c.write32(a + 4, p.group ? kTypeGroup : kTypePlayer);
    c.write32(a + 8, p.id);
    const uint32_t name = create ? a + 0x18 : a + 0x1c;
    if (create) {
        c.write32(a + 0xc, m.currentPlayers);
        c.write32(a + 0x10, p.data.empty() ? 0 : dataAt);
        c.write32(a + 0x14, uint32_t(p.data.size()));
    } else {
        c.write32(a + 0xc, p.localData.empty() ? 0 : localAt);
        c.write32(a + 0x10, uint32_t(p.localData.size()));
        c.write32(a + 0x14, p.data.empty() ? 0 : dataAt);
        c.write32(a + 0x18, uint32_t(p.data.size()));
        for (size_t i = 0; i < p.localData.size(); ++i)
            c.write8(localAt + uint32_t(i), p.localData[i]);
    }
    c.write32(name + 16, p.parent);
    c.write32(name + 20, p.flags);
    c.write32(name, 16);
    c.write32(name + 8, shortAt);
    c.write32(name + 12, longAt);
    for (size_t i = 0; i < p.data.size(); ++i)
        c.write8(dataAt + uint32_t(i), p.data[i]);
    writeText(c, shortAt, p.shortName, wide);
    writeText(c, longAt, p.longName, wide);
}

uint32_t Play::receive(Cpu &c, bool wide) {
    // Receive(from*, to*, flags, data, size*)
    const uint32_t fromAt = c.arg(1);
    const uint32_t toAt = c.arg(2);
    const uint32_t flags = c.arg(3);
    const uint32_t buffer = c.arg(4);
    const uint32_t sizeAt = c.arg(5);
    if (!c.valid(fromAt, 4) || !c.valid(toAt, 4) || !c.valid(sizeAt, 4))
        return kEInvalidArg;
    update();
    const uint32_t wantFrom = c.read32(fromAt);
    const uint32_t wantTo = c.read32(toAt);
    for (auto it = _queue.begin(); it != _queue.end(); ++it) {
        if ((flags & kReceiveToPlayer) && it->to != wantTo)
            continue;
        if ((flags & kReceiveFromPlayer) && it->from != wantFrom)
            continue;
        const bool system = it->type != 0;
        const uint32_t need = system ? systemBytes(*it, wide) : uint32_t(it->data.size());
        if (!buffer || c.read32(sizeAt) < need || !c.valid(buffer, need)) {
            c.write32(sizeAt, need);
            return kBufferTooSmall;
        }
        c.write32(fromAt, it->from);
        c.write32(toAt, it->to);
        if (system) {
            writeSystem(c, buffer, *it, wide);
        } else {
            for (size_t i = 0; i < it->data.size(); ++i)
                c.write8(buffer + uint32_t(i), it->data[i]);
        }
        c.write32(sizeAt, need);
        if (!(flags & kReceivePeek)) {
            (it->loose ? _loose : _kept).remove(it->link, it->held());
            _queue.erase(it);
            _refusingMs = 0;
        }
        return kSOk;
    }
    return kNoMessages;
}

uint32_t Play::getMessageCount(Cpu &c) {
    const uint32_t player = c.arg(1);
    const uint32_t out = c.arg(2);
    if (!c.valid(out, 4))
        return kEInvalidArg;
    update();
    uint32_t n = 0;
    for (const Message &m : _queue)
        n += (m.to == player || m.type != 0) ? 1 : 0;
    c.write32(out, n);
    return kSOk;
}

// The network side.

void Play::sendReliable(const std::vector<uint32_t> &links, const Writer &event, uint32_t origin) {
    const size_t cost = costOf(event.b) + links.size() * kLinkCost;
    _unacked.add(origin, cost);
    const std::shared_ptr<const std::vector<uint8_t>> shared(new std::vector<uint8_t>(event.b),
                                                             [this, origin, cost](const std::vector<uint8_t> *b) {
                                                                 delete b;
                                                                 _unacked.remove(origin, cost);
                                                             });
    for (uint32_t id : links) {
        if (const auto l = _links.find(id); l != _links.end()) {
            std::deque<Outgoing> &unacked = l->second.unacked;
            if (unacked.empty())
                l->second.tookMs = nowMs();
            unacked.push_back({shared, origin, nowMs()});
            l->second.waiting.add(origin, costOf(event.b));
            sendNext(l->second);
        }
    }
}

void Play::sendEventToAll(const Writer &event, uint32_t origin) {
    std::vector<uint32_t> links;
    for (const auto &[id, link] : _links)
        if (id != origin && link.told != Link::Told::kNothing)
            links.push_back(id);
    sendReliable(links, event, origin);
}

void Play::transmit(Link &l, size_t index) {
    Outgoing &o = l.unacked[index];
    Writer w(kReliable);
    w.u32(l.acked + 1 + uint32_t(index));
    w.b.insert(w.b.end(), o.event->begin(), o.event->end());
    sendBytes(l.address, w.b, l.viaListen);
    o.sentMs = l.sentMs = nowMs();
}

void Play::sendNext(Link &l) {
    // One at a time till it answers, as its address may be another's; and
    // one always, however little time there is.
    while (l.sent < l.unacked.size() && (l.sent == 0 || (l.answered && l.sentBytes < kWindowBytes && inTime()))) {
        transmit(l, l.sent);
        l.unacked[l.sent].firstSentMs = l.sentMs;
        l.sentBytes += costOf(*l.unacked[l.sent].event);
        ++l.sent;
    }
}

void Play::resend(Link &l) {
    if (!l.sent)
        return;
    const uint64_t now = nowMs();
    const uint64_t after = l.resendMs;
    if (now - l.unacked.front().sentMs >= after) {
        // One that has gone quiet is sent less and less.
        if (++l.tries > kTries) {
            l.mayResend = 0;
            l.resendMs = std::min(2 * after, l.answered ? kMostResendMs : kJoinResendMs);
        }
        l.mayResend = std::max(l.mayResend, kResentUnasked);
    }
    // The first always, however little time there is, as the others wait for it.
    for (size_t i = 0; i < l.sent && l.mayResend && (i == 0 || inTime()); ++i) {
        if (now - l.unacked[i].sentMs >= after) {
            transmit(l, i);
            --l.mayResend;
        }
    }
}

void Play::acknowledged(Link &l, uint32_t upTo) {
    // What it wasn't sent it can't have.
    const uint32_t more = upTo - l.acked;
    if (!more || more > l.sent)
        return;
    l.answered = true;
    l.tries = 0;
    l.tookMs = nowMs();
    l.resendMs = kResendMs;
    l.mayResend = std::min(l.mayResend + kResentForEach * more, kMostResent);
    while (l.acked != upTo) {
        const Outgoing &o = l.unacked.front();
        l.sentBytes -= costOf(*o.event);
        l.waiting.remove(o.origin, costOf(*o.event));
        l.unacked.pop_front();
        --l.sent;
        ++l.acked;
    }
    sendNext(l);
}

bool Play::gone(const Link &l) const {
    const uint64_t now = nowMs();
    // The ends of a session whose host has gone may notice as much as kLostMs apart.
    const uint64_t most = l.answered ? kLostMs : 2 * kLostMs;
    if (now - l.heardMs > most)
        return true;
    if (l.unacked.empty())
        return false;
    // One that sends but doesn't acknowledge is as good as gone too, and so
    // is one so slow that it holds others up. A host has twice as long: it
    // may be waiting for another to be lost.
    const uint64_t times = _role == Role::kHost ? 1 : 2;
    return now - l.tookMs > std::max(most, times * kLostMs) ||
           (_heldUp && now - l.unacked.front().queuedMs > times * kMostHeldMs);
}

void Play::tell(uint32_t id, Link &l) {
    const size_t cost = kMostEvent + kEventCost + kLinkCost;
    if (l.told == Link::Told::kNothing && canPassOn(id, cost)) {
        l.told = Link::Told::kPeers;
        sendEventToAll(peerEvent(id, l.address), id);
        sendReliable({id}, sessionEvent(_session), id); // as it is by now
    }
    // So much at a time that one who doesn't take it costs little. What the
    // others change isn't counted, as that may never let up. One always
    // goes, however little time there is.
    while (l.told != Link::Told::kAll && l.waiting.of(id) < kWindowBytes && canPassOn(id, cost)) {
        sendReliable({id}, nextToTell(l), id);
        if (!inTime())
            break;
    }
}

Writer Play::nextToTell(Link &l) const {
    // What changes meanwhile it's told as it happens: hearing of a player
    // twice, or of a change to one it hasn't been told of, does nothing.
    if (l.told == Link::Told::kPeers) {
        for (auto p = _links.upper_bound(l.toldTo); p != _links.end(); ++p) {
            l.toldTo = p->first;
            if (p->second.told != Link::Told::kNothing)
                return peerEvent(p->first, p->second.address);
        }
        l.told = Link::Told::kMembers;
        l.toldTo = 0;
    }
    if (l.told == Link::Told::kMembers) {
        if (const auto m = _members.upper_bound(l.toldTo); m != _members.end()) {
            l.toldTo = m->first;
            return playerEvent(m->second);
        }
        l.told = Link::Told::kMemberships;
        l.toldTo = 0;
    }
    for (auto g = _members.lower_bound(l.toldTo); g != _members.end(); ++g) {
        if (g->first != l.toldTo) {
            l.toldTo = g->first;
            l.toldToIn = 0;
        }
        if (const auto in = g->second.members.upper_bound(l.toldToIn); in != g->second.members.end()) {
            l.toldToIn = *in;
            return membershipEvent(g->first, _members.at(*in), true);
        }
    }
    l.told = Link::Told::kAll;
    Writer synced;
    synced.u8(kEventSynced);
    return synced;
}

void Play::probe(uint32_t link, uint32_t number) {
    sendReliable({link}, peerEvent(number, _links[link].address), number);
}

void Play::probe(const net::Address &to, Joining &j) {
    // The first event of the link it will have.
    const Writer event = peerEvent(j.link, to);
    Writer w(kReliable);
    w.u32(1);
    w.b.insert(w.b.end(), event.b.begin(), event.b.end());
    answer(to, w);
    j.sentMs = nowMs();
}

void Play::askAgain() {
    // There may be thousands, and each call the program makes does an update.
    const uint64_t now = nowMs();
    if (now - _askedMs < kAskEveryMs)
        return;
    _askedMs = now;
    std::erase_if(_joining, [&](const auto &j) { return now - j.second.welcomedMs > kJoinTimeoutMs; });
    // The more there are the less often each is asked again, as they may all be made up.
    const uint64_t after = std::max<uint64_t>(kJoinResendMs, kJoinResendMs * _joining.size() / kMostLinks);
    for (auto &[address, j] : _joining) {
        if (now - j.sentMs < after)
            continue;
        if (!inTime())
            break;
        probe(address, j);
    }
}

uint32_t Play::linkOf(const net::Address &a) const {
    for (const auto &[id, link] : _links)
        if (link.address == a)
            return id;
    return 0;
}

void Play::receiveAll(net::UdpSocket *socket, bool listen) {
    net::Address from;
    std::vector<uint8_t> packet;
    // An answer goes back through the socket the datagram came to.
    while (inTime() && socket == (listen ? _listen.get() : _socket.get()) && socket->receive(from, packet)) {
        ++s->traffic.received;
        _viaListen = listen;
        handle(from, packet);
        _viaListen = false;
    }
}

void Play::update() {
    if (!_socket)
        return;
    _until = nowMs() + kUpdateMs;
    receiveAll(_socket.get(), false);
    if (_listen)
        receiveAll(_listen.get(), true);
    if (!_socket)
        return;
    std::vector<uint32_t> lost;
    std::vector<uint32_t> waited; // for room for its next event
    for (auto &[id, link] : _links) {
        const uint64_t now = nowMs();
        if (gone(link)) {
            lost.push_back(id);
            continue;
        }
        resend(link);
        link.stuck = link.sent &&
                     now - (link.stuck ? link.unacked.front().queuedMs : link.unacked.front().firstSentMs) > kStuckMs;
        tell(id, link);
        sendNext(link);
        if (now - link.sentMs >= kKeepAliveMs) {
            Writer w(kKeepAlive);
            sendBytes(link.address, w.b, link.viaListen);
            link.sentMs = now;
        }
        if (link.early.count(link.nextReceive))
            waited.push_back(id);
    }
    _heldUp = false;
    for (uint32_t id : waited)
        takeEvents(id);
    for (auto &[id, link] : _links) {
        if (!link.owed)
            continue;
        Writer done(kAck);
        done.u32(link.nextReceive - 1);
        sendBytes(link.address, done.b, link.viaListen);
        link.owed = false;
    }
    for (uint32_t id : lost) {
        linkLost(id);
        if (!inTime())
            break; // the others go at the next update
    }
    askAgain();
    if (_enumerating && nowMs() - _enumSentMs >= kEnumEveryMs)
        sendEnumRequests();
}

void Play::linkLost(uint32_t link) {
    const auto l = _links.find(link);
    if (l == _links.end())
        return;
    const bool known = l->second.told != Link::Told::kNothing;
    _links.erase(l);
    log(_role == Role::kHost ? "lost link " + std::to_string(link) : std::string("lost the host"));
    if (_role == Role::kHost) {
        std::vector<uint32_t> gone;
        for (const auto &[id, m] : _members)
            if (m.link == link)
                gone.push_back(id);
        for (uint32_t id : gone)
            removeMember(id, link);
        if (known) {
            Writer event;
            event.u8(kEventPeerGone);
            event.u32(link);
            sendEventToAll(event, link);
        }
        return;
    }
    const bool wasJoined = _role == Role::kJoined && _synced;
    if (wasJoined && (_session.flags & kSessionMigrateHost)) {
        migrate();
        return;
    }
    // The host has gone: the session with it.
    reset();
    if (wasJoined) {
        _lost = true;
        Message msg;
        msg.type = kSysSessionLost;
        post(msg, 0);
    }
}

void Play::migrate() {
    // Each who joined knows the others (kEventPeer), so all choose alike:
    // the one of the lowest link. It keeps its socket, which the others
    // know, and listens on DirectPlay's port too, for those still to join.
    const uint32_t old = _hostLink;
    uint32_t next = _myLink;
    for (const auto &[link, address] : _peers)
        next = std::min(next, link);
    std::vector<uint32_t> gone;
    for (const auto &[id, m] : _members)
        if (m.link == old)
            gone.push_back(id);
    for (uint32_t id : gone)
        removeMember(id, old);
    _links.clear();
    _hostLink = next;
    const uint64_t now = nowMs();
    if (next != _myLink) {
        log("the host has gone; link " + std::to_string(next) + " hosts");
        Link &host = _links[1];
        host.address = _peers[next];
        host.heardMs = host.sentMs = now;
        _peers.erase(next);
        probe(1, _myLink);
        return;
    }
    log("the host has gone; hosting");
    _role = Role::kHost;
    _lastLink = std::max(old, _myLink);
    for (const auto &[link, address] : _peers) {
        Link &l = _links[link];
        l.address = address;
        l.heardMs = l.sentMs = now;
        probe(link, link);
        _lastLink = std::max(_lastLink, link);
    }
    _peers.clear();
    _session.currentPlayers = _players;
    if (_socket->port() != kDirectPlayPort && s->owner.network.open)
        _listen = s->owner.network.open(kDirectPlayPort);
    Message msg;
    msg.type = kSysHost;
    post(msg, _myLink);
}

void Play::handle(const net::Address &from, const std::vector<uint8_t> &packet) {
    if (packet.size() < 6 || packet[0] != 'R' || packet[1] != 'v' || packet[2] != 'D' || packet[3] != 'P' ||
        packet[4] != kVersion)
        return;
    Reader r{packet, 6};
    const uint32_t link = linkOf(from);
    if (link)
        _links[link].heardMs = nowMs();
    switch (packet[5]) {
    case kEnumRequest:
        answerSearch(from, r);
        return;
    case kSessionFound:
        sessionFound(from, r);
        return;
    case kJoin:
        handleJoin(from, r);
        return;
    case kRefused: {
        const uint32_t nonce = r.u32();
        const uint32_t result = r.u32();
        if (r.ok && _role == Role::kJoining && nonce == _joinNonce && from == _joinHost)
            _refusal = result ? result : kEFail;
        return;
    }
    case kWelcome: {
        const uint32_t nonce = r.u32();
        const uint32_t myLink = r.u32();
        SessionInfo session;
        session.read(r);
        // The host's link, which a peer of the first version leaves out: 1.
        const uint32_t hostLink = r.at < packet.size() ? r.u32() : 1;
        if (!r.ok || _role != Role::kJoining || nonce != _joinNonce || from != _joinHost)
            return;
        // A link's number is part of its players' ids.
        if (!myLink || myLink > 0xffff || myLink == hostLink)
            return;
        _role = Role::kJoined;
        _myLink = myLink;
        _hostLink = hostLink;
        _session = session;
        Link &host = _links[1];
        host.address = from;
        host.answered = true;
        host.heardMs = host.sentMs = nowMs();
        return;
    }
    case kReliable: {
        if (!link)
            return;
        const uint32_t seq = r.u32();
        if (!r.ok)
            return;
        _links[link].owed = true;
        keepEvent(_links[link], seq, {packet.begin() + long(r.at), packet.end()});
        takeEvents(link);
        return;
    }
    case kAck: {
        const uint32_t upTo = r.u32();
        if (link && r.ok)
            acknowledged(_links[link], upTo);
        else if (r.ok && upTo == 1)
            letIn(from);
        return;
    }
    case kData: {
        const uint32_t dpFrom = r.u32();
        const uint32_t to = r.u32();
        const std::vector<uint8_t> data = r.bytes();
        if (!link || !r.ok)
            return;
        const auto sender = _members.find(dpFrom);
        if (_role == Role::kHost && (sender == _members.end() || sender->second.link != link))
            return;
        route(link, dpFrom, to, data, false, false);
        return;
    }
    case kBye:
        if (link)
            linkLost(link);
        return;
    default:
        return;
    }
}

void Play::keepEvent(Link &l, uint32_t seq, std::vector<uint8_t> event) {
    if (event.size() > kMostEvent)
        event.clear(); // no end's: passed over
    if (seq < l.nextReceive || l.early.count(seq))
        return;
    const size_t cost = costOf(event);
    // One there's no room for comes again, unacknowledged; but the next in turn is kept, or nothing would go on.
    if (seq != l.nextReceive && !makeEarlyRoom(l, cost))
        return;
    l.early[seq] = std::move(event);
    l.earlyBytes += cost;
}

bool Play::makeEarlyRoom(const Link &l, size_t cost) {
    while (true) {
        size_t all = cost;
        Link *most = nullptr;
        for (auto &[id, link] : _links) {
            all += link.earlyBytes;
            if (!most || link.earlyBytes > most->earlyBytes)
                most = &link;
        }
        if (all <= kMostEarlyBytes)
            return true;
        if (most == &l)
            return false;
        const auto last = std::prev(most->early.end());
        most->earlyBytes -= costOf(last->second);
        most->early.erase(last);
    }
}

void Play::takeEvents(uint32_t link) {
    while (inTime()) {
        const auto l = _links.find(link); // an event may end the link
        if (l == _links.end())
            break;
        const auto next = l->second.early.find(l->second.nextReceive);
        if (next == l->second.early.end() || !canTake(link, next->second))
            break;
        const std::vector<uint8_t> event = std::move(next->second);
        l->second.early.erase(next);
        l->second.earlyBytes -= costOf(event);
        ++l->second.nextReceive;
        l->second.owed = true;
        handleEvent(link, event);
    }
}

bool Play::canTake(uint32_t link, const std::vector<uint8_t> &event) {
    if (_role == Role::kHost && !canPassOn(link, costOf(event) + _links.size() * kLinkCost)) {
        _heldUp = true;
        return false;
    }
    return queueRoom(link) || stoppedReading();
}

bool Play::canPassOn(uint32_t link, size_t cost) const {
    // To others who may be slow to acknowledge what there is already. What
    // the rest send waits behind it, so one has no more waiting than goes
    // out at once. But a stuck link isn't waited for, or soon all would be
    // held up by that one.
    const auto its = [&] { return _unacked.of(link); };
    const auto holdsUp = [&](const auto &l) { return !l.second.stuck && l.second.waiting.of(link) >= kWindowBytes; };
    return its() < kMostUnackedBytes && (its() < kWindowBytes || std::none_of(_links.begin(), _links.end(), holdsUp)) &&
           roomFor(cost, _unacked.all() - _unacked.of(_myLink), kMostPassedBytes, kPassedShare, its);
}

void Play::answerSearch(const net::Address &from, Reader &r) {
    const Guid application = r.guid();
    if (_role != Role::kHost || !r.ok || (application != Guid{} && application != _session.application))
        return;
    Writer w(kSessionFound);
    _session.write(w);
    // The players' names, which is all a list of a session's players shows, as far as they go in.
    uint32_t players = 0;
    Writer names;
    if (nowMs() / 1000 != _answersAt || _answers < kMostAnswers) {
        for (const auto &[id, m] : _members) {
            if (m.group)
                continue;
            Writer name;
            m.write(name, false);
            if (w.b.size() + 4 + names.b.size() + name.b.size() > kMostAnswer)
                break;
            names.b.insert(names.b.end(), name.b.begin(), name.b.end());
            ++players;
        }
    }
    w.u32(players);
    w.b.insert(w.b.end(), names.b.begin(), names.b.end());
    if (answer(from, w))
        ++_answers;
}

bool Play::answer(const net::Address &to, const Writer &w) {
    if (const uint64_t second = nowMs() / 1000; second != _answersAt) {
        _answersAt = second;
        _answers = 0;
        _sentToIPs.clear();
    }
    if (_sentToIPs.size() >= kMostIPs)
        _sentToIPs.clear();
    uint32_t &bytes = _sentToIPs[to.ip];
    if (bytes + w.b.size() > kMostToIP)
        return false;
    bytes += uint32_t(w.b.size());
    sendTo(to, w);
    return true;
}

void Play::sessionFound(const net::Address &from, Reader &r) {
    const uint64_t now = nowMs();
    if (now - _enumSentMs > kFoundForMs)
        return; // nobody was asked
    Found f;
    f.session.read(r);
    const uint32_t players = r.u32();
    for (uint32_t i = 0; r.ok && i < players && i < 256; ++i) {
        MemberInfo m;
        m.read(r);
        f.players.push_back(m);
    }
    if (!r.ok)
        return;
    // An address has one session: the last it told of.
    std::erase_if(_found,
                  [&](const auto &other) { return other.second.host == from && other.first != f.session.instance; });
    // With no room, of an IP's or in all, one makes way: one heard of only
    // once, if there is any, as a host answers each second.
    const auto ofIP = [&](const auto &other) { return other.second.host.ip == from.ip; };
    const bool crowded = std::count_if(_found.begin(), _found.end(), ofIP) >= kMostOfIP;
    f.again = _found.count(f.session.instance) != 0;
    if (!f.again && (crowded || _found.size() >= kMostFound)) {
        const auto place = [&](const auto &other) {
            return std::tuple(crowded && !ofIP(other), other.second.again, other.second.heardMs);
        };
        _found.erase(std::min_element(_found.begin(), _found.end(),
                                      [&](const auto &a, const auto &b) { return place(a) < place(b); }));
    }
    f.host = from;
    f.heardMs = now;
    _found[f.session.instance] = f;
}

bool Play::taken(uint32_t link) const {
    const auto m = _members.lower_bound(link << 16);
    return link == _myLink || _links.count(link) || (m != _members.end() && m->second.link == link);
}

uint32_t Play::freeLink() {
    // Only 16 bits of a player's id hold it, so numbers come round again.
    do {
        _lastLink = _lastLink < 0xffff ? _lastLink + 1 : 2;
    } while (taken(_lastLink));
    return _lastLink;
}

void Play::handleJoin(const net::Address &from, Reader &r) {
    const Guid instance = r.guid();
    const std::string password = r.text();
    const uint32_t nonce = r.u32();
    if (!r.ok || _role != Role::kHost || instance != _session.instance || linkOf(from))
        return;
    uint32_t refusal = 0;
    if (_session.flags & (kSessionNewPlayersDisabled | kSessionJoinDisabled))
        refusal = kNoNewPlayers;
    else if (!_session.password.empty() && password != _session.password)
        refusal = kInvalidPassword;
    if (refusal) {
        Writer w(kRefused);
        w.u32(nonce);
        w.u32(refusal);
        sendTo(from, w);
        return;
    }
    const uint64_t now = nowMs();
    Joining j{nonce, 0, now, now, _viaListen};
    // The same join again if the welcome was lost.
    if (const auto known = _joining.find(from); known != _joining.end() && known->second.nonce == nonce)
        j.link = known->second.link;
    else
        j.link = freeLink();
    Writer w(kWelcome);
    w.u32(nonce);
    w.u32(j.link);
    _session.write(w);
    w.u32(_myLink);
    if (!answer(from, w))
        return;
    if (_joining.size() >= kMostJoining) {
        // The first half make way, so one who's there has some time to
        // answer however many come, and they're gone through but rarely.
        uint64_t first = now;
        for (const auto &[address, other] : _joining)
            first = std::min(first, other.welcomedMs);
        std::erase_if(_joining,
                      [&](const auto &other) { return other.second.welcomedMs <= first + (now - first) / 2; });
    }
    probe(from, j);
    _joining[from] = j;
}

void Play::letIn(const net::Address &from) {
    const auto j = _joining.find(from);
    if (j == _joining.end())
        return;
    // With no place, or its number given to another since, it waits: it's
    // asked again, and answers again.
    const uint32_t id = j->second.link;
    const auto ofIP = [&](const auto &l) { return l.second.address.ip == from.ip; };
    if (_links.size() >= kMostLinks || std::count_if(_links.begin(), _links.end(), ofIP) >= kMostOfIP || taken(id)) {
        j->second.welcomedMs = nowMs();
        return;
    }
    Link &l = _links[id];
    l.address = from;
    l.answered = true;
    l.acked = 1;
    l.heardMs = l.sentMs = nowMs();
    l.viaListen = j->second.viaListen;
    l.told = Link::Told::kNothing;
    _joining.erase(j);
}

void Play::handleEvent(uint32_t link, const std::vector<uint8_t> &event) {
    Reader r{event, 1};
    if (event.empty())
        return;
    // One who joined takes only the host's word; the host takes each one's
    // word for their own players.
    switch (event[0]) {
    case kEventPlayer: {
        Member m;
        m.read(r);
        if (r.ok && r.at < event.size()) {
            m.parent = r.u32();
            m.flags = r.u32();
        }
        if (!r.ok || m.id >> 16 != m.link || (_role == Role::kHost ? m.link != link : local(m)) || _members.count(m.id))
            return;
        // Its end made it without asking, so with no room for it it's told that it's gone.
        if (!(_role == Role::kHost && !m.group && full()) && addMember(m, link))
            return;
        if (_role == Role::kHost)
            sendReliable({link}, destroyEvent(m.id), link);
        return;
    }
    case kEventDestroy: {
        const uint32_t id = r.u32();
        const auto it = _members.find(id);
        if (!r.ok || it == _members.end() || (_role == Role::kHost && it->second.link != link))
            return;
        removeMember(id, link);
        return;
    }
    case kEventJoinGroup:
    case kEventLeaveGroup: {
        const uint32_t group = r.u32();
        const uint32_t player = r.u32();
        if (r.ok)
            membership(group, player, MemberKind::kPlayer, event[0] == kEventJoinGroup, link);
        return;
    }
    case kEventSession:
        if (_role == Role::kJoined) {
            SessionInfo session;
            session.read(r);
            if (!r.ok)
                return;
            session.password = _session.password;
            _session = session;
            if (_synced) {
                Message msg;
                msg.type = kSysSetSessionDesc;
                msg.session = _session;
                msg.session.password.clear();
                post(msg, link);
            }
        }
        return;
    case kEventData:
    case kEventChat: {
        const uint32_t from = r.u32();
        const uint32_t to = r.u32();
        const std::vector<uint8_t> data = r.bytes();
        const auto sender = _members.find(from);
        if (!r.ok || (_role == Role::kHost && (sender == _members.end() || sender->second.link != link)))
            return;
        route(link, from, to, data, true, event[0] == kEventChat);
        return;
    }
    case kEventSynced:
        _synced = true;
        return;
    case kEventName:
    case kEventMemberData: {
        const uint32_t id = r.u32();
        const auto it = _members.find(id);
        if (!r.ok || it == _members.end() || (_role == Role::kHost && it->second.link != link))
            return;
        if (event[0] == kEventName) {
            const std::string shortName = r.text();
            const std::string longName = r.text();
            if (!r.ok)
                return;
            it->second.shortName = shortName;
            it->second.longName = longName;
        } else {
            std::vector<uint8_t> data = r.bytes();
            if (!r.ok)
                return;
            it->second.data = std::move(data);
        }
        changed(event[0], id, link);
        return;
    }
    case kEventSubgroup: {
        const uint32_t parent = r.u32();
        const uint32_t group = r.u32();
        const bool add = r.u8() != 0;
        if (r.ok)
            membership(parent, group, MemberKind::kGroup, add, link);
        return;
    }
    case kEventPeer: {
        const uint32_t peer = r.u32();
        const uint32_t ip = r.u32();
        const uint32_t port = r.u32();
        if (r.ok && _role == Role::kJoined && peer != _myLink && port <= 0xffff &&
            (_peers.size() < kMostLinks || _peers.count(peer)))
            _peers[peer] = net::Address{ip, uint16_t(port)};
        return;
    }
    case kEventPeerGone: {
        const uint32_t peer = r.u32();
        if (r.ok && _role == Role::kJoined)
            _peers.erase(peer);
        return;
    }
    default:
        return;
    }
}

std::optional<uint32_t> Play::invoke(const ComInterface &iface, int index, Cpu &c) {
    std::lock_guard<std::recursive_mutex> guard(s->lock);
    const std::string_view m = iface.methods[size_t(index)].name;
    const bool w = wide(iface);
    if (m == "EnumConnections")
        return enumConnections(c, w);
    if (m == "InitializeConnection")
        return initializeConnection(c);
    if (m == "EnumSessions")
        return enumSessions(c, w);
    if (m == "Open")
        return open(c, w);
    if (m == "SecureOpen")
        return secureOpen(c, w);
    if (m == "Close")
        return close();
    if (m == "Initialize") // made through COM, it already is
        return kAlreadyInitialized;
    if (m == "CreatePlayer")
        return createMember(c, w, MemberKind::kPlayer, false);
    if (m == "CreateGroup")
        return createMember(c, w, MemberKind::kGroup, false);
    if (m == "CreateGroupInGroup")
        return createMember(c, w, MemberKind::kGroup, true);
    if (m == "AddGroupToGroup")
        return changeMembership(c.arg(1), c.arg(2), MemberKind::kGroup, true);
    if (m == "DeleteGroupFromGroup")
        return changeMembership(c.arg(1), c.arg(2), MemberKind::kGroup, false);
    if (m == "EnumGroups")
        return enumGroups(c, w);
    if (m == "EnumGroupsInGroup")
        return enumGroupsInGroup(c, w);
    if (m == "GetPlayerCaps")
        return getPlayerCaps(c);
    if (m == "GetPlayerData" || m == "GetGroupData")
        return getData(c, m == "GetGroupData");
    if (m == "SetPlayerData" || m == "SetGroupData")
        return setData(c, m == "SetGroupData");
    if (m == "GetPlayerName" || m == "GetGroupName")
        return getName(c, w, m == "GetGroupName");
    if (m == "SetPlayerName" || m == "SetGroupName")
        return setName(c, w, m == "SetGroupName");
    if (m == "GetPlayerAddress")
        return getPlayerAddress(c, w);
    if (m == "GetPlayerFlags" || m == "GetGroupFlags")
        return getFlags(c, m == "GetGroupFlags");
    if (m == "GetGroupParent")
        return getGroupParent(c);
    if (m == "GetPlayerAccount")
        return getPlayerAccount(c);
    if (m == "SendChatMessage")
        return sendChat(c, w);
    if (m == "GetGroupConnectionSettings" || m == "SetGroupConnectionSettings" || m == "StartSession")
        return onlyGroup(c.arg(2)); // (flags, group, ...)
    if (m == "DestroyPlayer")
        return destroyMember(c.arg(1), false);
    if (m == "DestroyGroup")
        return destroyMember(c.arg(1), true);
    if (m == "AddPlayerToGroup")
        return changeMembership(c.arg(1), c.arg(2), MemberKind::kPlayer, true);
    if (m == "DeletePlayerFromGroup")
        return changeMembership(c.arg(1), c.arg(2), MemberKind::kPlayer, false);
    if (m == "EnumPlayers")
        return enumPlayers(c, w);
    if (m == "EnumGroupPlayers")
        return enumGroupPlayers(c, w);
    if (m == "GetSessionDesc")
        return getSessionDesc(c, w);
    if (m == "SetSessionDesc")
        return setSessionDesc(c, w);
    if (m == "GetCaps")
        return getCaps(c);
    if (m == "Send")
        return send(c);
    if (m == "SendEx")
        return sendEx(c);
    if (m == "GetGroupOwner" || m == "SetGroupOwner" || m == "GetMessageQueue" || m == "CancelMessage" ||
        m == "CancelPriority")
        return kUnsupported;
    if (m == "Receive")
        return receive(c, w);
    if (m == "GetMessageCount")
        return getMessageCount(c);
    return std::nullopt;
}

/**
 * The lobby, for a program no lobby started: it has no settings to give
 * and no applications to start, but makes and reads DirectPlay addresses.
 */
class Lobby : public ComObject {
public:
    DirectPlay::State *s = nullptr;

    const ComInterface *query(const std::string &iid) override {
        for (const ComInterface *f : {&s->lobby2A, &s->lobby2, &s->lobbyA, &s->lobby})
            if (iid == f->iid)
                return f;
        return nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

private:
    // An address's chunks after its size: each a GUID naming it and its bytes.
    using Chunks = std::vector<std::pair<std::string, std::vector<uint8_t>>>;
    static uint32_t writeAddress(Cpu &c, const Chunks &chunks, uint32_t buffer, uint32_t sizeAt);
    static std::vector<uint8_t> readBytes(Cpu &c, uint32_t a, uint32_t size);
    uint32_t createAddress(Cpu &c);
    uint32_t createCompoundAddress(Cpu &c);
    uint32_t enumAddress(Cpu &c);
    uint32_t enumAddressTypes(Cpu &c) const;
};

std::vector<uint8_t> Lobby::readBytes(Cpu &c, uint32_t a, uint32_t size) {
    std::vector<uint8_t> v(size);
    for (uint32_t i = 0; i < size; ++i)
        v[i] = c.read8(a + i);
    return v;
}

uint32_t Lobby::writeAddress(Cpu &c, const Chunks &chunks, uint32_t buffer, uint32_t sizeAt) {
    if (!c.valid(sizeAt, 4))
        return kEInvalidArg;
    uint32_t need = 24;
    for (const auto &[guid, bytes] : chunks)
        need += 20 + uint32_t(bytes.size());
    if (!buffer || c.read32(sizeAt) < need || !c.valid(buffer, need)) {
        c.write32(sizeAt, need);
        return kBufferTooSmall;
    }
    ComHost::writeGuid(c, buffer, kAddressTotalSize);
    c.write32(buffer + 16, 4);
    c.write32(buffer + 20, need);
    uint32_t at = buffer + 24;
    for (const auto &[guid, bytes] : chunks) {
        ComHost::writeGuid(c, at, guid);
        c.write32(at + 16, uint32_t(bytes.size()));
        for (size_t i = 0; i < bytes.size(); ++i)
            c.write8(at + 20 + uint32_t(i), bytes[i]);
        at += 20 + uint32_t(bytes.size());
    }
    c.write32(sizeAt, need);
    return kSOk;
}

uint32_t Lobby::createAddress(Cpu &c) {
    // CreateAddress(service provider*, data type*, data, size, address, size*):
    // the service provider's chunk, then the one given.
    const uint32_t provider = c.arg(1);
    const uint32_t type = c.arg(2);
    const uint32_t data = c.arg(3);
    const uint32_t size = c.arg(4);
    if (!c.valid(provider, 16) || !c.valid(type, 16) || (size && !c.valid(data, size)))
        return kEInvalidArg;
    const Chunks chunks = {{kAddressServiceProvider, readBytes(c, provider, 16)},
                           {ComHost::guid(c, type), readBytes(c, data, size)}};
    return writeAddress(c, chunks, c.arg(5), c.arg(6));
}

uint32_t Lobby::createCompoundAddress(Cpu &c) {
    // CreateCompoundAddress(DPCOMPOUNDADDRESSELEMENT*, count, address,
    // size*): each element a data type's GUID, a size and the data. The
    // total size is the address's own.
    const uint32_t elements = c.arg(1);
    const uint32_t count = c.arg(2);
    if (!count || count > 64 || !c.valid(elements, 24 * count))
        return kEInvalidArg;
    Chunks chunks;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t e = elements + 24 * i;
        const uint32_t size = c.read32(e + 16);
        const uint32_t data = c.read32(e + 20);
        if (size && !c.valid(data, size))
            return kEInvalidArg;
        if (ComHost::guid(c, e) != kAddressTotalSize)
            chunks.emplace_back(ComHost::guid(c, e), readBytes(c, data, size));
    }
    return writeAddress(c, chunks, c.arg(3), c.arg(4));
}

uint32_t Lobby::enumAddress(Cpu &c) {
    // EnumAddress(callback, address, size, context): the callback
    // (data type*, size, data, context) for each chunk, until it answers FALSE.
    const uint32_t callback = c.arg(1);
    const uint32_t address = c.arg(2);
    const uint32_t size = c.arg(3);
    const uint32_t context = c.arg(4);
    if (!c.valid(address, size))
        return kEInvalidArg;
    for (uint32_t at = 0; at + 20 <= size;) {
        const uint32_t chunk = c.read32(address + at + 16);
        if (chunk > size - at - 20)
            return kEInvalidArg;
        uint32_t keepGoing = 0;
        if (c.call(callback, {address + at, chunk, address + at + 20, context}, keepGoing))
            return kEFail;
        if (!keepGoing)
            break;
        at += 20 + chunk;
    }
    return kSOk;
}

uint32_t Lobby::enumAddressTypes(Cpu &c) const {
    // EnumAddressTypes(callback, service provider*, context, flags): the
    // callback (data type*, context, flags) for each chunk the provider
    // needs. TCP/IP's is the host to join; the others aren't installed.
    const uint32_t callback = c.arg(1);
    const uint32_t provider = c.arg(2);
    const uint32_t context = c.arg(3);
    if (!c.valid(provider, 16))
        return kEInvalidArg;
    if (ComHost::guid(c, provider) != kTcpIp)
        return kUnavailable;
    Arena &memory = s->com.process().memory();
    const uint32_t type = memory.alloc(16);
    ComHost::writeGuid(c, type, kAddressInet);
    uint32_t ignored = 0;
    const Error e = c.call(callback, {type, context, 0}, ignored);
    memory.free(type);
    return e ? kEFail : kSOk;
}

std::optional<uint32_t> Lobby::invoke(const ComInterface &iface, int index, Cpu &c) {
    (void)iface;
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "CreateAddress")
        return createAddress(c);
    if (m == "CreateCompoundAddress")
        return createCompoundAddress(c);
    if (m == "EnumAddress")
        return enumAddress(c);
    if (m == "EnumAddressTypes")
        return enumAddressTypes(c);
    if (m == "EnumLocalApplications") // none registered
        return kSOk;
    if (m == "RunApplication")
        return kUnknownApplication;
    if (m == "Connect")
        return kNotLobbied;
    // The program's own settings and messages (application 0) it hasn't,
    // not having been started by a lobby; and it started no other.
    if (m == "GetConnectionSettings")
        return c.arg(1) ? kEInvalidArg : kNotLobbied;
    if (m == "SetConnectionSettings" || m == "ReceiveLobbyMessage" || m == "SendLobbyMessage" ||
        m == "SetLobbyMessageEvent")
        return c.arg(2) ? kEInvalidArg : kNotLobbied;
    return std::nullopt;
}

} // namespace

DirectPlay::~DirectPlay() = default;

DirectPlay::DirectPlay(Win32Process &process) : _s(std::make_unique<State>(process, *this)) {
    State *s = _s.get();
    for (ComInterface *f : {&s->directPlay2, &s->directPlay2A, &s->directPlay3, &s->directPlay3A, &s->directPlay4,
                            &s->directPlay4A, &s->lobby, &s->lobbyA, &s->lobby2, &s->lobby2A})
        s->com.define(*f);
    // DirectPlayLobbyCreate(service provider, lobby*, outer, data, size):
    // JK.EXE imports the ANSI one by ordinal 4.
    auto createLobby = [s](bool wide) {
        return [s, wide](Cpu &c) -> uint32_t {
            const uint32_t out = c.arg(1);
            if (c.arg(2))
                return kNoAggregation;
            if (c.arg(0) || c.arg(3) || c.arg(4) || !c.valid(out, 4))
                return kEInvalidArg;
            auto lobby = std::make_shared<Lobby>();
            lobby->s = s;
            c.write32(out, s->com.pointer(lobby, wide ? s->lobby : s->lobbyA));
            return kSOk;
        };
    };
    process.provideStdcall("DPLAYX.dll", "#4", 5, createLobby(false));
    process.provideStdcall("DPLAYX.dll", "DirectPlayLobbyCreateA", 5, createLobby(false));
    process.provideStdcall("DPLAYX.dll", "DirectPlayLobbyCreateW", 5, createLobby(true));
    auto earlier = process.createComObject;
    process.createComObject = [s, &process, earlier](const std::string &clsid, const std::string &iid, uint32_t out) {
        if (clsid == kClsidLobby) {
            auto lobby = std::make_shared<Lobby>();
            lobby->s = s;
            const ComInterface *f = lobby->query(iid);
            if (!f)
                return kENoInterface;
            if (process.cpu().valid(out, 4))
                process.cpu().write32(out, s->com.pointer(lobby, *f));
            return kSOk;
        }
        if (clsid != kClsidDirectPlay)
            return earlier ? earlier(clsid, iid, out) : kClassNotRegistered;
        auto play = std::make_shared<Play>();
        play->s = s;
        const ComInterface *f = play->query(iid);
        if (!f)
            return kENoInterface;
        {
            std::lock_guard<std::recursive_mutex> guard(s->lock);
            std::erase_if(s->objects, [](const std::weak_ptr<ComObject> &o) { return o.expired(); });
            s->objects.push_back(play);
        }
        if (process.cpu().valid(out, 4))
            process.cpu().write32(out, s->com.pointer(play, *f));
        return kSOk;
    };
}

DirectPlay::Traffic DirectPlay::traffic() const {
    std::lock_guard<std::recursive_mutex> guard(_s->lock);
    return _s->traffic;
}

bool DirectPlay::inSession() const {
    return _s->inSession;
}

void DirectPlay::update() {
    std::lock_guard<std::recursive_mutex> guard(_s->lock);
    bool open = false;
    for (const std::weak_ptr<ComObject> &o : _s->objects)
        if (const auto play = std::dynamic_pointer_cast<Play>(o.lock())) {
            play->update();
            open = open || play->open();
        }
    _s->inSession = open;
}

} // namespace reluva::x86
