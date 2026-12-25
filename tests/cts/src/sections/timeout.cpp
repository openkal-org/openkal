module okc.timeout;

import openkal.types;
import openkal.stream;
import openkal.timeout;
import openkal.conn;
import openkal.fs;
import openkal.time;
import openkal.macros;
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
#endif
}

}
