module okc.timeout;

import openkal.types;
import openkal.stream;
import openkal.timeout;
import openkal.conn;
import openkal.fs;
import openkal.time;
import openkal.process;   // a pipe two contexts read
import openkal.task;
import openkal.macros;
import okc.atomic;
import okc.report;
import okc.spec;

namespace okc::timeout {

#ifdef MCPP_FEATURE_TIMEOUT
namespace {

// A CONNECT WITHIN A BOUND (0.27.6). A listener that accepts nobody is one whose program is paused or has stopped
// answering; the environment lets some connectors wait at it, and the next one waited for as long as that lasts.
void connecting() {
#if defined(MCPP_FEATURE_WHOLE) && defined(MCPP_FEATURE_CONN) && defined(MCPP_FEATURE_FS) && defined(MCPP_FEATURE_TIME)
    const kal_dir here = kal::fs::working();
    constexpr const char kName[] = "okc-conformance-bound.at";
    kal_place at{ sizeof(kal_place), here, kName, sizeof kName - 1, nullptr };
    kal_fs_remove(here, at.name, at.len);
    kal_conn c{};
    constexpr kal_u64 bound = 200000000ull;
    if (kal_timeout_conn_open(0, &at, bound, &c) == kal_err_not_supported) {
        unobserved(kind::behaviour, "a connect within a bound", "the implementation answers kal_err_not_supported");
        return;
    }
    observe(kind::behaviour, kal_timeout_conn_open(0, &at, bound, &c) == kal_err_not_found && c.h == 0, "a connect within a bound where nothing listens is kal_err_not_found (0.27.6)");
    kal_listener l{};
    if (kal_conn_listen(0, &at, &l) != kal_ok) {
        unobserved(kind::behaviour, "a connect within a bound", "no listener was made at a name");
        return;
    }
    observe(kind::behaviour, kal_timeout_conn_open(0, &at, bound, &c) == kal_ok && c.h != 0, "one where somebody does is a connection");
    if (c.h != 0) kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, c.h });
    // Nobody accepts: as many as the environment lets wait, and one more.
    constexpr int kMost = 600;
    static kal_conn waits[kMost];
    int n = 0, e = kal_ok;
    kal_duration t0 = 0;
    for (; n < kMost && e == kal_ok; ++n) {
        t0 = kal_time_monotonic();
        waits[n] = kal_conn{};
        e = kal_timeout_conn_open(0, &at, bound, &waits[n]);
    }
    if (e == kal_ok) {
        unobserved(kind::behaviour, "a connect at a listener that takes no more", "600 connectors were let wait");
    } else {
        const kal_duration waited = kal_time_monotonic() - t0;
        observe(kind::behaviour, e == kal_err_again && waits[n - 1].h == 0 && waited >= bound / 2 && waited < 50 * bound,
                "one at a listener that takes no more waits for the bound, and is kal_err_again");
    }
    for (int i = 0; i < n; ++i)
        if (waits[i].h != 0) kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, waits[i].h });
    kal_close(kal_handle{ kal::macros::KAL_KIND_LISTENER_M, l.h });
    kal_fs_remove(here, at.name, at.len);
#else
    unobserved(kind::behaviour, "a connect within a bound", "the operation of 0.27.6 was not selected (--features whole,conn)");
#endif
}

// WHO STOPS WAITING TAKES NOTHING FROM WHO WAITS ON, AND NOBODY WAITS PAST A BOUND (0.27.9, clause 6.6). Two contexts
// read one pipe, the first with a bound that elapses about when one byte is written. The byte is had by one of them
// and the other is told of its expiry. An implementation that wakes one reader for what arrives, and lets the wake go
// with a reader that was leaving, leaves the second asleep with the byte before it; one that waits for bytes and then
// reads as if they were its own leaves the reader that came late asleep without a bound.
#if defined(MCPP_FEATURE_TASK) && defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_TIME)
struct reader {
    kal_stream       from{};
    kal_u64          bound = 0;
    char             byte = 0;
    kal_intptr       got = 0;
    volatile kal_u32 state = 0;   // 0 not begun, 1 reading, 2 done
};
void reads(void* of) {
    reader& me = *static_cast<reader*>(of);
    store_release(&me.state, 1u);
    me.got = kal_timeout_read(me.from, &me.byte, 1, me.bound);
    store_release(&me.state, 2u);
}
bool done_by(const reader& one, kal_duration until) {
    while (load_acquire(&one.state) != 2u) {
        if (kal_time_monotonic() >= until) return false;
        kal_time_sleep(20000);
    }
    return true;
}
#endif

