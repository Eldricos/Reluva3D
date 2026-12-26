// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/meeting.h"
#include "common/portmap.h"
#include "engines/zero/net/session.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva {
class System;
} // namespace reluva

namespace reluva::zero {
class Catalog;
} // namespace reluva::zero

namespace reluva::zero::swbf {

/**
 * Playing with others, as the menus have it: sessions found, begun and
 * joined, and the one the player's in, which lasts from the menus into its
 * battles (docs/engines/zero/games/swbf/systems/multiplayer.md).
 */
class Network {
public:
    /** What it needs of the computer it runs on. */
    struct Machine {
        /** Opens a socket on a port, or on any for 0; null if it can't. */
        std::function<std::unique_ptr<net::UdpSocket>(uint16_t)> open;
        /** Finds a host's address by its name. */
        std::function<bool(const std::string &, uint32_t &)> resolve;
        /** Milliseconds since any moment. */
        std::function<uint64_t()> now;
        /** Asks the router to let others in to a port; may be empty. */
        std::function<std::unique_ptr<net::PortMapper>(uint16_t)> openRouter;
        std::vector<uint32_t> broadcasts; ///< System::broadcastAddresses.
        std::vector<uint32_t> addresses;  ///< Its own.
    };
    /** Of a system, which must outlive it. */
    static Machine machineOf(System &sys);

    /** One that can be joined. */
    struct Found {
        SessionInfo info;
        net::Address address; ///< Nowhere if it's joined through the meeting server.
        uint32_t meeting = 0; ///< Its number there.
        int ping = -1;        ///< Milliseconds; -1 if not known.
    };

    /**
     * @param meetingServer "host" or "host:port", which sessions on the Internet are listed at; may be empty.
     * @param fingerprint Of the game's files (fingerprintOf).
     */
    Network(Machine machine, std::string meetingServer, uint32_t fingerprint);
    ~Network();
    Network(const Network &) = delete;
    Network &operator=(const Network &) = delete;

    /** Takes what came, and sends what's due. */
    void update();

    /** Looks for sessions, on the Internet or nearby, until stopLooking(). */
    ///@{
    void look(bool onInternet);
    void stopLooking();
    std::vector<Found> found() const;
    ///@}
    /** Whether there's a meeting server to look at. */
    bool hasMeetingServer() const { return !_meetingServer.empty(); }

    /** Begins a session of the player's own. False if there's no network. */
    bool host(HostSession::Setup setup, bool onInternet);
    /** Joins one that was found, or one at "host" or "host:port". False if it can't even be tried. */
    ///@{
    bool join(const Found &session, const std::string &player, const std::string &password);
    bool join(const std::string &address, const std::string &player, const std::string &password);
    ///@}
    /** Leaves the session, or stops joining. */
    void leave();
    /** The one the player's in or is joining; null for none. */
    ///@{
    Session *session() { return _session.get(); }
    const Session *session() const { return _session.get(); }
    HostSession *hosted() { return _hosted; }
    ///@}
    /** This computer's address, for others to join: "192.168.1.5". */
    std::string address() const;
    /** What came of asking the router to let others in; empty while it isn't known or needn't be told. */
    std::string routerSays();

private:
    std::optional<net::Address> addressOf(const std::string &text, uint16_t port) const;
    void begin(std::unique_ptr<net::UdpSocket> socket, const net::Address &host, const std::string &player,
               const std::string &password);

    Machine _machine;
    std::string _meetingServer;
    uint32_t _fingerprint;
    std::unique_ptr<SessionFinder> _finder;
    std::unique_ptr<net::MeetingSocket> _meeting; // while looking on the Internet
    uint64_t _askedMs = 0;
    std::unique_ptr<Session> _session;
    HostSession *_hosted = nullptr;           // the session, if it's the player's own
    net::MeetingSocket *_published = nullptr; // its socket, if it's listed at the meeting server
    std::unique_ptr<net::PortMapper> _router;
    bool _routerSaid = false;
};

/** A number that differs, but for rare chance, between games whose files do. */
uint32_t fingerprintOf(const Catalog &catalog);

} // namespace reluva::zero::swbf
