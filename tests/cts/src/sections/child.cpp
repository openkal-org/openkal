module okc.child;

// Every openkal module is imported unconditionally, in this and in every other
// section. An import creates no link-time dependency of its own --- what
// creates one is a call --- so the conditionals that select what is examined
// guard the calls and never the imports. They could not guard the imports in
// any case: an import inside a conditional block is refused by the build, and
// refused for a good reason, since a module graph that depends on the
// preprocessor is a module graph that cannot be scanned.
import openkal.types;
import openkal.abort;
import openkal.env;
import openkal.stream;
import openkal.time;
import openkal.fs;
import openkal.process;
import openkal.task;
import openkal.map;
import openkal.memory;
import openkal.macros;
import openkal.conn;
import okc.report;

namespace okc {
namespace {

bool same(const char* a, kal_uintptr alen, const char* b) {
    kal_uintptr n = 0; while (b[n]) ++n;
    if (n != alen) return false;
    for (kal_uintptr i = 0; i < n; ++i) if (a[i] != b[i]) return false;
    return true;
}

}  // namespace

const char* argument_for(errand e) {
    switch (e) {
        case errand::exit_with_33:       return "--child-exit";
        case errand::exit_after_writing: return "--child-exit-after-writing";
        case errand::abort_with_message: return "--child-abort";
        case errand::wait_to_be_terminated: return "--child-wait";
        case errand::report_grants:      return "--child-grants";
        case errand::report_no_preopens: return "--child-no-preopens";
        case errand::end_as_requested:   return "--child-end-as-requested";
        case errand::count_requests:     return "--child-count-requests";
        case errand::map_beyond_shortened: return "--child-map-beyond-shortened";
        case errand::hold_memory:        return "--child-hold-memory";
        case errand::grow_memory:        return "--child-grow-memory";
        case errand::read_and_write_null: return "--child-read-and-write-null";
        case errand::report_resources:   return "--child-report-resources";
        case errand::fault:              return "--child-fault";
        case errand::write_in_first_grant: return "--child-write-in-first-grant";
        case errand::count_vectors:      return "--child-count-vectors";
        case errand::declare_unit:       return "--child-declare-unit";
        case errand::report_given:       return "--child-report-given";
        case errand::relay_composed:     return "--child-relay-composed";
        case errand::relay_own:          return "--child-relay-own";
        case errand::spin:               return "--child-spin";
        case errand::try_network:        return "--child-try-network";
        case errand::relay_by_default:   return "--child-relay-by-default";
        case errand::start_bound:        return "--child-start-bound";
        case errand::start_apart_and_end: return "--child-start-apart-and-end";
        case errand::pause_itself:       return "--child-pause-itself";
        case errand::end_received_unit:  return "--child-end-received-unit";
        case errand::count_in_file:      return "--child-count-in-file";
        case errand::write_file:         return "--child-write-file";
        case errand::look_at_names:      return "--child-look-at-names";
        case errand::reach_program:      return "--child-reach-program";
        case errand::look_beneath:       return "--child-look-beneath";
        case errand::reach_loopback:     return "--child-reach-loopback";
        case errand::none:               break;
    }
    return "";
}

errand child_errand() {
#ifdef MCPP_FEATURE_ENV
    for (kal_uintptr i = 1; i < kal_env_arg_count(); ++i) {
        char abuf[1024];
        const kal_intptr alen = kal_env_arg(i, abuf, sizeof abuf);
        if (alen < 0 || static_cast<kal_uintptr>(alen) >= sizeof abuf) continue;
        const kal_uintptr len = static_cast<kal_uintptr>(alen);
        const char* a = abuf;
        if (same(a, len, argument_for(errand::exit_with_33)))       return errand::exit_with_33;
        if (same(a, len, argument_for(errand::exit_after_writing))) return errand::exit_after_writing;
        if (same(a, len, argument_for(errand::abort_with_message))) return errand::abort_with_message;
        if (same(a, len, argument_for(errand::wait_to_be_terminated))) return errand::wait_to_be_terminated;
        if (same(a, len, argument_for(errand::report_grants)))      return errand::report_grants;
        if (same(a, len, argument_for(errand::report_no_preopens))) return errand::report_no_preopens;
        if (same(a, len, argument_for(errand::end_as_requested)))   return errand::end_as_requested;
        if (same(a, len, argument_for(errand::count_requests)))     return errand::count_requests;
        if (same(a, len, argument_for(errand::map_beyond_shortened))) return errand::map_beyond_shortened;
        if (same(a, len, argument_for(errand::hold_memory)))  return errand::hold_memory;
        if (same(a, len, argument_for(errand::grow_memory)))  return errand::grow_memory;
        if (same(a, len, argument_for(errand::read_and_write_null))) return errand::read_and_write_null;
        if (same(a, len, argument_for(errand::report_resources))) return errand::report_resources;
        if (same(a, len, argument_for(errand::fault)))            return errand::fault;
        if (same(a, len, argument_for(errand::write_in_first_grant))) return errand::write_in_first_grant;
        if (same(a, len, argument_for(errand::count_vectors)))    return errand::count_vectors;
        if (same(a, len, argument_for(errand::declare_unit)))     return errand::declare_unit;
        if (same(a, len, argument_for(errand::report_given)))     return errand::report_given;
        if (same(a, len, argument_for(errand::relay_composed)))   return errand::relay_composed;
        if (same(a, len, argument_for(errand::relay_own)))        return errand::relay_own;
        if (same(a, len, argument_for(errand::spin)))             return errand::spin;
        if (same(a, len, argument_for(errand::try_network)))      return errand::try_network;
        static constexpr errand of_0_27_4[] = {
            errand::relay_by_default, errand::start_bound, errand::start_apart_and_end, errand::pause_itself, errand::end_received_unit,
            errand::count_in_file, errand::write_file, errand::look_at_names, errand::reach_program, errand::reach_loopback,
            errand::look_beneath };
        for (errand e : of_0_27_4) if (same(a, len, argument_for(e))) return e;
        // The errand is the second element; what follows it under
        // `count_vectors' is two thousand elements that name none.
        break;
    }
#endif
    return errand::none;
}

namespace {
// Something the specification requires shall NOT run after kal_exit. A static
// object whose destructor writes is the shortest thing that would betray an
// implementation calling a C library's exit instead of terminating.
//
// GUARDED ON `openkal.process`, WHICH IS THE INTERFACE THAT MAKES THE
// OBSERVATION RATHER THAN THE ONE THE OBJECT USES.
//
// The object is armed only by a copy this program starts, and only
// `okc.abort`'s section starts one. Where `openkal.process` is absent no copy
// is ever started, the object can never be armed, and its destructor is
// unreachable — while still costing the program a `__cxa_atexit`, which is a
// facility of the C++ ABI rather than of openkal.
//
// Measured 2026-08-23, building this suite for `riscv64-none-elf` against
// `openkal-opensbi` — the only thing standing between the suite and a machine
// with no operating system:
//
//     ld.lld: error: undefined symbol: __cxa_atexit
//     >>> referenced by child.cpp:36 … obj/child.o:(__cxx_global_var_init)
//
// ⇒ The observation is not lost by this guard. It is already conditional on a
// copy being startable, and `okc.abort` reports it as not observed when one
// cannot be — which is the same answer, arrived at by the interface inventory
// rather than by a link failure.
#ifdef MCPP_FEATURE_PROCESS
struct after {
    bool armed = false;
    ~after() {
#ifdef MCPP_FEATURE_CORE
        if (armed) kal_stream_write(kal_stdout(), "DESTRUCTOR RAN\n", 15);
#endif
    }
};
after g_after;
#endif

// --- the errands of 0.27.4 ----------------------------------------------------

// This copy's argument `i', whole; an empty one where it has none or it is longer.
struct word_of_vector {
    char        text[1024];
    kal_uintptr len = 0;
};
word_of_vector argument([[maybe_unused]] kal_uintptr i) {
    word_of_vector w;
#ifdef MCPP_FEATURE_ENV
    const kal_intptr n = i < kal_env_arg_count() ? kal_env_arg(i, w.text, sizeof w.text) : 0;
    if (n > 0 && static_cast<kal_uintptr>(n) < sizeof w.text) w.len = static_cast<kal_uintptr>(n);
#endif
    w.text[w.len] = 0;
    return w;
}
[[maybe_unused]] kal_u64 number(const word_of_vector& w) {
    kal_u64 v = 0;
    for (kal_uintptr i = 0; i < w.len && w.text[i] >= '0' && w.text[i] <= '9'; ++i) v = v * 10 + static_cast<kal_u64>(w.text[i] - '0');
    return v;
}

#ifdef MCPP_FEATURE_FS
// The file `leaf' beneath the directory `under', found as this environment resolves
// a name: through the supplied directory that is its longest prefix.
int open_beneath(const word_of_vector& under, const char* leaf, kal_uintptr flags, kal_file& out) {
    char name[1200];
    kal_uintptr n = 0;
    for (; n < under.len; ++n) name[n] = under.text[n];
    for (kal_uintptr i = 0; leaf[i]; ++i) name[n++] = leaf[i];
    kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
    if (!locate(name, n, base, rel, rel_len)) return kal_err_not_found;
    return kal_fs_open(base, rel, rel_len, flags, &out);
}
bool holds_marker(const word_of_vector& under, const char* leaf, char marker) {
    kal_file f{};
    if (open_beneath(under, leaf, kal::fs::open::read.bits, f) != kal_ok) return false;
    char byte = 0;
    const bool read = kal_stream_read(kal::fs::stream_of(f), &byte, 1) == 1;
    kal::fs::close(f);
    return read && byte == marker;
}
int creates(const word_of_vector& under, const char* leaf) {
    kal_file f{};
    const int e = open_beneath(under, leaf, (kal::fs::open::write | kal::fs::open::create).bits, f);
    if (e == kal_ok) kal::fs::close(f);
    return e;
}
#endif

[[noreturn]] void relay_by_default() {
#if defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_FS) && defined(MCPP_FEATURE_PROCESS)
    const word_of_vector wanted = argument(2), first = argument(3), second = argument(4);
    const char* after[2] = { first.text, second.text };
    described how;
    how.after = after;
    how.after_count = second.len != 0 ? 2 : first.len != 0 ? 1 : 0;
    kal_process child{};
    int status = -1, terminated = -1;
    static constexpr errand relayed[] = { errand::look_at_names, errand::exit_with_33, errand::count_in_file };
    for (errand e : relayed)
        if (same(wanted.text, wanted.len, argument_for(e)) && start_copy_as(e, how, child) == kal_ok
            && await_copy(child, status, terminated) && terminated == 0)
            kal_exit(status);
#endif
    kal_exit(139);
}

#if defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_FS) && defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_TASK) && defined(MCPP_FEATURE_TIME)
struct bound_start {
    const char* file;
    kal_process child{};
    int         result = kal_err_io;
};
void start_it_bound(void* p) {
    auto& s = *static_cast<bound_start*>(p);
    const char* after[1] = { s.file };
    described how;
    how.after = after;
    how.after_count = 1;
    how.flags = (kal::process::null_in_flag | kal::process::null_out_flag | kal::process::null_err_flag
                 | kal::process::bound_lifetime_flag).bits;
    s.result = start_copy_as(errand::count_in_file, how, s.child);
}
[[noreturn]] void start_bound() {
    const word_of_vector name = argument(2);
    const auto size = [&]() -> kal_u64 {
        kal_node_info info = kal::fs::info_for_caller();
        return kal_fs_info(kal::fs::working(), name.text, name.len, 0, kal::fs::field::size, &info) == kal_ok ? info.size : 0;
    };
    bound_start s{ name.text };
    kal_task starter{};
    if (kal_task_start(&start_it_bound, &s, &starter) != kal_ok || kal_task_join(starter) != kal_ok) kal_exit(97);
    if (s.result == kal_err_not_found) kal_exit(relay_no_image);
    if (s.result != kal_ok) kal_exit(97);
    const kal_u64 then = size();   // the context has ended
    for (int i = 0; i < 400; ++i) {
        if (size() >= then + 3) kal_exit(96);
        kal_time_sleep(5u * 1000u * 1000u);
    }
    kal_exit(98);
}
#else
[[noreturn]] void start_bound() { kal_exit(97); }
#endif

[[noreturn]] void start_apart_and_end() {
#if defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_FS) && defined(MCPP_FEATURE_PROCESS)
    kal_job own{};
    described how;
    how.job = &own;
    how.flags = (kal::process::null_in_flag | kal::process::null_out_flag | kal::process::null_err_flag).bits;
    if (kal::process::has(kal::process::no_terminal)) how.flags |= kal::process::no_terminal_flag.bits;
    kal_process child{};
    kal_exit(start_copy_as(errand::wait_to_be_terminated, how, child) == kal_ok ? 84 : 85);
#endif
    kal_exit(85);
}

[[noreturn]] void pause_itself() {
#if defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_UNIT)
    kal_job own{};
    if (kal_process_job_enter(&own) == kal_ok) kal_exit(kal_process_job_pause(own) == kal_err_invalid ? 86 : 87);
#endif
    kal_exit(87);
}

[[noreturn]] void end_received_unit() {
#if defined(MCPP_FEATURE_CORE) && defined(MCPP_FEATURE_CONN)
    kal_conn from{};
    if (kal_conn_adopt(kal_stdin(), kal::macros::KAL_CONN_MESSAGE_M | kal::macros::KAL_CONN_HANDLES_M, &from) != kal_ok) kal_exit(89);
    char byte = 0;
    kal_handle unit{};
    kal_message m{ sizeof(kal_message), &byte, 1, &unit, 1 };
    if (kal_conn_recv(from, &m) != kal_ok || m.count != 1 || unit.kind != kal::macros::KAL_KIND_JOB_M) kal_exit(89);
    kal_exit(kal_process_job_terminate(kal_job{ unit.h }) == kal_ok ? 88 : 89);
#endif
    kal_exit(89);
}

[[noreturn]] void count_in_file() {
#if defined(MCPP_FEATURE_FS) && defined(MCPP_FEATURE_TIME)
    const word_of_vector name = argument(2), until = argument(3);
    kal_file f{};
    if (kal_fs_open(kal::fs::working(), name.text, name.len,
                    (kal::fs::open::write | kal::fs::open::create | kal::fs::open::append).bits, &f) != kal_ok) kal_exit(94);
    for (int i = 0; i < 4000; ++i) {
        kal_node_info there = kal::fs::info_for_caller();
        if (until.len != 0 && kal_fs_info(kal::fs::working(), until.text, until.len, 0, kal::fs::field::kind, &there) == kal_ok
            && there.kind != kal_node_absent) kal_exit(95);
        kal_stream_write(kal::fs::stream_of(f), ".", 1);
        kal_time_sleep(5u * 1000u * 1000u);
    }
#endif
    kal_exit(94);
}

[[noreturn]] void write_file() {
#ifdef MCPP_FEATURE_FS
    const word_of_vector name = argument(2);
    kal_dir first{}; kal_uintptr named = 0; kal_file f{};
    if (kal_fs_preopen(0, &first, nullptr, 0, &named) == kal_ok
        && kal_fs_open(first, name.text, name.len, (kal::fs::open::write | kal::fs::open::create).bits, &f) == kal_ok
        && kal_stream_write(kal::fs::stream_of(f), "kept", 4) == 4)
        kal_exit(92);
#endif
    kal_exit(93);
}

[[noreturn]] void look_at_names() {
#ifdef MCPP_FEATURE_FS
    const word_of_vector under = argument(2);
    int seen = 0;
    if (holds_marker(under, "/b/marker", 'A')) seen |= seen_grant;
    if (creates(under, "/b/made") == kal_ok)   seen |= seen_writable;
    if (holds_marker(under, "/b/inner/marker", 'C') && creates(under, "/b/inner/made") == kal_err_permission) seen |= seen_covered;
    if (holds_marker(under, "/marker", 'N'))   seen |= seen_rest;
    kal_exit(100 + seen);
#endif
    kal_exit(99);
}

[[noreturn]] void reach_program() {
#ifdef MCPP_FEATURE_PROCESS
    kal_process other{};
    if (kal_process_open_id(number(argument(2)), &other) != kal_ok) kal_exit(90);
    kal_program_info info{};
    info.self_size = sizeof info;
    // A number is given again, and a space of programs has numbers of its own: the
    // program asked for is the one that started when it did.
    const bool it = kal_process_info(other, kal::process::info::started, &info) == kal_ok && info.started_ns == number(argument(3));
    kal_exit(it ? 91 : 90);
#endif
    kal_exit(90);
}

[[noreturn]] void look_beneath() {
#if defined(MCPP_FEATURE_FS) && defined(MCPP_FEATURE_ENV)
    const word_of_vector wanted = argument(2);
    for (kal_uintptr i = 0; i < kal_fs_preopen_count(); ++i) {
        char name[1100];
        kal_uintptr len = 0;
        kal_dir d{};
        if (kal_fs_preopen(i, &d, name, sizeof name, &len) != kal_ok || len >= sizeof name || !same(name, len, wanted.text)) continue;
        const auto marker = [&](const char* at, kal_uintptr l) {
            kal_file f{};
            char is = 0;
            if (kal::fs::open_file(d, at, l, kal::fs::open::read, &f) != kal_ok) return is;
            kal_stream_read(kal::fs::stream_of(f), &is, 1);
            kal::fs::close(f);
            return is;
        };
        if (marker("marker", 6) == 0) kal_exit(99);
        kal_file f{};
        const bool made = kal::fs::open_file(d, "inner/made", 10, kal::fs::open::write | kal::fs::open::create, &f) == kal_ok;
        if (made) kal::fs::close(f);
        kal_exit(100 + (marker("inner/marker", 12) == 'D' ? 1 : 0) + (made ? 2 : 0));
    }
#endif
    kal_exit(99);
}

[[noreturn]] void reach_loopback() {
#ifdef MCPP_FEATURE_CONN
    const auto at = [](kal_u32 port) {
        kal_endpoint e{};
        e.addr[0] = 127; e.addr[3] = 1; e.addr_len = 4; e.port = port;
        return e;
    };
    const auto connects = [](const kal_endpoint& e) {
        kal_place p{}; p.size = sizeof p; p.endpoint = &e;
        kal_conn c{};
        if (kal_conn_open(0, &p, &c) != kal_ok) return false;
        kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, c.h });
        return true;
    };
    int reached = connects(at(static_cast<kal_u32>(number(argument(2))))) ? reached_outside : 0;
    kal_endpoint own = at(0);
    kal_place p{}; p.size = sizeof p; p.endpoint = &own;
    kal_listener l{};
    if (kal_conn_listen(0, &p, &l) == kal_ok) {
        kal_endpoint bound{};
        if (kal_conn_endpoint(kal_handle{ kal::macros::KAL_KIND_LISTENER_M, l.h }, kal::macros::KAL_CONN_LOCAL_M, &bound) == kal_ok
            && connects(bound))
            reached |= reached_itself;
    }
    kal_exit(100 + reached);
#endif
    kal_exit(99);
}
}  // namespace

