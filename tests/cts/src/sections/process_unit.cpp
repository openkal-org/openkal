module okc.process;

import openkal.version;
import openkal.macros;
import openkal.types;
import openkal.process;
import openkal.stream;
import openkal.conn;
import openkal.fs;
import openkal.env;
import openkal.time;
import openkal.timeout;
import openkal.event;
import okc.report;
import okc.spec;
import okc.child;

// WHAT A UNIT'S HOLDER DOES WITH IT (0.27.4, clause 7.26): it is kept, listed,
// paused, referred to and handed over. The flag is a bit and is observed wherever
// the interface is; the operations are a patch's (clause 8), so their
// observations are in the feature `unit'.
namespace okc::process {
#if defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_FS) && defined(MCPP_FEATURE_TIME)
namespace {

constexpr kal_uintptr quiet = (kal::process::null_in_flag | kal::process::null_out_flag | kal::process::null_err_flag).bits;

#ifdef MCPP_FEATURE_UNIT
constexpr kal_u64 moment = 5u * 1000u * 1000u;

// Asks until it holds, for ten seconds.
template <class F> bool eventually(F&& holds) {
    for (int i = 0; i < 2000; ++i) {
        if (holds()) return true;
        kal_time_sleep(moment);
    }
    return false;
}

kal_uintptr members(kal_job unit, kal_u64* ids = nullptr, kal_uintptr capacity = 0) {
    kal_uintptr count = 0;
    return kal_process_job_members(unit, ids, capacity, &count) == kal_ok ? count : ~kal_uintptr{0};
}
kal_u64 identifier(kal_process p) {
    kal_program_info info{};
    info.self_size = sizeof info;
    return kal_process_info(p, kal::process::info::id, &info) == kal_ok ? info.id : 0;
}

void listed() {
    if (!kal::process::has(kal::process::job_members)) {
        kal_uintptr count = 0;
        observe(kind::behaviour, kal_process_job_members(kal_job{}, nullptr, 0, &count) == kal_err_not_supported,
                "an unclaimed listing of a unit is refused rather than half provided");
        return;
    }
    kal_job unit{};
    kal_process child{};
    described how;
    how.job = &unit;
    how.flags = quiet;
    if (start_copy_as(errand::wait_to_be_terminated, how, child) != kal_ok) {
        unobserved(kind::behaviour, "a unit's programs are listed", "a copy of this program could not be started");
        return;
    }
    kal_u64 ids[4]{};
    observe(kind::behaviour, members(unit, ids, 4) == 1 && ids[0] != 0 && ids[0] == identifier(child),
            "a unit's one program is listed by its identifier");
    observe(kind::behaviour, members(unit) == 1, "without room for an identifier the number is answered");
    kal_process_job_terminate(unit);
    int status = 0, terminated = 0;
    // Asked before the end is collected: an ended program is not a member.
    observe(kind::behaviour, eventually([&] { return members(unit) == 0; }),
            "a program that has ended is not listed, although its starter has not awaited it");
    await_copy(child, status, terminated);
    kal::process::close(unit);
}

// A PAUSED PROGRAM HAS NOT ENDED, to whoever started it and to one that waits for it and is paused as well: what
// is waited for is the end, and the status is the one it ended with.
void paused_is_not_ended() {
    static constexpr char count[] = "okc-conformance-count.tmp", until[] = "okc-conformance-until.tmp";
    const kal_dir here = kal::fs::working();
    const auto size = [&]() -> kal_u64 {
        kal_node_info info = kal::fs::info_for_caller();
        return kal_fs_info(here, count, sizeof count - 1, 0, kal::fs::field::size, &info) == kal_ok ? info.size : 0;
    };
    kal_fs_remove(here, count, sizeof count - 1);
    kal_fs_remove(here, until, sizeof until - 1);
    const char* after[3] = { argument_for(errand::count_in_file), count, until };
    kal_job unit{};
    kal_process child{};
    described how;
    how.after = after;
    how.after_count = 3;
    how.job = &unit;
    how.flags = quiet;
    if (start_copy_as(errand::relay_by_default, how, child) != kal_ok) return;
    const bool runs = eventually([&] { return size() >= 3; });
    const bool stopped = kal_process_job_pause(unit) == kal_ok;
    kal_time_sleep(20 * moment);
    observe(kind::behaviour, runs && stopped && identifier(child) != 0, "a paused program is still described");
#ifdef MCPP_FEATURE_TIMEOUT
    int early = 0, by_environment = 0;
    observe(kind::behaviour, kal_timeout_wait_process(child, 20 * moment, &early, &by_environment) == kal_err_again,
            "a bounded wait for a paused program finds that it has not ended");
#endif
#ifdef MCPP_FEATURE_EVENT
    kal_event q{};
    kal_completion c = kal::event::blank();
    const bool submitted = kal::event::has(kal::event::exit) && kal_event_open(&q) == kal_ok && kal_event_exit(q, child, 1) == kal_ok;
    if (submitted) observe(kind::behaviour, kal_event_wait(q, &c, 1, 20 * moment) == 0, "its end submitted to a queue has not completed");
#endif
    kal_process_job_resume(unit);
    kal_file f{};
    if (kal_fs_open(here, until, sizeof until - 1, (kal::fs::open::write | kal::fs::open::create).bits, &f) == kal_ok) kal::fs::close(f);
#ifdef MCPP_FEATURE_EVENT
    if (submitted)
        observe(kind::behaviour, kal_event_wait(q, &c, 1, 2000 * moment) == 1 && c.tag == 1 && c.result == 0 && c.word == 95 && c.count == 0,
                "and completes with the status it ends with");
    if (q.h != 0) kal::event::close(q);
#endif
    int status = 0, terminated = 0;
    observe(kind::behaviour, await_copy(child, status, terminated) && terminated == 0 && status == 95,
            "a program that was paused while it waited for another is told how that one ended");
    kal::process::close(unit);
    kal_fs_remove(here, count, sizeof count - 1);
    kal_fs_remove(here, until, sizeof until - 1);
}

void paused() {
    if (!kal::process::has(kal::process::job_pause)) {
        observe(kind::behaviour, kal_process_job_pause(kal_job{}) == kal_err_not_supported
                                     && kal_process_job_resume(kal_job{}) == kal_err_not_supported,
                "an unclaimed pause is refused rather than half provided");
        return;
    }
    static constexpr char name[] = "okc-conformance-count.tmp";
    const kal_dir here = kal::fs::working();
    const auto size = [&]() -> kal_u64 {
        kal_node_info info = kal::fs::info_for_caller();
        return kal_fs_info(here, name, sizeof name - 1, 0, kal::fs::field::size, &info) == kal_ok ? info.size : 0;
    };
    kal_fs_remove(here, name, sizeof name - 1);
    const char* after[1] = { name };
    kal_job unit{};
    kal_process child{};
    described how;
    how.after = after;
    how.after_count = 1;
    how.job = &unit;
    how.flags = quiet;
    if (start_copy_as(errand::count_in_file, how, child) != kal_ok) {
        unobserved(kind::behaviour, "a unit is paused", "a copy of this program could not be started");
        return;
    }
    const bool runs = eventually([&] { return size() >= 3; });
    const int asked = kal_process_job_pause(unit);
    const kal_u64 at_pause = size();
    kal_time_sleep(40 * moment);
    observe(kind::behaviour, runs && asked == kal_ok && size() == at_pause, "no program of a paused unit runs");
    observe(kind::behaviour, kal_process_job_pause(unit) == kal_ok, "pausing a paused unit changes nothing");
    observe(kind::behaviour, kal_process_job_resume(unit) == kal_ok && eventually([&] { return size() > at_pause; }),
            "and its programs go on when it is resumed");
    observe(kind::behaviour, kal_process_job_resume(unit) == kal_ok, "resuming a running unit changes nothing");
    kal_process_job_pause(unit);
    int status = 0, terminated = 0;
    const int ended = kal_process_job_terminate(unit);
    observe(kind::behaviour, ended == kal_ok && await_copy(child, status, terminated) && terminated == 1,
            "a paused unit is ended without being resumed");
    kal::process::close(unit);
    kal_fs_remove(here, name, sizeof name - 1);

    if (start_copy_as(errand::pause_itself, described{}, child) == kal_ok && await_copy(child, status, terminated))
        observe(kind::behaviour, terminated == 0 && status == 86, "a program does not pause the unit it is in");
}

// A member starts a program in a unit of its own, without a terminal, and ends.
void kept() {
    static constexpr const char* what = "a program that took a unit of its own is still in the kept unit it was started in";
    kal_job unit{};
    kal_process child{};
    described how;
    how.job = &unit;
    how.flags = quiet | kal::process::keep_unit_flag.bits;
    const int started = start_copy_as(errand::start_apart_and_end, how, child);
    if (started == kal_err_not_supported) {
        unobserved(kind::behaviour, what, "the environment keeps no unit where this program runs");
        return;
    }
    int status = 0, terminated = 0;
    if (started != kal_ok || !await_copy(child, status, terminated) || status != 84) {
        observe(kind::behaviour, false, "a kept unit is formed and its first member starts a program");
        return;
    }
    kal_u64 left[2]{};
    observe(kind::behaviour, eventually([&] { return members(unit, left, 2) == 1; }), what);

#ifdef MCPP_FEATURE_CONN
    if ((kal_props(kal::macros::KAL_IFACE_CONN_M) & kal::macros::KAL_CONN_PROP_JOBS_M) != 0) {
        kal_conn mine{}, theirs{};
        kal_process receiver{};
        const kal_uintptr shape = kal::macros::KAL_CONN_MESSAGE_M | kal::macros::KAL_CONN_HANDLES_M;
        described to;
        to.flags = (kal::process::null_out_flag | kal::process::null_err_flag).bits;
        const bool paired = kal_conn_pair(shape, &mine, &theirs) == kal_ok;
        if (paired) to.streams.in = kal_stream_of(kal_handle{ kal::macros::KAL_KIND_CONN_M, theirs.h });
        const bool there = paired && start_copy_as(errand::end_received_unit, to, receiver) == kal_ok;
        char byte = 'u';
        kal_handle carried{ kal::macros::KAL_KIND_JOB_M, unit.h };
        kal_message m{ sizeof(kal_message), &byte, 1, &carried, 1 };
        kal_uintptr sent = 0;
        const int e = there ? kal_conn_send(mine, &m, &sent) : kal_err_closed;
        if (paired) {
            kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, theirs.h });
            kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, mine.h });
        }
        observe(kind::behaviour, e == kal_ok && await_copy(receiver, status, terminated) && terminated == 0 && status == 88
                                     && eventually([&] { return members(unit) == 0; }),
                "a kept unit sent in a message is ended by the program that received it");
    }
