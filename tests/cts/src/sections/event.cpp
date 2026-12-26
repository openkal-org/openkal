module okc.event;

import openkal.types;
import openkal.version;
import openkal.stream;
import openkal.event;
import openkal.process;
import openkal.conn;
import openkal.fs;      // a message-shaped listener is at a name in a directory
import okc.report;
import okc.spec;
import okc.child;
import openkal.macros;

namespace okc::event {

#ifdef MCPP_FEATURE_EVENT
namespace {

// What one wait handed back for `tag`, waiting at most `ns` for it; other completions are kept
// for the next ask. Clause 7.24: each operation completes once.
struct taken {
    bool        found = false;
    kal_intptr  result = 0;
    kal_uintptr word = 0, count = 0;
};

constexpr kal_u64 second = 1000000000ull;

taken take(kal_event q, kal_u64 tag, kal_u64 ns, int& extra) {
    kal_completion c[4];
    for (auto& x : c) x = kal::event::blank();
    taken t;
    const kal_intptr n = kal_event_wait(q, c, 4, ns);
    for (kal_intptr i = 0; i < n; ++i) {
        if (c[i].tag == tag && !t.found) { t.found = true; t.result = c[i].result; t.word = c[i].word; t.count = c[i].count; }
        else ++extra;
    }
    return t;
}

bool same(const char* a, const char* b, kal_uintptr n) {
    for (kal_uintptr i = 0; i < n; ++i)
        if (a[i] != b[i]) return false;
    return true;
}

void queue_itself(kal_event q) {
    kal_completion c = kal::event::blank();
    observe(kind::behaviour, kal_event_wait(q, &c, 1, 0) == 0, "a wait upon an empty queue with no bound to wait hands back nothing");
    observe(kind::behaviour, kal_event_post(q, 7) == kal_ok, "a tag is posted");
    int extra = 0;
    const taken t = take(q, 7, second, extra);
    observe(kind::behaviour, t.found && t.result == 0 && extra == 0, "the post completes once, with its tag and the result zero");
    observe(kind::behaviour, kal_event_cancel(q, 99) == kal_err_not_found, "cancelling a tag with nothing outstanding is kal_err_not_found");
}

void pipes(kal_event q) {
    if (!kal::event::has(kal::event::pipe)) {
        unobserved(kind::behaviour, "operations upon a pipe", "the implementation does not state KAL_EVENT_PROP_PIPE");
        return;
    }
    kal_stream r{}, w{};
    if (kal_process_pipe(&r, &w) != kal_ok) {
        unobserved(kind::behaviour, "operations upon a pipe", "no pipe was made");
        return;
    }
    char buf[16] = {};
    observe(kind::behaviour, kal_event_read(q, r, buf, sizeof buf, 1) == kal_ok, "a read is submitted upon a pipe's end");
    char other[4];
    observe(kind::behaviour, kal_event_read(q, r, other, sizeof other, 2) == kal_err_again,
            "a second read upon the same stream is kal_err_again");
    int extra = 0;
    taken t = take(q, 1, 0, extra);
    observe(kind::behaviour, !t.found, "the read has not completed while nothing was written");
    observe(kind::behaviour, kal_stream_write(w, "event", 5) == 5, "the other end is written");
    t = take(q, 1, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == 5 && same(buf, "event", 5), "the read completes with what was written, in the caller's buffer");

    const char text[] = "back";
    observe(kind::behaviour, kal_event_write(q, w, text, 4, 3) == kal_ok, "a write is submitted");
    t = take(q, 3, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == 4, "the write completes with what was written");
    char got[8] = {};
    observe(kind::behaviour, kal_stream_read(r, got, sizeof got) == 4 && same(got, "back", 4), "what the write wrote is read");

    observe(kind::behaviour, kal_event_read(q, r, buf, sizeof buf, 4) == kal_ok, "a read is submitted again");
    observe(kind::behaviour, kal_event_cancel(q, 4) == kal_ok, "it is cancelled");
    t = take(q, 4, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == -kal_err_closed, "a cancelled read completes with kal_err_closed");
    t = take(q, 4, 0, extra);
    observe(kind::behaviour, !t.found, "and completes once");

    observe(kind::behaviour, kal_event_read(q, r, buf, sizeof buf, 5) == kal_ok, "a read is submitted before the writer ends");
    kal::process::close_pipe(w);
    t = take(q, 5, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == 0, "a read completes with zero when the stream ends");

    observe(kind::behaviour, kal_event_read(q, r, buf, sizeof buf, 6) == kal_ok, "a read is submitted upon the ended stream");
    t = take(q, 6, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == 0, "and completes with zero at once");

    // Releasing a stream with a read outstanding cancels it; the completion still comes back.
    kal_stream r2{}, w2{};
    if (kal_process_pipe(&r2, &w2) == kal_ok) {
        observe(kind::behaviour, kal_event_read(q, r2, buf, sizeof buf, 8) == kal_ok, "a read is submitted upon a second pipe");
        kal::process::close_pipe(r2);
        t = take(q, 8, 5 * second, extra);
        observe(kind::behaviour, t.found && t.result == -kal_err_closed, "releasing the stream completes its read with kal_err_closed");
        kal::process::close_pipe(w2);
    }
    kal::process::close_pipe(r);
    observe(kind::behaviour, extra == 0, "no completion came that was not asked for");
}

// A write larger than a pipe holds completes once, with the whole buffer, while a read upon the
// other end in the same queue takes it apart (clauses 7.4 and 7.24: a write transfers the whole
// buffer or reports what prevented it).
void whole_writes(kal_event q) {
    if (!kal::event::has(kal::event::pipe)) return;
    kal_stream r{}, w{};
    if (kal_process_pipe(&r, &w) != kal_ok) return;
    constexpr kal_uintptr size = 256 * 1024;
    static char out[size], in[size];
    for (kal_uintptr i = 0; i < size; ++i) out[i] = static_cast<char>('a' + i % 23);
    kal_uintptr have = 0;
    observe(kind::behaviour, kal_event_write(q, w, out, size, 20) == kal_ok, "a write larger than a pipe holds is submitted");
    observe(kind::behaviour, kal_event_read(q, r, in, size, 21) == kal_ok, "a read upon the other end is submitted");
    bool written = false;
    kal_intptr wrote = 0;
    int writes = 0, others = 0;
    for (int round = 0; round < 2000 && !(written && have == size); ++round) {
        kal_completion c[4];
        for (auto& x : c) x = kal::event::blank();
        const kal_intptr n = kal_event_wait(q, c, 4, 5 * second);
        if (n <= 0) break;
        for (kal_intptr i = 0; i < n; ++i) {
            if (c[i].tag == 20) { written = true; wrote = c[i].result; ++writes; }
            else if (c[i].tag == 21) {
                if (c[i].result <= 0) { round = 2000; break; }
                have += static_cast<kal_uintptr>(c[i].result);
                if (have < size && kal_event_read(q, r, in + have, size - have, 21) != kal_ok) round = 2000;
            } else ++others;
        }
    }
    observe(kind::behaviour, written && writes == 1 && wrote == static_cast<kal_intptr>(size),
            "the write completes once, with the whole buffer");
    observe(kind::behaviour, have == size && same(in, out, size), "the other end reads every byte, in order");
    observe(kind::behaviour, others == 0, "no completion came that was not asked for");
    kal::process::close_pipe(w);
    kal::process::close_pipe(r);
}

#ifdef MCPP_FEATURE_CONN
void connections(kal_event q) {
    if (!kal::event::has(kal::event::conn)) {
        unobserved(kind::behaviour, "operations upon a stream-shaped connection", "the implementation does not state KAL_EVENT_PROP_CONN");
        return;
    }
    kal_conn a{}, b{};
    if (kal_conn_pair(0, &a, &b) != kal_ok) {
        unobserved(kind::behaviour, "operations upon a connection", "no pair of stream-shaped connections was made");
        return;
    }
    char buf[16] = {};
    kal_message m{ sizeof(kal_message), buf, sizeof buf, nullptr, 0 };
    observe(kind::behaviour, kal_event_recv(q, b, &m, 10) == kal_ok, "a receive is submitted upon a connection");
    kal_message s{ sizeof(kal_message), const_cast<char*>("pair"), 4, nullptr, 0 };
    kal_uintptr sent = 0;
    observe(kind::behaviour, kal_conn_send(a, &s, &sent) == kal_ok && sent == 4, "the other end sends");
    int extra = 0;
    taken t = take(q, 10, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == 4 && same(buf, "pair", 4) && t.count == 0,
            "the receive completes with the bytes and no handle");
    kal_close(kal_handle{kal::kind::conn, a.h});
    kal_close(kal_handle{kal::kind::conn, b.h});

    // An accept at a loopback listener, where the environment reaches an address.
    if (!kal::conn::has(kal::conn::address)) {
        unobserved(kind::behaviour, "an accept through the queue", "the implementation reaches no address");
        return;
    }
    kal_endpoint want{};
    want.addr[0] = 127; want.addr[3] = 1;
    want.addr_len = 4;
    want.port = 0;
    const kal_place lp{ sizeof(kal_place), kal_dir{}, nullptr, 0, &want };
    kal_listener l{};
    if (kal_conn_listen(0, &lp, &l) != kal_ok) {
        unobserved(kind::behaviour, "an accept through the queue", "no loopback listener was opened");
        return;
    }
    kal_endpoint bound{};
    kal_conn_endpoint(kal_handle{kal::kind::listener, l.h}, kal::macros::KAL_CONN_LOCAL_M, &bound);
    observe(kind::behaviour, kal_event_accept(q, l, 11) == kal_ok, "an accept is submitted");
    const kal_place cp{ sizeof(kal_place), kal_dir{}, nullptr, 0, &bound };
    kal_conn c{};
    const int orc = kal_conn_open(0, &cp, &c);
    t = take(q, 11, 5 * second, extra);
    observe(kind::behaviour, orc == kal_ok && t.found && t.result == 0 && t.word != 0, "the accept completes with the connection");
    if (t.found && t.word) kal_close(kal_handle{kal::kind::conn, t.word});
    if (orc == kal_ok) kal_close(kal_handle{kal::kind::conn, c.h});
    kal_close(kal_handle{kal::kind::listener, l.h});
    observe(kind::behaviour, extra == 0, "no completion came that was not asked for");
}

// A message is delivered whole: the receive completes with one send's bytes.
void messages(kal_event q) {
    if (!kal::event::has(kal::event::message)) {
        unobserved(kind::behaviour, "a receive upon a message-shaped connection", "the implementation does not state KAL_EVENT_PROP_MESSAGE");
        return;
    }
    kal_conn a{}, b{};
    if (kal_conn_pair(kal::macros::KAL_CONN_MESSAGE_M, &a, &b) != kal_ok) {
        unobserved(kind::behaviour, "a receive upon a message-shaped connection", "no pair of message-shaped connections was made");
        return;
    }
    char buf[16] = {};
    kal_message m{ sizeof(kal_message), buf, sizeof buf, nullptr, 0 };
    observe(kind::behaviour, kal_event_recv(q, b, &m, 12) == kal_ok, "a receive is submitted upon a message-shaped connection");
    int extra = 0;
    taken t = take(q, 12, 0, extra);
    observe(kind::behaviour, !t.found, "it has not completed while nothing was sent");
    kal_message s{ sizeof(kal_message), const_cast<char*>("whole"), 5, nullptr, 0 };
    kal_uintptr sent = 0;
    observe(kind::behaviour, kal_conn_send(a, &s, &sent) == kal_ok, "the other end sends one message");
    t = take(q, 12, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == 5 && same(buf, "whole", 5) && t.count == 0,
            "the receive completes with the whole message");
    observe(kind::behaviour, kal_event_recv(q, b, &m, 13) == kal_ok, "a second receive is submitted");
    kal_close(kal_handle{kal::kind::conn, b.h});
    t = take(q, 13, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == -kal_err_closed, "releasing the connection completes its receive with kal_err_closed");
    kal_close(kal_handle{kal::kind::conn, a.h});
    observe(kind::behaviour, extra == 0, "no completion came that was not asked for");
}

kal_message bytes_of(char* at, kal_uintptr n) { return kal_message{ sizeof(kal_message), at, n, nullptr, 0 }; }
void drop(kal_conn& c) {
    if (c.h) kal_close(kal_handle{kal::kind::conn, c.h});
    c = {};
}

// Waits for completions until `tag' is handed back, counting the others with `other' in `others'.
taken until(kal_event q, kal_u64 tag, kal_u64 other, int& others, int& extra) {
    taken t;
    while (!t.found) {
        kal_completion c = kal::event::blank();
        if (kal_event_wait(q, &c, 1, 5 * second) != 1) break;
        if (c.tag == tag) t = taken{ true, c.result, c.word, c.count };
        else if (c.tag == other && c.result == -kal_err_closed) ++others;
        else ++extra;
    }
    return t;
}
void collect(kal_event q, kal_u64 tag, int wanted, int& have, int& extra) {
    while (have < wanted) {
        kal_completion c = kal::event::blank();
        if (kal_event_wait(q, &c, 1, 5 * second) != 1) break;
        c.tag == tag && c.result == -kal_err_closed ? ++have : ++extra;
    }
}

// A CONNECTION WHERE ANOTHER WAS A MOMENT BEFORE. A handle's value may be that of one released with a receive
// outstanding, in this queue or in another of the program, and not handed back yet: what is submitted upon the
// new one is its own.
void in_the_place_of_one_released(kal_event q, kal_uintptr shape, const char* accepted, const char* received, const char* completed) {
    kal_event other{};
    if (kal_event_open(&other) != kal_ok) return;
    constexpr int rounds = 8;
    static char gone[rounds][8], here[8];
    static kal_message lost[rounds], got;
    int at_once = 0, came = 0, closed = 0, elsewhere = 0, extra = 0, released = 0;
    for (int round = 0; round < rounds; ++round) {
        kal_conn a{}, b{}, c{}, d{};
        if (kal_conn_pair(shape, &a, &b) != kal_ok) break;
        lost[round] = bytes_of(gone[round], sizeof gone[round]);
        if (kal_event_recv(round % 2 ? other : q, b, &lost[round], 50) == kal_ok) ++released;
        drop(b);
        drop(a);
        if (kal_conn_pair(shape, &c, &d) != kal_ok) break;
        got = bytes_of(here, sizeof here);
        if (kal_event_recv(q, d, &got, 51) == kal_ok) {
            ++at_once;
            const kal_message next = bytes_of(const_cast<char*>("next"), 4);
            kal_uintptr sent = 0;
            kal_conn_send(c, &next, &sent);
            const taken t = until(q, 51, 50, closed, extra);
            if (t.found && t.result == 4 && same(here, "next", 4)) ++came;
        }
        drop(d);
        drop(c);
    }
    collect(other, 50, rounds / 2, elsewhere, extra);
    collect(q, 50, rounds / 2, closed, extra);
    observe(kind::behaviour, at_once == rounds, accepted);
    observe(kind::behaviour, came == rounds, received);
    observe(kind::behaviour, released == rounds && closed + elsewhere == rounds && extra == 0, completed);
    kal::event::close(other);
}

#ifdef MCPP_FEATURE_SEND
// BOTH DIRECTIONS AT ONCE: a send upon a connection whose receive is outstanding, which is how a program that
// serves many connections holds each of them.
void both_directions(kal_event q, kal_uintptr shape, const char* accepted, const char* delivered, const char* still) {
    kal_conn a{}, b{};
    if (kal_conn_pair(shape, &a, &b) != kal_ok) return;
    char here[8] = {}, there[8] = {};
    kal_message in = bytes_of(here, sizeof here), at_peer = bytes_of(there, sizeof there);
    const kal_message ask = bytes_of(const_cast<char*>("ask"), 3), answer = bytes_of(const_cast<char*>("answer"), 6);
    int extra = 0, held = 0;
    bool taken_both = true, arrived = true;
    for (int round = 0; round < 3; ++round) {
        taken_both = taken_both && kal_event_recv(q, a, &in, 52) == kal_ok && kal_event_send(q, a, &ask, 53) == kal_ok;
        if (!taken_both) break;
        const taken sent = take(q, 53, 5 * second, extra);
        at_peer.len = sizeof there;
        arrived = arrived && sent.found && sent.result == 3 && kal_conn_recv(b, &at_peer) == kal_ok && at_peer.len == 3 && same(there, "ask", 3);
        kal_uintptr moved = 0;
        if (kal_conn_send(b, &answer, &moved) != kal_ok) break;
        const taken got = take(q, 52, 5 * second, extra);
        if (got.found && got.result == 6 && same(here, "answer", 6)) ++held;
        in = bytes_of(here, sizeof here);
    }
    observe(kind::behaviour, taken_both, accepted);
    observe(kind::behaviour, taken_both && arrived, delivered);
    observe(kind::behaviour, held == 3 && extra == 0, still);
    drop(a);
    drop(b);
}

// A MESSAGE SENT THROUGH THE QUEUE (0.27.4). The peer is read through the same queue, as a context
// that serves both does: where a send keeps its place, only the queue moves it on.
constexpr kal_uintptr most = 65536;
char g_out[most], g_in[most];

void fill(char* at, kal_uintptr n, int number) {
    for (kal_uintptr i = 0; i < n; ++i) at[i] = static_cast<char>('a' + (i + static_cast<kal_uintptr>(number)) % 23);
}
bool filled(const char* at, kal_uintptr n, int number) {
    for (kal_uintptr i = 0; i < n; ++i)
        if (at[i] != static_cast<char>('a' + (i + static_cast<kal_uintptr>(number)) % 23)) return false;
    return true;
}

// Sends numbered messages no one reads until one stays outstanding (tag 31), and says how many were
// delivered; -1 where sixty-four were.
int send_until_one_waits(kal_event q, kal_conn to, const kal_message& m, int& extra) {
    for (int number = 0; number < 64; ++number) {
        fill(g_out, m.len, number);
        if (kal_event_send(q, to, &m, 31) != kal_ok) return -1;
        const taken t = take(q, 31, second / 10, extra);
        if (!t.found) return number;
        if (t.result != static_cast<kal_intptr>(m.len)) return -1;
    }
    return -1;
}

void sends(kal_event q) {
    constexpr kal_uintptr shape = kal::macros::KAL_CONN_MESSAGE_M | kal::macros::KAL_CONN_HANDLES_M;
    if (!kal::event::has(kal::event::send) || !kal::event::has(kal::event::message)) {
        unobserved(kind::behaviour, "a send upon a message-shaped connection", "the implementation does not state KAL_EVENT_PROP_SEND");
        return;
    }
    kal_conn a{}, b{}, x{}, y{};
    if (kal_conn_pair(shape, &a, &b) != kal_ok || kal_conn_pair(shape, &x, &y) != kal_ok) {
        unobserved(kind::behaviour, "a send upon a message-shaped connection", "no pair of message-shaped connections was made");
        return;
    }
    int extra = 0;
    kal_handle carried{kal::kind::conn, y.h}, got{};
    const kal_message one{ sizeof(kal_message), const_cast<char*>("sent"), 4, &carried, 1 };
    observe(kind::behaviour, kal_event_send(q, a, &one, 30) == kal_ok, "a send is submitted upon a message-shaped connection");
    taken t = take(q, 30, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == 4, "the send completes with the bytes it sent");
    char buf[16] = {};
    kal_message r{ sizeof(kal_message), buf, sizeof buf, &got, 1 };
    observe(kind::behaviour, kal_conn_recv(b, &r) == kal_ok && r.len == 4 && same(buf, "sent", 4) && r.count == 1 && got.kind == kal::kind::conn,
            "the peer receives the message whole, with its handle");
    if (got.h) kal_close(got);
    drop(x);
    drop(y);

    kal_uintptr size = 0, handles = 0;
    kal_conn_limits(shape, &size, &handles);
    if (size > most) size = most;
    const kal_message whole = bytes_of(g_out, size);
    const int before = send_until_one_waits(q, a, whole, extra);
    if (before < 0) {
        unobserved(kind::behaviour, "a send its peer has no room for", "sixty-four messages no one read were delivered");
    } else {
        const kal_message other = bytes_of(buf, 1);
        observe(kind::behaviour, kal_event_send(q, a, &other, 32) == kal_err_again,
                "while a send waits for its peer to read, a second upon the connection is kal_err_again");
        kal_event_post(q, 33);
        t = take(q, 33, second, extra);
        observe(kind::behaviour, t.found, "and the queue hands back what else completes");

        int received = 0;
        bool sent = false;
        kal_message in = bytes_of(g_in, size);
        bool right = kal_event_recv(q, b, &in, 34) == kal_ok;
        for (int round = 0; right && round < 400 && !(sent && received == before + 1); ++round) {
            kal_completion c[4];
            for (auto& e : c) e = kal::event::blank();
            const kal_intptr n = kal_event_wait(q, c, 4, 5 * second);
            if (n <= 0) break;
            for (kal_intptr i = 0; i < n; ++i) {
                if (c[i].tag == 31) { sent = c[i].result == static_cast<kal_intptr>(size); continue; }
                if (c[i].tag != 34) { ++extra; continue; }
                right = right && c[i].result == static_cast<kal_intptr>(size) && filled(g_in, size, received);
                in = bytes_of(g_in, size);
                if (++received <= before) right = right && kal_event_recv(q, b, &in, 34) == kal_ok;
            }
        }
        observe(kind::behaviour, sent && right && received == before + 1,
                "the send completes as its peer reads, and every message arrives whole and in order");

        const int again = send_until_one_waits(q, a, whole, extra);
        observe(kind::behaviour, again >= 0 && kal_event_cancel(q, 31) == kal_ok, "a send that waits is cancelled");
        t = take(q, 31, 5 * second, extra);
        observe(kind::behaviour, t.found && t.result == -kal_err_closed, "the cancelled send completes with kal_err_closed");
        drop(a);
        int came = 0, ended = kal_ok;
        while (came <= again) {
            in = bytes_of(g_in, size);
            ended = kal_conn_recv(b, &in);
            if (ended != kal_ok || in.len != size || !filled(g_in, size, came)) break;
            ++came;
        }
        observe(kind::behaviour, came == again && ended == kal_err_closed,
                "its peer receives the messages before it whole, no part of it, and then the end");

        kal_conn c{}, d{};
        if (kal_conn_pair(shape, &c, &d) == kal_ok) {
            const bool waits = send_until_one_waits(q, c, whole, extra) >= 0;
            drop(c);
            t = take(q, 31, 5 * second, extra);
            observe(kind::behaviour, waits && t.found && t.result == -kal_err_closed,
                    "releasing the connection completes its send with kal_err_closed");
            drop(d);
        }
    }
    drop(a);
    drop(b);
    observe(kind::behaviour, extra == 0, "no completion came that was not asked for");
    both_directions(q, shape, "a send is submitted upon a message-shaped connection whose receive is outstanding",
                    "its peer receives it", "and the receive completes with what the peer answers");
    if (kal::event::has(kal::event::conn))
        both_directions(q, 0, "a send is submitted upon a stream-shaped connection whose receive is outstanding",
                        "its peer receives it", "and the receive completes with what the peer answers");
}
#endif

// An accept at a message-shaped listener, which is at a name (clause 7.22).
void accepts(kal_event q) {
    const kal_dir here = kal::fs::working();
    const char name[] = "okc-event-rendezvous";
    const kal_place at{ sizeof(kal_place), here, name, sizeof name - 1, nullptr };
    constexpr kal_uintptr shape = kal::macros::KAL_CONN_MESSAGE_M;
    const char* what = "an accept at a message-shaped listener";
    if (!kal::event::has(kal::event::message)) {
        unobserved(kind::behaviour, what, "the implementation does not state KAL_EVENT_PROP_MESSAGE");
        return;
    }
    if ((kal_fs_props(here) & kal::fs::local_endpoint.bits) == 0) {
        unobserved(kind::behaviour, what, "the working directory does not claim KAL_FS_PROP_LOCAL_ENDPOINT");
        return;
    }
    kal_fs_remove(here, at.name, at.len);
    kal_listener l{};
    if (kal_conn_listen(shape, &at, &l) != kal_ok) {
        unobserved(kind::behaviour, what, "no message-shaped listener was opened");
        return;
    }
    int extra = 0;
    // One that connects after the accept was submitted, and one that had connected before.
    for (int round = 0; round < 2; ++round) {
        const bool early = round == 1;
        kal_conn c{};
        int opened = early ? kal_conn_open(shape, &at, &c) : kal_ok;
        observe(kind::behaviour, kal_event_accept(q, l, 40) == kal_ok, "an accept is submitted at a message-shaped listener");
        if (!early) {
            const taken none = take(q, 40, 0, extra);
            observe(kind::behaviour, !none.found, "it has not completed while no one connected");
            opened = kal_conn_open(shape, &at, &c);
        }
        const taken t = take(q, 40, 5 * second, extra);
        kal_conn s{ t.word };
        observe(kind::behaviour, opened == kal_ok && t.found && t.result == 0 && s.h != 0,
                early ? "one that had connected before is accepted as well" : "it completes with the connection");
        if (opened == kal_ok && s.h != 0) {
            char buf[8] = {};
            kal_message r = bytes_of(buf, sizeof buf);
            const kal_message m = bytes_of(const_cast<char*>("hail"), 4);
            kal_uintptr sent = 0;
            const bool submitted = kal_event_recv(q, s, &r, 41) == kal_ok && kal_conn_send(c, &m, &sent) == kal_ok;
            const taken got = take(q, 41, 5 * second, extra);
            observe(kind::behaviour, submitted && got.found && got.result == 4 && same(buf, "hail", 4),
                    "the accepted connection receives what the connector sends");
        }
        drop(s);
        drop(c);
    }
    // Cancelled, the listener is as it was; released, it takes its accept with it.
    observe(kind::behaviour, kal_event_accept(q, l, 42) == kal_ok && kal_event_cancel(q, 42) == kal_ok, "an accept is cancelled");
    taken t = take(q, 42, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == -kal_err_closed, "a cancelled accept completes with kal_err_closed");
    kal_conn c{}, s{};
    observe(kind::behaviour, kal_conn_open(shape, &at, &c) == kal_ok && kal_conn_accept(l, &s) == kal_ok,
            "and the listener accepts the next connection");
    drop(c);
    drop(s);
    // Connections that come and go with a receive outstanding on both sides, each side with a queue of its own.
    kal_event theirs{};
    if (kal_event_open(&theirs) == kal_ok) {
        constexpr int visitors = 8;
        static char bytes[2 * visitors][8];
        static kal_message room[2 * visitors];
        for (int i = 0; i < 2 * visitors; ++i) room[i] = bytes_of(bytes[i], sizeof bytes[i]);
        int came = 0, submitted = 0, ours = 0;
        for (int i = 0; i < visitors; ++i) {
            kal_conn visitor{};
            if (kal_event_accept(q, l, 44) != kal_ok) break;
            const bool reached = kal_conn_open(shape, &at, &visitor) == kal_ok;
            if (!reached) kal_event_cancel(q, 44);
            const taken one = until(q, 44, 46, ours, extra);
            kal_conn served{ one.word };
            if (reached && one.found && one.result == 0 && served.h != 0) {
                ++came;
                if (kal_event_recv(theirs, visitor, &room[2 * i], 45) == kal_ok && kal_event_recv(q, served, &room[2 * i + 1], 46) == kal_ok) ++submitted;
            }
            drop(served);   // before its peer: what is outstanding upon each is cancelled, and nothing else ended it
            drop(visitor);
        }
        observe(kind::behaviour, came == visitors, "a listener goes on accepting while the connections it accepted come and go");
        observe(kind::behaviour, submitted == visitors, "and each of them takes a receive on both sides");
        kal::event::close(theirs);
        collect(q, 46, submitted, ours, extra);
    }
    observe(kind::behaviour, kal_event_accept(q, l, 43) == kal_ok, "an accept is submitted before the listener is released");
    kal_close(kal_handle{kal::kind::listener, l.h});
    t = take(q, 43, 5 * second, extra);
    observe(kind::behaviour, t.found && t.result == -kal_err_closed, "releasing the listener completes its accept with kal_err_closed");
    kal_fs_remove(here, at.name, at.len);
    observe(kind::behaviour, extra == 0, "no completion came that was not asked for");
}
#endif

void ends(kal_event q) {
    if (!kal::event::has(kal::event::exit)) {
        unobserved(kind::behaviour, "a program's end through the queue", "the implementation does not state KAL_EVENT_PROP_EXIT");
        return;
    }
    kal_process child{};
    if (!start_copy_running("openkal-conformance-child", argument_for(errand::exit_with_33), child)) {
        unobserved(kind::behaviour, "a program's end through the queue", "no copy was started");
        return;
    }
    observe(kind::behaviour, kal_event_exit(q, child, 20) == kal_ok, "the end of a started program is submitted");
    int extra = 0;
    const taken t = take(q, 20, 10 * second, extra);
    observe(kind::behaviour, t.found && t.result == 0 && t.word == 33 && t.count == 0,
            "it completes when the program ends, with its status, as kal_process_wait answers");
    kal::process::close(child);
}

#if defined(MCPP_FEATURE_WHOLE) && defined(MCPP_FEATURE_FS)
// A directory's names (0.27.6, clause 7.24, item 7).
void names_of_a_directory(kal_event q) {
    constexpr const char kPlace[] = "okc-conformance-watched.dir";
    constexpr kal_uintptr kLength = sizeof kPlace - 1;
    const kal_dir here = kal::fs::working();
    kal_dir d{}, again{};
    kal_fs_mkdir(here, kPlace, kLength);
    if (kal_fs_open_dir(here, kPlace, kLength, &d) != kal_ok || kal_fs_open_dir(here, kPlace, kLength, &again) != kal_ok) {
        unobserved(kind::behaviour, "a directory's names are watched", "the directory could not be made");
        return;
    }
    const auto put = [&](kal_dir in, const char* name, kal::fs::open_flags how) {
        kal_file f{};
        if (kal::fs::open_file(in, name, 1, how, &f) != kal_ok) return false;
        const bool written = kal_stream_write(kal::fs::stream_of(f), "x", 1) == 1;
        kal::fs::close(f);
        return written;
    };
    constexpr auto anew = kal::fs::open::write | kal::fs::open::create | kal::fs::open::truncate;
    const auto settled = [&](kal_u64 tag, kal_u64 ns, int& extra) { return take(q, tag, ns, extra); };
    int extra = 0;
    put(d, "a", anew);
    const int e = kal_event_watch(q, d, 60);
    if (!kal::event::has(kal::event::watch) || e == kal_err_not_supported) {
        observe(kind::behaviour, e == kal_err_not_supported, "a watch upon a directory's names is refused where it is not stated, or the volume tells nobody (0.27.6)");
    } else {
        observe(kind::behaviour, e == kal_ok && !settled(60, second / 20, extra).found && extra == 0, "a watch waits, and what changed before it is not told (0.27.6)");
        observe(kind::behaviour, kal_event_watch(q, d, 61) == kal_err_again, "a second upon one handle is kal_err_again");
        observe(kind::behaviour, kal_event_watch(q, again, 62) == kal_ok && put(d, "b", anew), "another handle of the directory is watched beside it");
        taken one{}, two{};
        for (int i = 0; i < 40 && !(one.found && two.found); ++i) {
            kal_completion c[4];
            for (auto& x : c) x = kal::event::blank();
            const kal_intptr n = kal_event_wait(q, c, 4, second / 10);
            for (kal_intptr k = 0; k < n; ++k) {
                taken& t = c[k].tag == 60 ? one : two;
                extra += t.found || (c[k].tag != 60 && c[k].tag != 62);
                t.found = true; t.result = c[k].result;
            }
        }
        observe(kind::behaviour, one.found && one.result == 0 && two.found && two.result == 0 && extra == 0, "a name made completes both, once each");
        put(d, "c", anew);
        observe(kind::behaviour, kal_event_watch(q, d, 63) == kal_ok && kal_fs_rename(d, "c", 1, d, "e", 1) == kal_ok && settled(63, 4 * second, extra).found, "a name that becomes another completes one");
        observe(kind::behaviour, kal_event_watch(q, d, 64) == kal_ok && kal_fs_remove(d, "e", 1) == kal_ok && settled(64, 4 * second, extra).found, "a name removed completes one");
        kal_event_watch(q, d, 65);
        put(d, "b", kal::fs::open::write);
        const bool told = settled(65, kal::event::has(kal::event::watch_writes) ? 4 * second : second / 20, extra).found;
        if (kal::event::has(kal::event::watch_writes))
            observe(kind::behaviour, told, "a file written in place completes one where that is stated");
        else if (told) kal_event_watch(q, d, 65);
        if (!told || !kal::event::has(kal::event::watch_writes)) kal_event_cancel(q, 65);
        while (take(q, 65, 0, extra).found) {}
        observe(kind::behaviour, kal_event_watch(q, d, 66) == kal_ok && kal_event_cancel(q, 66) == kal_ok && settled(66, second, extra).result == -kal_err_closed, "one that is cancelled completes with kal_err_closed");
        observe(kind::behaviour, kal_event_watch(q, d, 67) == kal_ok, "and the directory is watched again");
        kal::fs::close(d);
        d = kal_dir{};
        observe(kind::behaviour, settled(67, second, extra).result == -kal_err_closed, "one whose directory is released completes with kal_err_closed");
    }
    if (d.h != 0) kal::fs::close(d);
    kal_fs_remove(again, "a", 1);
    kal_fs_remove(again, "b", 1);
    kal::fs::close(again);
    observe(kind::behaviour, kal_fs_remove(here, kPlace, kLength) == kal_ok, "a directory that was watched is removed as any other");
}
#endif

}  // namespace
#endif

void run() {
    heading("openkal.event");
#ifndef MCPP_FEATURE_EVENT
    unobserved(kind::behaviour, "openkal.event", "the interface was not selected");
    return;
#else
    observe(kind::behaviour, kal::provides(kal::iface::event), "the implementation reports openkal.event as present");
    kal_event q{};
    observe(kind::behaviour, kal_event_open(&q) == kal_ok, "a queue is opened");
    queue_itself(q);
    pipes(q);
    whole_writes(q);
#ifdef MCPP_FEATURE_CONN
    connections(q);
    messages(q);
    if (kal::event::has(kal::event::message))
        in_the_place_of_one_released(q, kal::macros::KAL_CONN_MESSAGE_M,
                                     "a message-shaped connection in the place of one released takes a receive at once",
                                     "and receives what is sent to it",
                                     "what was submitted upon the ones released completes with kal_err_closed");
    if (kal::event::has(kal::event::conn))
        in_the_place_of_one_released(q, 0, "a stream-shaped connection in the place of one released takes a receive at once",
                                     "and receives what is sent to it",
                                     "what was submitted upon the ones released completes with kal_err_closed");
    accepts(q);
#ifdef MCPP_FEATURE_SEND
    sends(q);
#else
    unobserved(kind::behaviour, "a send upon a message-shaped connection", "the operation of 0.27.4 was not selected (--features send)");
#endif
#else
    unobserved(kind::behaviour, "operations upon a connection", "openkal.conn was not selected");
#endif
    ends(q);
#if defined(MCPP_FEATURE_WHOLE) && defined(MCPP_FEATURE_FS)
    names_of_a_directory(q);
#else
    unobserved(kind::behaviour, "a directory's names are watched", "the operation of 0.27.6 was not selected (--features whole)");
#endif
    kal::event::close(q);
#endif
}

}  // namespace okc::event