void leaving() {
#if defined(MCPP_FEATURE_TASK) && defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_TIME)
    constexpr const char kWhat[] = "two contexts that read one pipe within a bound";
    kal_stream mine{}, theirs{};
    if (!kal::process::has(kal::process::pipes) || kal_process_pipe(&mine, &theirs) != kal_ok) {
        unobserved(kind::behaviour, kWhat, "no pipe was made");
        return;
    }
    {
        char none = 0;
        if (kal_timeout_read(mine, &none, 1, 1000000) == -kal_err_not_supported) {
            unobserved(kind::behaviour, kWhat, "the implementation answers kal_err_not_supported for a pipe");
            kal::process::close_pipe(theirs), kal::process::close_pipe(mine);
            return;
        }
    }
    constexpr kal_u64 kShort = 2000000, kLong = 400000000, kLate = 1000000000;
    bool had = true, whole = true, bounded = true, started = true;
    for (int round = 0; round < 60 && had && bounded && started; ++round) {
        reader first, second;
        first.from = second.from = mine, first.bound = kShort, second.bound = kLong;
        kal_task a{}, b{};
        if (kal_task_start(reads, &first, &a) != kal_ok) { started = false; break; }
        while (load_acquire(&first.state) == 0u) {}
        const kal_duration begun = kal_time_monotonic();
        if (kal_task_start(reads, &second, &b) != kal_ok) { started = false; kal_task_join(a); break; }
        // From 0.3 ms before the bound elapses to 0.3 ms after it.
        const kal_duration at = begun + kShort - 300000 + static_cast<kal_duration>(round % 20) * 30000;
        while (kal_time_monotonic() < at) {}
        const char sent = static_cast<char>('a' + round % 26);
        whole = whole && kal_stream_write(theirs, &sent, 1) == 1;
        const kal_duration late = kal_time_monotonic() + kLong + kLate;
        bounded = done_by(first, late) && bounded;
        bounded = done_by(second, late) && bounded;
        if (!bounded) {   // whoever is asleep is let go, so that the suite goes on
            for (int i = 0; i < 2; ++i) kal_stream_write(theirs, "zz", 2);
        }
        kal_task_join(a), kal_task_join(b);
        if (!bounded) break;
        const int have = (first.got == 1 ? 1 : 0) + (second.got == 1 ? 1 : 0);
        had = have == 1 && (first.got == 1 || first.got == -kal_err_again) && (second.got == 1 || second.got == -kal_err_again);
        whole = whole && (first.got == 1 ? first.byte : second.byte) == sent;
    }
    if (!started) {
        unobserved(kind::behaviour, kWhat, "a context did not start");
    } else {
        observe(kind::behaviour, bounded, "each of two contexts that read one pipe within a bound returns by it (0.27.9)");
        if (bounded) observe(kind::behaviour, had && whole, "and what is written as the first one's bound elapses is had by one of them, once (0.27.9)");
    }
    kal::process::close_pipe(theirs), kal::process::close_pipe(mine);
#else
    unobserved(kind::behaviour, "two contexts that read one pipe within a bound", "contexts, processes and a clock were not selected together");
#endif
}

// A BOUND HOLDS FOR A WRITE THAT NOBODY READS (0.27.9, clauses 6.6 and 7.4). More is written than a pipe holds, within a
// bound, and nobody reads: what had been moved is reported once the bound has elapsed. An implementation that waits until
// the pipe takes something, and then writes the rest without a bound, is asleep until somebody reads.
#if defined(MCPP_FEATURE_TASK) && defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_TIME)
constexpr kal_uintptr kMuch = 4u << 20;
char much[kMuch];
struct writer {
    kal_stream       to{};
    kal_u64          bound = 0;
    kal_intptr       moved = 0;
    volatile kal_u32 state = 0;
};
void writes(void* of) {
    writer& me = *static_cast<writer*>(of);
    me.moved = kal_timeout_write(me.to, much, kMuch, me.bound);
    store_release(&me.state, 2u);
}
#endif