#endif
    observe(kind::behaviour, kal_process_job_terminate(unit) == kal_ok && eventually([&] { return members(unit) == 0; }),
            "and it ends with the unit, although the program that started it had ended");
    kal::process::close(unit);
}

// Only a kept unit is carried.
void carried() {
#ifdef MCPP_FEATURE_CONN
    kal_job unit{};
    kal_process child{};
    described how;
    how.job = &unit;
    how.flags = quiet;
    kal_conn a{}, b{};
    if (!kal::process::has(kal::process::job) || start_copy_as(errand::wait_to_be_terminated, how, child) != kal_ok) return;
    const kal_uintptr shape = kal::macros::KAL_CONN_MESSAGE_M | kal::macros::KAL_CONN_HANDLES_M;
    if (kal_conn_pair(shape, &a, &b) == kal_ok) {
        char byte = 'u';
        kal_handle handle{ kal::macros::KAL_KIND_JOB_M, unit.h };
        kal_message m{ sizeof(kal_message), &byte, 1, &handle, 1 };
        kal_uintptr sent = 0;
        const int e = kal_conn_send(a, &m, &sent);
        observe(kind::behaviour, e == kal_err_not_supported || e == kal_err_invalid,
                "a unit formed without KAL_SPAWN_KEEP_UNIT is not carried in a message");
        kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, a.h });
        kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, b.h });
    }
    kal_process_job_terminate(unit);
    int status = 0, terminated = 0;
    await_copy(child, status, terminated);
    kal::process::close(unit);
