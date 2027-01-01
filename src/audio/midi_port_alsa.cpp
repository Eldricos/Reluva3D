// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The host's MIDI outputs on Linux and the BSDs: ALSA's sequencer, which
// hardware ports and software synthesizers (FluidSynth, Munt, TiMidity)
// all appear on. libasound is loaded when first asked for, so Reluva
// starts where it isn't there; built without ALSA's headers, there are
// no outputs.

#include "audio/midi_port.h"

#if __has_include(<alsa/asoundlib.h>) && __has_include(<dlfcn.h>)
#include <alsa/asoundlib.h>
#include <dlfcn.h>
#define RELUVA_HAVE_ALSA 1
#endif

#include <mutex>
#include <utility>

namespace reluva::audio {

#ifdef RELUVA_HAVE_ALSA

namespace {

// The functions of libasound used, by their own declarations.
struct Alsa {
    decltype(&snd_seq_open) open = nullptr;
    decltype(&snd_seq_close) close = nullptr;
    decltype(&snd_seq_set_client_name) setClientName = nullptr;
    decltype(&snd_seq_client_id) clientId = nullptr;
    decltype(&snd_seq_create_simple_port) createSimplePort = nullptr;
    decltype(&snd_seq_connect_to) connectTo = nullptr;
    decltype(&snd_seq_client_info_malloc) clientInfoMalloc = nullptr;
    decltype(&snd_seq_client_info_free) clientInfoFree = nullptr;
    decltype(&snd_seq_client_info_set_client) clientInfoSetClient = nullptr;
    decltype(&snd_seq_client_info_get_client) clientInfoGetClient = nullptr;
    decltype(&snd_seq_client_info_get_name) clientInfoGetName = nullptr;
    decltype(&snd_seq_query_next_client) queryNextClient = nullptr;
    decltype(&snd_seq_port_info_malloc) portInfoMalloc = nullptr;
    decltype(&snd_seq_port_info_free) portInfoFree = nullptr;
    decltype(&snd_seq_port_info_set_client) portInfoSetClient = nullptr;
    decltype(&snd_seq_port_info_set_port) portInfoSetPort = nullptr;
    decltype(&snd_seq_port_info_get_port) portInfoGetPort = nullptr;
    decltype(&snd_seq_port_info_get_name) portInfoGetName = nullptr;
    decltype(&snd_seq_port_info_get_capability) portInfoGetCapability = nullptr;
    decltype(&snd_seq_query_next_port) queryNextPort = nullptr;
    decltype(&snd_seq_event_output_direct) outputDirect = nullptr;
    decltype(&snd_midi_event_new) encoderNew = nullptr;
    decltype(&snd_midi_event_free) encoderFree = nullptr;
    decltype(&snd_midi_event_reset_encode) encoderReset = nullptr;
    decltype(&snd_midi_event_encode) encode = nullptr;
    decltype(&snd_strerror) error = nullptr;
    decltype(&snd_lib_error_set_handler) setErrorHandler = nullptr;
};

// ALSA's library prints its errors itself; Reluva says them its own way.
void quiet(const char *, int, const char *, int, const char *, ...) {
}

template<typename F>
bool symbol(void *library, const char *name, F &out) {
    out = reinterpret_cast<F>(dlsym(library, name));
    return out != nullptr;
}

const Alsa *alsa() {
    static const Alsa *loaded = []() -> const Alsa * {
        // Kept for the program's life, as the ports made from it may be.
        void *library = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);
        if (!library)
            return nullptr;
        static Alsa a;
        const bool all = symbol(library, "snd_seq_open", a.open) && symbol(library, "snd_seq_close", a.close) &&
                         symbol(library, "snd_seq_set_client_name", a.setClientName) &&
                         symbol(library, "snd_seq_client_id", a.clientId) &&
                         symbol(library, "snd_seq_create_simple_port", a.createSimplePort) &&
                         symbol(library, "snd_seq_connect_to", a.connectTo) &&
                         symbol(library, "snd_seq_client_info_malloc", a.clientInfoMalloc) &&
                         symbol(library, "snd_seq_client_info_free", a.clientInfoFree) &&
                         symbol(library, "snd_seq_client_info_set_client", a.clientInfoSetClient) &&
                         symbol(library, "snd_seq_client_info_get_client", a.clientInfoGetClient) &&
                         symbol(library, "snd_seq_client_info_get_name", a.clientInfoGetName) &&
                         symbol(library, "snd_seq_query_next_client", a.queryNextClient) &&
                         symbol(library, "snd_seq_port_info_malloc", a.portInfoMalloc) &&
                         symbol(library, "snd_seq_port_info_free", a.portInfoFree) &&
                         symbol(library, "snd_seq_port_info_set_client", a.portInfoSetClient) &&
                         symbol(library, "snd_seq_port_info_set_port", a.portInfoSetPort) &&
                         symbol(library, "snd_seq_port_info_get_port", a.portInfoGetPort) &&
                         symbol(library, "snd_seq_port_info_get_name", a.portInfoGetName) &&
                         symbol(library, "snd_seq_port_info_get_capability", a.portInfoGetCapability) &&
                         symbol(library, "snd_seq_query_next_port", a.queryNextPort) &&
                         symbol(library, "snd_seq_event_output_direct", a.outputDirect) &&
                         symbol(library, "snd_midi_event_new", a.encoderNew) &&
                         symbol(library, "snd_midi_event_free", a.encoderFree) &&
                         symbol(library, "snd_midi_event_reset_encode", a.encoderReset) &&
                         symbol(library, "snd_midi_event_encode", a.encode) &&
                         symbol(library, "snd_strerror", a.error) &&
                         symbol(library, "snd_lib_error_set_handler", a.setErrorHandler);
        if (!all)
            return nullptr;
        a.setErrorHandler(quiet);
        return &a;
    }();
    return loaded;
}

// An output another client offers: a port that takes subscriptions.
struct Output {
    std::string name;
    int client;
    int port;
};

snd_seq_t *openSequencer(const Alsa &a, std::string &error) {
    snd_seq_t *seq = nullptr;
    if (const int err = a.open(&seq, "default", SND_SEQ_OPEN_OUTPUT, 0); err < 0) {
        error = std::string("ALSA's sequencer won't open: ") + a.error(err);
        return nullptr;
    }
    a.setClientName(seq, "Reluva");
    return seq;
}

std::vector<Output> listOutputs(const Alsa &a, snd_seq_t *seq) {
    std::vector<Output> out;
    snd_seq_client_info_t *client = nullptr;
    snd_seq_port_info_t *port = nullptr;
    if (a.clientInfoMalloc(&client) < 0)
        return out;
    if (a.portInfoMalloc(&port) < 0) {
        a.clientInfoFree(client);
        return out;
    }
    const int self = a.clientId(seq);
    a.clientInfoSetClient(client, -1);
    while (a.queryNextClient(seq, client) >= 0) {
        const int id = a.clientInfoGetClient(client);
        if (id == self || id == SND_SEQ_CLIENT_SYSTEM)
            continue;
        a.portInfoSetClient(port, id);
        a.portInfoSetPort(port, -1);
        while (a.queryNextPort(seq, port) >= 0) {
            const unsigned caps = a.portInfoGetCapability(port);
            constexpr unsigned kTakes = SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE;
            if ((caps & kTakes) != kTakes || (caps & SND_SEQ_PORT_CAP_NO_EXPORT))
                continue;
            out.push_back({std::string(a.clientInfoGetName(client)) + ": " + a.portInfoGetName(port), id,
                           a.portInfoGetPort(port)});
        }
    }
    a.portInfoFree(port);
    a.clientInfoFree(client);
    return out;
}

class AlsaPort final : public MidiPort {
public:
    AlsaPort(const Alsa &a, snd_seq_t *seq, int port, snd_midi_event_t *encoder, std::string name)
        : _a(a), _seq(seq), _port(port), _encoder(encoder), _name(std::move(name)) {}
    ~AlsaPort() override {
        _a.encoderFree(_encoder);
        _a.close(_seq);
    }