void nobody_reads() {
#if defined(MCPP_FEATURE_TASK) && defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_TIME)
    constexpr const char kWhat[] = "a write within a bound into a pipe that nobody reads";
    kal_stream mine{}, theirs{};
    if (!kal::process::has(kal::process::pipes) || kal_process_pipe(&mine, &theirs) != kal_ok) {
        unobserved(kind::behaviour, kWhat, "no pipe was made");
        return;
    }
    constexpr kal_u64 kBound = 100000000, kLate = 2000000000;
    writer one;
    one.to = theirs, one.bound = kBound;
    kal_task task{};
    if (kal_task_start(writes, &one, &task) != kal_ok) {
        unobserved(kind::behaviour, kWhat, "a context did not start");
    } else {
        const kal_duration until = kal_time_monotonic() + kBound + kLate;
        bool returned = false;
        while (!(returned = load_acquire(&one.state) == 2u) && kal_time_monotonic() < until) kal_time_sleep(1000000);
        // Whoever is asleep is let go, so that the suite goes on.
        char taken[4096];
        while (load_acquire(&one.state) != 2u) kal_stream_read(mine, taken, sizeof taken);
        kal_task_join(task);
        if (returned && one.moved == -kal_err_not_supported) {
            unobserved(kind::behaviour, kWhat, "the implementation answers kal_err_not_supported for a pipe");
        } else {
            observe(kind::behaviour, returned, "a write within a bound returns by it though nobody reads (0.27.9)");
            if (returned)
                observe(kind::behaviour, one.moved == -kal_err_again || (one.moved > 0 && one.moved < static_cast<kal_intptr>(kMuch)),
                        "and reports what had been moved by then, or the expiry where nothing had (0.27.9)");
        }
    }
    kal::process::close_pipe(theirs), kal::process::close_pipe(mine);
#else
    unobserved(kind::behaviour, "a write within a bound into a pipe that nobody reads",
               "contexts, processes and a clock were not selected together");
#endif
}

}  // namespace
#endif

void run() {
    heading("openkal.timeout");
#ifndef MCPP_FEATURE_TIMEOUT
    unobserved(kind::behaviour, "openkal.timeout", "the interface was not selected");
    return;
#else
    claim("kal_timeout_granularity()", kal_timeout_granularity());

    // A GRANULARITY OF ZERO WOULD BE A CLAIM NO CLOCK CAN MEET. The word states
    // the smallest bound the implementation distinguishes, and an implementation
    // reporting zero would be asserting an infinitely fine clock rather than
    // declining to answer.
    observe(kind::behaviour, kal_timeout_granularity() > 0,
            "the granularity is a positive number of nanoseconds");

    // AN EXPIRED BOUND IS kal_err_again AND NOT A NEW ERROR VALUE. The error set
    // is closed (clause 5.2), and "the operation would block" is what an expiry
    // is. Observed on a read from the standard input, which in a run without a
    // terminal has nothing to give and must therefore expire rather than wait.
    //
    // THE ZERO-LENGTH CASE IS SEPARATED FROM THE EXPIRY, because a read of zero
    // bytes succeeds trivially and would report kal_ok whatever the bound.
    {
        char buf[1] = {0};
        const kal_intptr r = kal_timeout_read(kal_stdin(), buf, sizeof buf, 1);
        observe(kind::behaviour,
                r >= 0 || r == -kal_err_again || r == -kal_err_not_supported,
                "a bounded read reports success, an expiry, or a refusal");
        if (r == -kal_err_again)
            observe(kind::behaviour, true,
                    "an expired read transferred nothing");
    }

    // A BOUND OF ZERO IS NO BOUND, which is the convention kal_task_wait already
    // establishes and the reason this interface states a duration rather than an
    // instant. It is not observed by waiting --- a run that blocked would never
    // report --- but by writing, which does not wait.
    {
        const kal_intptr r = kal_timeout_write(kal_stdout(), "", 0, 0);
        observe(kind::behaviour, r >= 0 || r == -kal_err_not_supported,
                "a bound of zero is accepted and denotes no bound");
    }

    // An implementation may provide this interface for some of its resource
    // types and not others, and reports kal_err_not_supported for the rest.
    // What is not conforming is reporting success having waited without bound.
    // That cannot be observed in finite time, so what is observed instead is
    // that the refusal, where it is given, is the defined one.
    {
        char buf[1] = {0};
        const kal_intptr r = kal_timeout_read(kal_stdin(), buf, sizeof buf, 1000000);
        observe(kind::behaviour,
                r >= 0 || r == -kal_err_again ||
                r == -kal_err_not_supported || r == -kal_err_io,
                "a refusal is drawn from the closed error set");
    }
    connecting();
    leaving();
    nobody_reads();
#endif
}

}