#endif
}

void referred_to() {
    kal_job unit{};
    kal_process child{};
    described how;
    how.job = &unit;
    how.flags = quiet;
    if (!kal::process::has(kal::process::job) || start_copy_as(errand::wait_to_be_terminated, how, child) != kal_ok) return;
    static char reference[512];
    kal_uintptr used = 0;
    const int made = kal_process_job_reference(unit, reference, sizeof reference, &used);
    if (made == kal_ok) {
        kal_uintptr needed = 0;
        observe(kind::behaviour, kal_process_job_reference(unit, reference, 0, &needed) == kal_err_no_space,
                "a reference that does not fit is kal_err_no_space");
        kal_process_job_reference(unit, reference, sizeof reference, &used);
        kal_job seen{};
        kal_u32 state = kal::process::job_state::unknown;
        const bool open = kal_process_job_open(reference, used, &seen) == kal_ok;
        observe(kind::behaviour, open && kal_process_job_observe(seen, reference, used, &state) == kal_ok && state == kal::process::job_state::occupied,
                "the reference of a unit the caller holds and is not in observes it");
        kal_process_job_terminate(unit);
        int status = 0, terminated = 0;
        await_copy(child, status, terminated);
        observe(kind::behaviour, open && eventually([&] {
                    return kal_process_job_observe(seen, reference, used, &state) == kal_ok && state == kal::process::job_state::empty; }),
                "and reports it empty when it has ended");
        if (open) kal::process::close(seen);
    } else {
        observe(kind::behaviour, made == kal_err_not_supported, "a unit whose reference cannot be made is kal_err_not_supported");
        kal_process_job_terminate(unit);
        int status = 0, terminated = 0;
        await_copy(child, status, terminated);
    }
    kal::process::close(unit);
}