    void send(uint32_t message) override {
        const uint8_t bytes[3] = {uint8_t(message), uint8_t(message >> 8), uint8_t(message >> 16)};
        const int length = midiMessageLength(bytes[0]);
        if (length)
            write(bytes, size_t(length));
    }
    void sendExclusive(const std::vector<uint8_t> &message) override {
        if (!message.empty())
            write(message.data(), message.size());
    }
    std::string name() const override { return _name; }

private:
    // The bytes as sequencer events, each sent at once to whoever's
    // connected to the port.
    void write(const uint8_t *bytes, size_t size) {
        const std::lock_guard<std::mutex> lock(_mutex);
        _a.encoderReset(_encoder);
        size_t done = 0;
        while (done < size) {
            snd_seq_event_t event;
            snd_seq_ev_clear(&event);
            const long used = _a.encode(_encoder, bytes + done, long(size - done), &event);
            if (used <= 0)
                return;
            done += size_t(used);
            if (event.type == SND_SEQ_EVENT_NONE)
                continue; // a message still being put together
            snd_seq_ev_set_source(&event, _port);
            snd_seq_ev_set_subs(&event);
            snd_seq_ev_set_direct(&event);
            _a.outputDirect(_seq, &event);
        }
    }

    const Alsa &_a;
    snd_seq_t *_seq;
    int _port;
    snd_midi_event_t *_encoder;
    std::string _name;
    std::mutex _mutex;
};

} // namespace