[[noreturn]] void perform(errand e) {
    switch (e) {
        case errand::exit_with_33:
            // Clause 7.6: the first element of the vector is the name the
            // started program observes as its own, passed unaltered. The copy
            // reports which one it saw through its status, because that is the
            // only channel openkal.process defines --- and reporting it is what
            // makes the parent's observation an observation rather than an
            // assumption.
#ifdef MCPP_FEATURE_ENV
            {
                kal_uintptr len = 0;
                char sbuf[1024];
                const kal_intptr slen = kal_env_arg(0, sbuf, sizeof sbuf);
                const char* self = (slen >= 0 && static_cast<kal_uintptr>(slen) < sizeof sbuf)
                                 ? (len = static_cast<kal_uintptr>(slen), sbuf) : nullptr;
                if (!self || !same(self, len, "openkal-conformance-child")) kal_exit(36);
            }
#endif
            kal_exit(33);
        case errand::exit_after_writing:
            // The status is 34, and the parent additionally requires that this
            // program's output contain the written bytes and not the
            // destructor's: an implementation that terminated by way of a C
            // library's exit would run the destructor, and clause 7.8 says it
            // shall not.
#ifdef MCPP_FEATURE_PROCESS
            g_after.armed = true;
#endif
#ifdef MCPP_FEATURE_CORE
            kal_stream_write(kal_stdout(), "BEFORE EXIT\n", 12);
#endif
            kal_exit(34);
        case errand::abort_with_message:
            kal_abort("openkal-conformance: the message kal_abort was given\n", 52);
        case errand::end_as_requested:
            // The word is taken over, awaited for two seconds, and the copy then
            // ends as the request would have. 98: no request arrived as one ---
            // the environment ended this copy outright, or never asked. 99: the
            // operation returned although a request had arrived.
#if defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_TIME)
            if (const kal_u32* word = kal_process_stop_requested()) {
                kal_stream_write(kal_stdout(), "ARMED\n", 6);
                for (int i = 0; i < 400 && *word == 0; ++i) kal_time_sleep(5u * 1000u * 1000u);
                if (*word == 0) kal_exit(98);
                kal_process_end_as_requested();
                kal_exit(99);
            }
#endif
            kal_exit(98);
        case errand::count_requests:
            // The word is taken over and two requests are awaited, five seconds
            // in all. 40: each request changed the word and it is non-zero. 41:
            // the second request left the word as the first had (0.24's word).
            // 98: no request arrived as one.
#if defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_TIME)
            if (const kal_u32* word = kal_process_stop_requested()) {
                kal_stream_write(kal_stdout(), "ARMED\n", 6);
                for (int i = 0; i < 1000 && *word == 0; ++i) kal_time_sleep(5u * 1000u * 1000u);
                const kal_u32 first = *word;
                if (first == 0) kal_exit(98);
                for (int i = 0; i < 400 && *word == first; ++i) kal_time_sleep(5u * 1000u * 1000u);
                const kal_u32 second = *word;
                kal_exit(second != first && second != 0 ? 40 : 41);
            }
#endif
            kal_exit(98);
        case errand::wait_to_be_terminated:
#ifdef MCPP_FEATURE_TIME
            for (;;) kal_time_sleep(5u * 1000u * 1000u);
#else
            for (;;) { }
#endif
        case errand::report_grants:
            // The copy reports through its status which part disagreed: the
            // number of preopens, a name, or the directory behind a name.
#ifdef MCPP_FEATURE_FS
            {
                if (kal_fs_preopen_count() != 2) kal_exit(40);
                for (kal_uintptr i = 0; i < 2; ++i) {
                    kal_dir d{}; char name[64]; kal_uintptr nlen = 0;
                    if (kal_fs_preopen(i, &d, name, sizeof name, &nlen) != kal_ok) kal_exit(41);
                    if (!same(name, nlen, grant_names[i])) kal_exit(42);
                    kal_file f{}; char buf[8];
                    if (kal_fs_open(d, grant_marker_file, sizeof grant_marker_file - 1,
                                    kal::fs::open::read.bits, &f) != kal_ok) kal_exit(43);
                    const kal_intptr r = kal_stream_read(kal::fs::stream_of(f), buf, sizeof buf);
                    kal::fs::close(f);
                    if (r < 0 || !same(buf, static_cast<kal_uintptr>(r), grant_markers[i])) kal_exit(44);
                }
                kal_exit(0);
            }
#endif
            kal_exit(45);
        case errand::map_beyond_shortened:
            // A file of three alignments, every byte 0xA5, is mapped whole as a
            // SHARED region and shortened to 100 bytes (a private region may keep
            // what it showed, as it may for any change to its file). 50: the
            // shortening was refused. Otherwise the bytes after the new end in its
            // page are read (51 if one is not zero) and then a page wholly beyond
            // it: the copy ends with a fault, or reads zero (52), or reads what was
            // removed (55, which the specification forbids). 100 + the error: the
            // file could not be made (56: written; 57: mapped).
#if defined(MCPP_FEATURE_MAP) && defined(MCPP_FEATURE_FS)
            {
                const char name[] = "okc-conformance-map-short.tmp";
                kal_file f{};
                const auto flags = kal::fs::open::read | kal::fs::open::write
                                 | kal::fs::open::create | kal::fs::open::truncate;
                if (const int oe = kal_fs_open(kal::fs::working(), name, sizeof name - 1, flags.bits, &f); oe != kal_ok) kal_exit(100 + oe);
                const kal_uintptr size = 3 * static_cast<kal_uintptr>(kal::map::alignment);
                unsigned char block[4096];
                for (unsigned char& b : block) b = 0xA5;
                for (kal_uintptr at = 0; at < size; at += sizeof block)
                    if (kal_stream_write(kal::fs::stream_of(f), block, sizeof block) != static_cast<kal_intptr>(sizeof block)) kal_exit(56);
                void* region = nullptr;
                if (kal_map_file(f, 0, size, kal::map::shared.bits, &region) != kal_ok) kal_exit(57);
                // The region is released and the file closed before the copy
                // ends, so that the file the suite removes afterwards is held
                // by nothing.
                const auto finish = [&](int status) {
                    kal_map_release(region, size);
                    kal::fs::close(f);
                    kal_exit(status);
                };
                const int e = kal_fs_truncate(f, 100);
                if (e != kal_ok) finish(e == kal_err_permission ? 50 : 54);
                volatile const unsigned char* bytes = static_cast<const unsigned char*>(region);
                for (kal_uintptr i = 100; i < 4096; ++i) if (bytes[i] != 0) finish(51);
                const unsigned char beyond = bytes[2 * static_cast<kal_uintptr>(kal::map::alignment)];
                finish(beyond == 0 ? 52 : 55);
            }
#endif
            kal_exit(45);
        case errand::read_and_write_null:
            // The three positions hold the null device. 61: a read did not
            // report the end of input. 62, 63: a write to standard output or
            // standard error was not accepted in full. 60: all three held.
#ifdef MCPP_FEATURE_CORE
            {
                char buf[16];
                if (kal_stream_read(kal_stdin(), buf, sizeof buf) != 0) kal_exit(61);
                if (kal_stream_write(kal_stdout(), "discarded\n", 10) != 10) kal_exit(62);
                if (kal_stream_write(kal_stderr(), "discarded\n", 10) != 10) kal_exit(63);
                kal_exit(60);
            }
#endif
            kal_exit(64);
        case errand::report_resources:
#ifdef MCPP_FEATURE_ENV
            kal_exit(40 + kal_env_resources());
#endif
            kal_exit(49);
        case errand::fault: {
            // Through a pointer the compiler cannot see is null, so that the
            // write is made and not reasoned away.
            int* volatile nowhere = nullptr;
            *nowhere = 1;
            kal_exit(50);
        }
        case errand::write_in_first_grant:
#ifdef MCPP_FEATURE_FS
            {
                kal_dir d{}; kal_uintptr l = 0;
                if (kal_fs_preopen(0, &d, nullptr, 0, &l) != kal_ok) kal_exit(72);
                kal_file f{};
                static const char name[] = "okc-conformance-confined.tmp";
                const int e2 = kal::fs::open_file(d, name, sizeof name - 1,
                                                  kal::fs::open::write | kal::fs::open::create, &f);
                if (e2 == kal_err_permission) kal_exit(70);
                if (e2 == kal_ok) { kal::fs::close(f); kal_fs_remove(d, name, sizeof name - 1); kal_exit(71); }
                kal_exit(72);
            }
#endif
            kal_exit(72);
        case errand::report_given:
#ifdef MCPP_FEATURE_ENV
            {
                // What this copy was given is one variable. An environment may
                // add variables of its own to every program it starts (wine
                // adds its configuration and SystemRoot), so what is observed is
                // that the given one arrived and that no preference was written.
                char value[16];
                const kal_intptr v = kal_env_var("OKC_E", 5, value, sizeof value);
                const bool given = v == 1 && value[0] == '1';
                kal_exit(110 + kal_env_resources() + (given ? 0 : 10));
            }
#endif
            kal_exit(129);
        case errand::relay_composed:
#if defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_PROCESS)
            {
                if (char image[1024]; kal_env_image(image, sizeof image) <= 0) kal_exit(relay_no_image);
                const char* argv[2] = { "openkal-conformance-child", argument_for(errand::report_given) };
                kal_uintptr lens[2] = { 25, 0 };
                while (argv[1][lens[1]]) ++lens[1];
                const char* env[1] = { "OKC_E=1" };
                const kal_uintptr env_lens[1] = { 7 };
                int spawned = -1, status = -1, terminated = -1;
                if (start_copy_given(argv, lens, 2, env, env_lens, 1, spawned, status, terminated)
                    && spawned == kal_ok && terminated == 0)
                    kal_exit(status);
            }
#endif
            kal_exit(129);
        case errand::relay_own:
#if defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_PROCESS)
            {
                if (char image[1024]; kal_env_image(image, sizeof image) <= 0) kal_exit(relay_no_image);
                // Its own environment, composed entry by entry as a caller that
                // passes its environment on composes it (process.h).
                static char storage[65536];
                static const char* env[512];
                static kal_uintptr env_lens[512];
                kal_uintptr count = 0, used = 0;
                for (kal_uintptr i = 0; i < kal_env_var_count() && count < 512; ++i) {
                    char name[256];
                    const kal_intptr n = kal_env_var_at(i, name, sizeof name);
                    if (n <= 0 || static_cast<kal_uintptr>(n) >= sizeof name) continue;
                    const kal_intptr v = kal_env_var(name, static_cast<kal_uintptr>(n), nullptr, 0);
                    if (v < 0 || used + static_cast<kal_uintptr>(n + 1 + v) > sizeof storage) continue;
                    char* entry = storage + used;
                    for (kal_intptr k = 0; k < n; ++k) entry[k] = name[k];
                    entry[n] = '=';
                    kal_env_var(name, static_cast<kal_uintptr>(n), entry + n + 1, static_cast<kal_uintptr>(v));
                    env[count] = entry;
                    env_lens[count] = static_cast<kal_uintptr>(n + 1 + v);
                    used += env_lens[count];
                    ++count;
                }
                const char* argv[2] = { "openkal-conformance-child", argument_for(errand::report_resources) };
                kal_uintptr lens[2] = { 25, 0 };
                while (argv[1][lens[1]]) ++lens[1];
                int spawned = -1, status = -1, terminated = -1;
                if (start_copy_given(argv, lens, 2, env, env_lens, count, spawned, status, terminated)
                    && spawned == kal_ok && terminated == 0)
                    kal_exit(status);
            }
#endif
            kal_exit(139);
        case errand::count_vectors:
#ifdef MCPP_FEATURE_ENV
            {
                // The lengths are asked with no buffer, so the copy holds
                // neither vector: what it reports is what it was given.
                int status = 100;
                const kal_uintptr args = kal_env_arg_count();
                if (args == 2 + vector_count) status += 1;
                kal_uintptr named = 0;
                const kal_uintptr prefix = sizeof vector_name - 1;
                for (kal_uintptr i = 0; i < kal_env_var_count(); ++i) {
                    char name[64];
                    const kal_intptr n = kal_env_var_at(i, name, sizeof name);
                    if (n < static_cast<kal_intptr>(prefix) || static_cast<kal_uintptr>(n) >= sizeof name) continue;
                    if (!same(name, prefix, vector_name)) continue;
                    if (kal_env_var(name, static_cast<kal_uintptr>(n), nullptr, 0)
                            == static_cast<kal_intptr>(vector_value)) ++named;
                }
                if (named == vector_count) status += 2;
                for (kal_uintptr i = 2; i < args; ++i)
                    if (kal_env_arg(i, nullptr, 0) == static_cast<kal_intptr>(vector_long)) { status += 4; break; }
                kal_exit(status);
            }
#endif
            kal_exit(99);
        case errand::declare_unit:
#ifdef MCPP_FEATURE_PROCESS
            {
                kal_job unit{}; char reference[512]; kal_uintptr used = 0;
                const int e = kal_process_job_create(&unit, reference, sizeof reference, &used);
                if (e == kal_ok) kal_exit(used != 0 ? 80 : 82);
                kal_exit(e == kal_err_not_supported ? 81 : 82);
            }
#endif
            kal_exit(82);
        case errand::spin: {
            // Processor time, until something ends it: twenty seconds where
            // the time can be read, and a long count where it cannot.
            volatile kal_u64 counter = 0;
#ifdef MCPP_FEATURE_TIME
            const kal_duration until = kal_time_monotonic() + kal_duration{ 20'000'000'000 };
            while (kal_time_monotonic() < until) counter = counter + 1;
#else
            while (counter < kal_u64{ 1 } << 36) counter = counter + 1;
#endif
            kal_exit(78);
        }
        case errand::try_network:
#ifdef MCPP_FEATURE_CONN
            {
                kal_endpoint loopback{};
                loopback.addr[0] = 127;
                loopback.addr[3] = 1;
                loopback.addr_len = 4;
                loopback.port = 0;
                kal_place at{};
                at.size = sizeof at;
                at.endpoint = &loopback;
                kal_listener listening{};
                const int answered = kal_conn_listen(0, &at, &listening);
                if (answered == kal_ok) {
                    kal_close(kal_handle{ kal::macros::KAL_KIND_LISTENER_M, listening.h });
                    kal_exit(81);
                }
                // Which of the addresses it is refused, for whoever reads this: at any, at the loopback of the newer family, and once more.
                const auto once_more = [&](kal_uintptr length, kal_u8 first, kal_u8 last) {
                    kal_endpoint other{};
                    other.addr_len = static_cast<kal_u32>(length);
                    other.addr[0] = first;
                    other.addr[length - 1] = last;
                    at.endpoint = &other;
                    const int e = kal_conn_listen(0, &at, &listening);
                    if (e == kal_ok) kal_close(kal_handle{ kal::macros::KAL_KIND_LISTENER_M, listening.h });
                    return static_cast<kal_uintptr>(e);
                };
                okc::claim("what a copy is answered that listens at the loopback, at any address, at ::1, and at the loopback again",
                           static_cast<kal_uintptr>(answered) << 12 | once_more(4, 0, 0) << 8 | once_more(16, 0, 1) << 4 | once_more(4, 127, 1));
                kal_exit(80);
            }
#endif
            kal_exit(82);
        case errand::relay_by_default:   relay_by_default();
        case errand::start_bound:        start_bound();
        case errand::start_apart_and_end: start_apart_and_end();
        case errand::pause_itself:       pause_itself();
        case errand::end_received_unit:  end_received_unit();
        case errand::count_in_file:      count_in_file();
        case errand::write_file:         write_file();
        case errand::look_at_names:      look_at_names();
        case errand::reach_program:      reach_program();
        case errand::look_beneath:       look_beneath();
        case errand::reach_loopback:     reach_loopback();
        case errand::hold_memory:
        case errand::grow_memory:
            // Memory written through, so that every environment charges it ---
            // one that charges what is resident sees it as one that charges
            // what is committed does. 47: the memory could not be obtained.
#ifdef MCPP_FEATURE_TIME
            {
                constexpr kal_uintptr step = kal_uintptr{8} << 20;
                const int steps = e == errand::hold_memory ? 4 : 64;
                for (int i = 0; i < steps; ++i) {
                    auto* p = static_cast<volatile unsigned char*>(kal_alloc(step, 4096));
                    // Refused: an environment that holds a limit by refusing
                    // allocations ends the unit next, and the copy waits for it.
                    if (!p && e == errand::grow_memory) break;
                    if (!p) kal_exit(47);
                    for (kal_uintptr at = 0; at < step; at += 4096) p[at] = static_cast<unsigned char>(at >> 12 | 1);
                    if (e == errand::grow_memory) kal_time_sleep(20u * 1000u * 1000u);
                }
                for (int i = 0; i < 4000; ++i) kal_time_sleep(5u * 1000u * 1000u);
                kal_exit(77);
            }
#endif
            kal_exit(45);
        case errand::report_no_preopens:
#ifdef MCPP_FEATURE_FS
            kal_exit(kal_fs_preopen_count() == 0 ? 0 : 46);
#endif
            kal_exit(45);
        case errand::none:
            break;
    }
    kal_exit(35);
}

// --- where this program is ---------------------------------------------------

#if defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_FS)

namespace {

bool is_separator(char c) { return c == '/' || c == '\\'; }

// Whether `name' is a prefix of `whole' that ends at a component boundary.
// A supplied directory whose own name ends in a separator --- a volume, on an
// environment that names volumes --- matches without requiring another.
bool prefix_at_boundary(const char* name, kal_uintptr nlen,
                        const char* whole, kal_uintptr wlen) {
    if (nlen == 0 || nlen > wlen) return false;
    for (kal_uintptr i = 0; i < nlen; ++i) if (name[i] != whole[i]) return false;
    if (is_separator(name[nlen - 1])) return true;
    return nlen == wlen || is_separator(whole[nlen]);
}

}  // namespace

bool locate(const char* name, kal_uintptr len, kal_dir& base, const char*& relative, kal_uintptr& relative_len) {
    kal_uintptr best_len = 0;
    bool found = false;
    for (kal_uintptr i = 0; i < kal_fs_preopen_count(); ++i) {
        kal_dir d{}; char supplied[1024]; kal_uintptr nlen = 0;
        if (kal_fs_preopen(i, &d, supplied, sizeof supplied, &nlen) != kal_ok) continue;
        if (nlen >= sizeof supplied) continue;
        if (!prefix_at_boundary(supplied, nlen, name, len)) continue;
        if (!found || nlen > best_len) { found = true; base = d; best_len = nlen; }
    }
    if (!found) return false;
    while (best_len < len && is_separator(name[best_len])) ++best_len;
    relative = name + best_len;
    relative_len = len - best_len;
    return relative_len > 0;
}

bool locate_self(kal_dir& base, const char*& relative, kal_uintptr& relative_len) {
    kal_uintptr len = 0;
    static char a0[1024];
    const kal_intptr a0len = kal_env_arg(0, a0, sizeof a0);
    const char* argv0 = (a0len >= 0 && static_cast<kal_uintptr>(a0len) < sizeof a0)
                      ? (len = static_cast<kal_uintptr>(a0len), a0) : nullptr;
    if (!argv0 || len == 0) return false;

    // A copy is started with a bare name as its first element, which locates
    // nothing; the image's name, as the environment resolved it, locates the
    // copy that starts another copy (0.26.1, `relay_composed', `relay_own').
    bool bare = true;
    for (kal_uintptr i = 0; i < len; ++i) if (is_separator(argv0[i])) { bare = false; break; }
    if (bare) {
        static char image[1024];
        const kal_intptr ilen = kal_env_image(image, sizeof image);
        if (ilen > 0 && static_cast<kal_uintptr>(ilen) < sizeof image) {
            argv0 = image;
            len = static_cast<kal_uintptr>(ilen);
        }
    }

    if (locate(argv0, len, base, relative, relative_len)) return true;
    // No supplied directory names it, so the name is already relative to the
    // directory the program was started in --- which is the first directory the
    // environment supplied.
    base = kal::fs::working();
    relative = argv0; relative_len = len;
    return relative_len > 0;
}

#else

bool locate(const char*, kal_uintptr, kal_dir&, const char*&, kal_uintptr&) { return false; }
bool locate_self(kal_dir&, const char*&, kal_uintptr&) { return false; }

#endif

// --- starting a copy ---------------------------------------------------------

#if defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_FS) && defined(MCPP_FEATURE_PROCESS)

bool start_copy_running(const char* first_element, const char* errand_argument,
                        kal_process& out, kal_stream says) {
    kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
    if (!locate_self(base, rel, rel_len)) return false;

    const char* argv[2] = { first_element, errand_argument };
    kal_uintptr lens[2];
    for (int i = 0; i < 2; ++i) { kal_uintptr n = 0; while (argv[i][n]) ++n; lens[i] = n; }

    // The copy runs where the suite runs, not where the suite's program is: a
    // copy that writes a file writes it beside the suite's own, and the
    // directory a name resolves against may be a volume's root, which the
    // suite's user need not be able to write (a program named by its full path
    // resolves against the volume that holds it).
    const kal_spawn_streams streams{ 0, says, 0 };
    const kal_spawn         how{ base, kal::fs::working(), nullptr, nullptr, 0, 0 };
    return kal_process_spawn(&how, rel, rel_len, argv, lens, 2, nullptr, nullptr, 0,
                             &streams, &out) == kal_ok;
}
bool start_copy_running(const char* first_element, const char* errand_argument, kal_process& out) {
    return start_copy_running(first_element, errand_argument, out, kal_stream{});
}

bool start_copy_armed(const char* errand_argument, kal_process& out) {
    kal_stream mine{}, theirs{};
    if (!kal::process::has(kal::process::pipes) || kal_process_pipe(&mine, &theirs) != kal_ok) {
        const bool started = start_copy_running("openkal-conformance-child", errand_argument, out);
#ifdef MCPP_FEATURE_TIME
        kal_time_sleep(300u * 1000u * 1000u);
#endif
        return started;
    }
    const bool started = start_copy_running("openkal-conformance-child", errand_argument, out, theirs);
    kal::process::close_pipe(theirs);
    char said[6];
    for (kal_uintptr n = 0; started && n < sizeof said;) {
        const kal_intptr r = kal_stream_read(mine, said + n, sizeof said - n);
        if (r <= 0) break;
        n += static_cast<kal_uintptr>(r);
    }
    kal::process::close_pipe(mine);
    return started;
}

bool start_copy(const char* first_element, const char* errand_argument,
                int& status, int& terminated) {
    kal_process child{};
    if (!start_copy_running(first_element, errand_argument, child)) return false;
    const int e = kal_process_wait(child, &status, &terminated);
    kal::process::close(child);
    return e == kal_ok;
}

bool start_copy_in_unit(const char* errand_argument, kal_job& unit, kal_process& out) {
    kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
    if (!locate_self(base, rel, rel_len)) return false;
    const char* argv[2] = { "openkal-conformance-child", errand_argument };
    kal_uintptr lens[2];
    for (int i = 0; i < 2; ++i) { kal_uintptr n = 0; while (argv[i][n]) ++n; lens[i] = n; }
    const kal_spawn_streams streams{ 0, 0, 0 };
    const kal_spawn         how{ base, kal::fs::working(), &unit, nullptr, 0, 0 };
    return kal_process_spawn(&how, rel, rel_len, argv, lens, 2, nullptr, nullptr, 0,
                             &streams, &out) == kal_ok;
}

bool start_copy_granting(const char* errand_argument, const kal_preopen* grants,
                         kal_uintptr count, int& status, int& terminated) {
    kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
    if (!locate_self(base, rel, rel_len)) return false;

    const char* argv[2] = { "openkal-conformance-child", errand_argument };
    kal_uintptr lens[2];
    for (int i = 0; i < 2; ++i) { kal_uintptr n = 0; while (argv[i][n]) ++n; lens[i] = n; }

    const kal_spawn_streams streams{ 0, 0, 0 };
    const kal_spawn         how{ base, base, nullptr, grants, count, 0 };
    kal_process child{};
    if (kal_process_spawn(&how, rel, rel_len, argv, lens, 2, nullptr, nullptr, 0,
                          &streams, &child) != kal_ok)
        return false;
    const int e = kal_process_wait(child, &status, &terminated);
    kal::process::close(child);
    return e == kal_ok;
}

bool start_copy_granting_with(const char* errand_argument, const kal_preopen* grants,
                              kal_uintptr count, kal_uintptr flags, const kal_spawn_streams& streams,
                              int& spawned, int& status, int& terminated) {
    kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
    if (!locate_self(base, rel, rel_len)) return false;
    const char* argv[2] = { "openkal-conformance-child", errand_argument };
    kal_uintptr lens[2];
    for (int i = 0; i < 2; ++i) { kal_uintptr n = 0; while (argv[i][n]) ++n; lens[i] = n; }
    const kal_spawn how{ base, base, nullptr, grants, count, flags };
    kal_process child{};
    spawned = kal_process_spawn(&how, rel, rel_len, argv, lens, 2, nullptr, nullptr, 0,
                                &streams, &child);
    if (spawned != kal_ok) return true;
    const int e = kal_process_wait(child, &status, &terminated);
    kal::process::close(child);
    return e == kal_ok;
}

bool start_copy_given(const char** argv, const kal_uintptr* lens, kal_uintptr count,
                      const char** env, const kal_uintptr* env_lens, kal_uintptr env_count,
                      int& spawned, int& status, int& terminated) {
    kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
    if (!locate_self(base, rel, rel_len)) return false;
    const kal_spawn_streams streams{ 0, 0, 0 };
    const kal_spawn         how{ base, kal::fs::working(), nullptr, nullptr, 0, 0 };
    kal_process child{};
    spawned = kal_process_spawn(&how, rel, rel_len, argv, lens, count, env, env_lens, env_count,
                                &streams, &child);
    if (spawned != kal_ok) return true;
    const int e = kal_process_wait(child, &status, &terminated);
    kal::process::close(child);
    return e == kal_ok;
}

bool start_copy_with(const char* errand_argument, kal_uintptr flags,
                     const kal_spawn_streams& streams, int& spawned,
                     int& status, int& terminated) {
    kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
    if (!locate_self(base, rel, rel_len)) return false;
    const char* argv[2] = { "openkal-conformance-child", errand_argument };
    kal_uintptr lens[2];
    for (int i = 0; i < 2; ++i) { kal_uintptr n = 0; while (argv[i][n]) ++n; lens[i] = n; }
    const kal_spawn how{ base, kal::fs::working(), nullptr, nullptr, 0, flags };
    kal_process child{};
    spawned = kal_process_spawn(&how, rel, rel_len, argv, lens, 2, nullptr, nullptr, 0,
                                &streams, &child);
    if (spawned != kal_ok) return true;
    const int e = kal_process_wait(child, &status, &terminated);
    kal::process::close(child);
    return e == kal_ok;
}

bool start_copy_in_unit_with(const char* errand_argument, kal_job& unit, kal_uintptr flags,
                             const kal_spawn_streams& streams, int& spawned,
                             int& status, int& terminated) {
    kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
    if (!locate_self(base, rel, rel_len)) return false;
    const char* argv[2] = { "openkal-conformance-child", errand_argument };
    kal_uintptr lens[2];
    for (int i = 0; i < 2; ++i) { kal_uintptr n = 0; while (argv[i][n]) ++n; lens[i] = n; }
    const kal_spawn how{ base, kal::fs::working(), &unit, nullptr, 0, flags };
    kal_process child{};
    spawned = kal_process_spawn(&how, rel, rel_len, argv, lens, 2, nullptr, nullptr, 0,
                                &streams, &child);
    if (spawned != kal_ok) return true;
    const int e = kal_process_wait(child, &status, &terminated);
    kal::process::close(child);
    return e == kal_ok;
}

int start_copy_as(errand e, const described& how, kal_process& out) {
    kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
    if (!locate_self(base, rel, rel_len)) return kal_err_not_found;
    const char* argv[8] = { "openkal-conformance-child", argument_for(e) };
    kal_uintptr lens[8], count = 2;
    for (kal_uintptr i = 0; i < how.after_count && count < 8; ++i) argv[count++] = how.after[i];
    for (kal_uintptr i = 0; i < count; ++i) { lens[i] = 0; while (argv[i][lens[i]]) ++lens[i]; }
    const kal_dir work = how.work.h != 0 ? how.work : kal::fs::working();
    const kal_spawn start{ base, work, how.job, how.grants, how.grant_count, how.flags };
    return kal_process_spawn(&start, rel, rel_len, argv, lens, count, nullptr, nullptr, 0, &how.streams, &out);
}

bool await_copy(kal_process& child, int& status, int& terminated) {
    const int e = kal_process_wait(child, &status, &terminated);
    kal::process::close(child);
    return e == kal_ok;
}

#else

int start_copy_as(errand, const described&, kal_process&) { return kal_err_not_found; }
bool await_copy(kal_process&, int&, int&) { return false; }
bool start_copy_in_unit_with(const char*, kal_job&, kal_uintptr, const kal_spawn_streams&,
                             int&, int&, int&) { return false; }
bool start_copy(const char*, const char*, int&, int&) { return false; }
bool start_copy_running(const char*, const char*, kal_process&) { return false; }
bool start_copy_armed(const char*, kal_process&) { return false; }
bool start_copy_in_unit(const char*, kal_job&, kal_process&) { return false; }
bool start_copy_granting(const char*, const kal_preopen*, kal_uintptr, int&, int&) { return false; }
bool start_copy_with(const char*, kal_uintptr, const kal_spawn_streams&, int&, int&, int&) { return false; }
bool start_copy_given(const char**, const kal_uintptr*, kal_uintptr, const char**,
                      const kal_uintptr*, kal_uintptr, int&, int&, int&) { return false; }
bool start_copy_granting_with(const char*, const kal_preopen*, kal_uintptr, kal_uintptr,
                              const kal_spawn_streams&, int&, int&, int&) { return false; }

#endif

}  // namespace okc