void called() {
    kal_process self{};
    if (kal_process_self(&self) != kal_ok) return;
    char name[256];
    const kal_intptr n = kal_process_name(self, name, sizeof name);
    if (n == -kal_err_not_supported) {
        unobserved(kind::behaviour, "a program's name is answered", "the environment keeps none");
    } else {
        put("  this program is called \"");
        if (n > 0 && static_cast<kal_uintptr>(n) < sizeof name) { name[n] = 0; put(name); }
        put("\"\n");
        observe(kind::behaviour, n > 0 && kal_process_name(self, nullptr, 0) == n, "a program's name is answered, its length first");
    }
    kal::process::close(self);
}
#endif

}  // namespace
#endif

void run_units() {
    heading("openkal.process: units");
#if !defined(MCPP_FEATURE_PROCESS) || !defined(MCPP_FEATURE_ENV) || !defined(MCPP_FEATURE_FS) || !defined(MCPP_FEATURE_TIME)
    unobserved(kind::behaviour, "a unit is kept, listed and paused", "the interfaces the observation needs were not selected");
#else
    // The flag, wherever the interface is.
    {
        kal_job unit{};
        kal_process child{};
        described how;
        how.job = &unit;
        how.flags = quiet | kal::process::keep_unit_flag.bits;
        if (!kal::process::has(kal::process::keep_unit)) {
            observe(kind::behaviour, start_copy_as(errand::exit_with_33, how, child) == kal_err_not_supported && unit.h == 0,
                    "a unit that would have to be kept where the environment cannot is refused, and nothing started");
        } else {
            how.job = nullptr;
            observe(kind::behaviour, start_copy_as(errand::exit_with_33, how, child) == kal_err_invalid,
                    "a kept unit is formed by a start that names a unit");
        }
    }
#ifndef MCPP_FEATURE_UNIT
    unobserved(kind::behaviour, "a unit is listed, paused and referred to", "the operations of 0.27.4 were not selected (--features unit)");
#else
    listed();
    paused();
    if (kal::process::has(kal::process::job_pause)) paused_is_not_ended();
    if (kal::process::has(kal::process::keep_unit)) kept();
    carried();
    referred_to();
    called();
#endif
#endif
}

}  // namespace okc::process