std::string host_midi::api() {
    return alsa() ? "ALSA" : "";
}

std::vector<std::string> host_midi::outputs() {
    std::vector<std::string> names;
    const Alsa *a = alsa();
    if (!a)
        return names;
    std::string error;
    snd_seq_t *seq = openSequencer(*a, error);
    if (!seq)
        return names;
    for (const Output &o : listOutputs(*a, seq))
        names.push_back(o.name);
    a->close(seq);
    return names;
}

Error host_midi::open(const std::string &name, std::shared_ptr<MidiPort> &out) {
    const Alsa *a = alsa();
    if (!a)
        return Error::fail("ALSA's library (libasound.so.2) isn't here");
    std::string error;
    snd_seq_t *seq = openSequencer(*a, error);
    if (!seq)
        return Error::fail(error);
    const std::vector<Output> outputs = listOutputs(*a, seq);
    const Output *chosen = nullptr;
    for (const Output &o : outputs)
        if (name.empty() || o.name == name) {
            chosen = &o;
            break;
        }
    if (!chosen) {
        a->close(seq);
        return Error::fail(name.empty() ? "ALSA has no MIDI outputs" : "No ALSA MIDI output is named " + name);
    }
    const int port = a->createSimplePort(seq, "Reluva", SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ,
                                         SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
    snd_midi_event_t *encoder = nullptr;
    int err = port < 0 ? port : a->connectTo(seq, port, chosen->client, chosen->port);
    // Room for an exclusive message of a few kilobytes at once; longer
    // ones go in pieces.
    if (err >= 0)
        err = a->encoderNew(4096, &encoder);
    if (err < 0) {
        a->close(seq);
        return Error::fail("Cannot connect to " + chosen->name + ": " + a->error(err));
    }
    out = std::make_shared<AlsaPort>(*a, seq, port, encoder, chosen->name);
    return Error::success();
}

#else

std::string host_midi::api() {
    return "";
}

std::vector<std::string> host_midi::outputs() {
    return {};
}

Error host_midi::open(const std::string &, std::shared_ptr<MidiPort> &) {
    return Error::fail("This build has no MIDI outputs: it was made without ALSA's headers");
}

#endif

} // namespace reluva::audio
