module okc.event;

import openkal.types;
import openkal.version;
import openkal.stream;
import openkal.event;
import openkal.process;
import openkal.conn;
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
#else
    unobserved(kind::behaviour, "operations upon a connection", "openkal.conn was not selected");
#endif
    ends(q);
    kal::event::close(q);
#endif
}

}  // namespace okc::event
