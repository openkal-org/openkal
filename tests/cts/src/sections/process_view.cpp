module okc.process;

import openkal.version;
import openkal.macros;
import openkal.types;
import openkal.process;
import openkal.stream;
import openkal.conn;
import openkal.fs;
import openkal.env;
import okc.report;
import okc.spec;
import okc.child;

// WHAT A STARTED PROGRAM IS SHOWN (0.27.4, clauses 7.27 to 7.29). A copy given its
// grants starts another with the directories the environment supplies, and that one
// looks: it found nothing through a grant, so what it sees is what any program
// that opens files by itself sees.
namespace okc::process {
#if defined(MCPP_FEATURE_PROCESS) && defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_FS)
namespace {

constexpr kal_uintptr quiet = (kal::process::null_in_flag | kal::process::null_out_flag | kal::process::null_err_flag).bits;

kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }

bool put_marker(kal_dir d, char marker) {
    kal_file f{};
    if (kal::fs::open_file(d, "marker", 6, kal::fs::open::write | kal::fs::open::create | kal::fs::open::truncate, &f) != kal_ok) return false;
    const bool written = kal_stream_write(kal::fs::stream_of(f), &marker, 1) == 1;
    kal::fs::close(f);
    return written;
}
char marker_of(kal_dir d) {
    kal_file f{};
    char marker = 0;
    if (kal::fs::open_file(d, "marker", 6, kal::fs::open::read, &f) != kal_ok) return 0;
    kal_stream_read(kal::fs::stream_of(f), &marker, 1);
    kal::fs::close(f);
    return marker;
}
bool there(kal_dir d, const char* name) {
    kal_node_info info = kal::fs::info_for_caller();
    return kal_fs_info(d, name, length(name), 0, kal::fs::field::kind, &info) == kal_ok && info.kind != kal_node_absent;
}

// A directory made for the observation, and its name.
struct made_dir {
    kal_dir d{};
    char    name[1100];
    kal_uintptr len = 0;

    // The directory everything is beneath, where the environment has one.
    bool top() {
        for (kal_uintptr i = 0; i < kal_fs_preopen_count(); ++i) {
            kal_dir from{};
            if (kal_fs_preopen(i, &from, name, sizeof name, &len) == kal_ok && len == 1 && name[0] == '/')
                return kal_fs_open_dir(from, ".", 1, &d) == kal_ok;
        }
        len = 0;
        return false;
    }
    bool make(kal_dir in, const char* leaf) {
        kal_fs_mkdir(in, leaf, length(leaf));
        if (kal_fs_open_dir(in, leaf, length(leaf), &d) != kal_ok) return false;
        const kal_intptr n = kal_fs_resolved_name(in, leaf, length(leaf), name, sizeof name - 64);
        len = n > 0 && static_cast<kal_uintptr>(n) < sizeof name - 64 ? static_cast<kal_uintptr>(n) : 0;
        name[len] = 0;
        return true;
    }
    ~made_dir() { if (d.h != 0) kal::fs::close(d); }
};
struct name_beneath {
    char        text[1200];
    kal_uintptr len = 0;
    name_beneath(const made_dir& d, const char* rest) {
        if (d.len > 1) for (; len < d.len; ++len) text[len] = d.name[len];   // the top's name is its separator
        for (kal_uintptr i = 0; rest[i]; ++i) text[len++] = rest[i];
        text[len] = 0;
    }
};

// The directory this program is in, which a copy needs among its grants to start
// another copy.
struct program_dir : made_dir {
    program_dir() {
        kal_dir base{}; const char* rel = nullptr; kal_uintptr rel_len = 0;
        if (!locate_self(base, rel, rel_len)) return;
        while (rel_len > 0 && rel[rel_len - 1] != '/' && rel[rel_len - 1] != '\\') --rel_len;
        const char* in = rel_len > 1 ? rel : ".";
        const kal_uintptr in_len = rel_len > 1 ? rel_len - 1 : 1;
        if (kal_fs_open_dir(base, in, in_len, &d) != kal_ok) return;
        const kal_intptr n = kal_fs_resolved_name(base, in, in_len, name, sizeof name);
        len = n > 0 && static_cast<kal_uintptr>(n) < sizeof name ? static_cast<kal_uintptr>(n) : 0;
    }
};

// WHAT THIS PROGRAM NEEDS TO START AT ALL, WHERE NOTHING BUT ITS GRANTS IS FOUND: its own
// directory, and the environment's for one that is linked to libraries. The latter
// are the directories at the top, without those that hold the observation's own or
// that the environment gives a confined program itself. A program whose loader or
// libraries are elsewhere does not start, and the observation says so.
struct needed {
    static constexpr kal_uintptr room = 32;
    kal_preopen at[room + 4];
    char        name[room][64];
    kal_uintptr count = 0;

    needed(const made_dir& program, const char* hidden) {
        kal_dir top{};
        bool has_top = false;
        for (kal_uintptr i = 0; i < kal_fs_preopen_count() && !has_top; ++i) {
            char n[2]; kal_uintptr len = 0;
            has_top = kal_fs_preopen(i, &top, n, sizeof n, &len) == kal_ok && len == 1 && n[0] == '/';
        }
        kal_uintptr iter = 0;
        if (has_top && kal_fs_list_begin(top, &iter) == kal_ok) while (iter != 0) {
            char* const n = name[count];
            kal_uintptr len = 0; int k = 0;
            if (kal_fs_list_next(top, &iter, n + 1, 62, &len, &k) != kal_ok || len == 0) break;
            if (len > 62 || count + 1 == room) continue;
            n[0] = '/';
            n[len + 1] = 0;
            const auto above = [&](const char* path) {
                for (kal_uintptr i = 0; i <= len; ++i) if (path[i] != n[i]) return false;
                return path[len + 1] == 0 || path[len + 1] == '/';
            };
            if (above(program.name) || above(hidden) || above("/proc") || above("/dev") || above("/sys")) continue;
            kal_dir d{};
            if (kal_fs_open_dir(top, n + 1, len, &d) == kal_ok) at[count++] = kal_preopen{ d, n, len + 1 };
        }
        at[count] = kal_preopen{ program.d, program.name, program.len };
    }
    // Adds one after the program's own.
    void then(const kal_preopen& g) { at[count + 1 + added++] = g; }
    kal_uintptr all() const { return count + 1 + added; }
    ~needed() { for (kal_uintptr i = 0; i < count; ++i) if (at[i].name[1] != 0) kal::fs::close(at[i].dir); }
    kal_uintptr added = 0;
};
constexpr const char* kCannotStart = "this program, as it was built, needs files to start that are in no grant of this observation";

constexpr const char* kRoot = "okc-conformance-names.dir";

void remove_all(kal_dir here, made_dir& root, made_dir& a, made_dir& b, made_dir& c) {
    made_dir* const all[] = { &root, &a, &b, &c };
    for (made_dir* d : all) {
        if (d->d.h == 0) continue;
        kal_fs_remove(d->d, "marker", 6);
        kal_fs_remove(d->d, "made", 4);
        if (d == &a) kal_fs_remove(d->d, "inner", 5);
    }
    if (root.d.h != 0) for (int i = 1; i < 4; ++i) {
        if (all[i]->d.h != 0) { kal::fs::close(all[i]->d); all[i]->d = kal_dir{}; }
        const char leaf = static_cast<char>('a' + i - 1);
        kal_fs_remove(root.d, &leaf, 1);
    }
    if (root.d.h != 0) { kal::fs::close(root.d); root.d = kal_dir{}; }
    kal_fs_remove(here, kRoot, length(kRoot));
}

// Who looks: any program, which opens files by itself; one held to its grants; or one that asks
// this interface, whose preopens are its grants and the directory everything is beneath.
// `rooted': any program, under a top of its own that nothing holds it to (0.27.7).
enum class looks { any, confined, asking, rooted };

// Every directory of `name' beneath `top'.
void directories(kal_dir top, const char* name, kal_uintptr len) {
    for (kal_uintptr n = 1; n <= len; ++n) if (n > 1 && (n == len || name[n] == '/')) kal_fs_mkdir(top, name + 1, n - 1);
}
void remove_beneath(kal_dir in, const char* leaf, int depth = 0) {
    kal_dir d{};
    if (depth < 16 && kal_fs_open_dir(in, leaf, length(leaf), &d) == kal_ok) {
        // Once more until nothing is listed: a listing need not have what changes while it goes on.
        for (bool more = true; more;) {
            more = false;
            kal_uintptr iter = 0;
            if (kal_fs_list_begin(d, &iter) != kal_ok) break;
            while (iter != 0) {
                char name[256];
                kal_uintptr len = 0;
                int kind_ = 0;
                if (kal_fs_list_next(d, &iter, name, sizeof name - 1, &len, &kind_) != kal_ok || len == 0 || len >= sizeof name) break;
                name[len] = 0;
                remove_beneath(d, name, depth + 1);
                more = more || !there(d, name);
            }
        }
        kal::fs::close(d);
    }
    kal_fs_remove(in, leaf, length(leaf));
}
constexpr const char* kTop = "okc-conformance-top.dir";

// N holds the marker `N' and three directories: `a', shown at N/b; `b', whose
// marker the caller goes on reading; and `c', shown read-only at N/b/inner, beneath
// the first.
void names(looks who) {
    const kal_dir here = kal::fs::working();
    const bool confined = who == looks::confined, rooted = who == looks::rooted;
    const bool all_given = confined || rooted;     // nothing is found but the grants
    const char* what = rooted ? "under a top of its own a program finds its grants and nothing else, though nothing holds it to them"
                     : confined ? "a confined program finds its grants at their names, with their rights, and nothing else"
                     : who == looks::any
                                ? "each grant is found at its name, with its rights, and the rest as before"
                                : "a directory granted where it is found already changes nothing, and gives a program that asks the rest";
    made_dir root, a, b, c, inner;
    kal_dir_rights read_only{};
    read_only.self_size = sizeof read_only;
    read_only.flags = kal::fs::dir_read_only.bits;
    kal_dir shown{};
    const program_dir program;
    if (!root.make(here, kRoot) || !a.make(root.d, "a") || !b.make(root.d, "b") || !c.make(root.d, "c") || !inner.make(a.d, "inner")
        || !put_marker(root.d, 'N') || !put_marker(a.d, 'A') || !put_marker(b.d, 'B') || !put_marker(c.d, 'C')
        || root.len == 0 || program.len == 0 || kal_fs_dir_attenuate(c.d, &read_only, &shown) != kal_ok) {
        unobserved(kind::behaviour, what, "the directories could not be made, named and attenuated");
        remove_all(here, root, a, b, c);
        return;
    }
    const name_beneath at_b(root, "/b"), at_inner(root, "/b/inner");
    needed grants(program, root.name);
    // Its own top has a directory at the name of each grant, as any directory beneath another grant (rule 2).
    made_dir own_top;
    if (rooted) {
        kal_fs_mkdir(here, kTop, length(kTop));
        if (kal_fs_open_dir(here, kTop, length(kTop), &own_top.d) != kal_ok) {
            unobserved(kind::behaviour, what, "the directory for it could not be made");
            remove_all(here, root, a, b, c);
            return;
        }
        for (kal_uintptr i = 0; i <= grants.count; ++i) directories(own_top.d, grants.at[i].name, grants.at[i].len);
        directories(own_top.d, at_b.text, at_b.len);
        directories(own_top.d, "/proc", 5);    // where the environment shows what a program needs to run (rule 5)
        directories(own_top.d, "/dev", 4);
        for (kal_uintptr i = grants.count + 1; i > 0; --i) grants.at[i] = grants.at[i - 1];
        grants.at[0] = kal_preopen{ own_top.d, "/", 1 };
        ++grants.count;
    }
    grants.then({ a.d, at_b.text, at_b.len });
    grants.then({ shown, at_inner.text, at_inner.len });
    made_dir top;
    if (who == looks::asking) {
        if (!top.top()) {
            unobserved(kind::behaviour, what, "the environment gives this program no directory of which everything is beneath");
            remove_all(here, root, a, b, c);
            return;
        }
        grants.then({ top.d, top.name, top.len });
    }
    // Where this program's own directory holds N, as beneath a temporary one, that grant shows it.
    bool beside = root.len > program.len;
    for (kal_uintptr i = 0; beside && i < program.len; ++i) beside = root.name[i] == program.name[i];
    beside = beside && (root.name[program.len] == '/' || root.name[program.len] == '\\');
    const char* after[2] = { argument_for(errand::look_at_names), root.name };
    described how;
    how.after = after + (who == looks::asking ? 1 : 0);
    how.after_count = who == looks::asking ? 1 : 2;
    how.work = a.d;      // the program starts in a directory its grants hold
    how.grants = grants.at + (all_given ? 0 : grants.count);   // the rest is found without them
    how.grant_count = grants.all() - (all_given ? 0 : grants.count);
    // The copy starts another. Where this suite is an image, that is one the copy cannot start by its loader, which no grant holds: the
    // environment runs it then (clause 7.29).
    how.flags = quiet | kal::process::grant_names_flag.bits | (confined ? kal::process::confine_flag.bits : 0)
              | (kal::process::has(kal::process::starts_images) ? kal::process::starts_images_flag.bits : 0);
    kal_process child{};
    int status = -1, terminated = -1;
    const int started = start_copy_as(who == looks::asking ? errand::look_at_names : errand::relay_by_default, how, child);
    if (started == kal_ok) await_copy(child, status, terminated);
    if (started == kal_err_not_supported) {
        unobserved(kind::behaviour, what, "the environment shows no directory at another name where this program runs");
    } else if (all_given && started == kal_err_not_found) {
        unobserved(kind::behaviour, what, kCannotStart);
    } else {
        const int all = seen_grant + seen_writable + seen_covered + (all_given && !beside ? 0 : seen_rest);
        claim("what the copy saw", static_cast<kal_uintptr>(status));
        observe(kind::behaviour, started == kal_ok && terminated == 0 && status == 100 + all, what);
        observe(kind::behaviour, marker_of(b.d) == 'B' && there(a.d, "made") && !there(b.d, "made"),
                "what it writes there is in the directory granted, and the caller finds its own names unchanged");
    }
    kal_close(kal_handle{ kal::macros::KAL_KIND_DIR_M, shown.h });
    kal::fs::close(inner.d);
    inner.d = kal_dir{};
    remove_all(here, root, a, b, c);
    if (rooted) remove_beneath(here, kTop);
}

void another_top_is_refused() {
    const program_dir program;
    if (program.len <= 1) return;
    const kal_preopen top[1] = { { program.d, "/", 1 } };
    described how;
    how.grants = top;
    how.grant_count = 1;
    how.flags = quiet | kal::process::grant_names_flag.bits;
    kal_process child{};
    observe(kind::behaviour, start_copy_as(errand::exit_with_33, how, child) == kal_err_not_supported,
            "another directory at the top where the environment gives a program none is refused, not ignored");
}

void refused_names() {
    const program_dir program;
    if (program.len == 0) return;
    kal_process child{};
    described how;
    const kal_preopen relative[1] = { { program.d, "okc-conformance-relative", 24 } };
    how.grants = relative;
    how.grant_count = 1;
    how.flags = quiet | kal::process::grant_names_flag.bits;
    observe(kind::behaviour, start_copy_as(errand::exit_with_33, how, child) == kal_err_invalid, "a grant whose name is not absolute is refused");
    made_dir here;
    const char dot[] = ".";
    if (!here.make(kal::fs::working(), dot) || here.len == 0) return;
    const name_beneath absent(here, "/okc-conformance-absent.dir");
    const kal_preopen nowhere[1] = { { program.d, absent.text, absent.len } };
    how.grants = nowhere;
    const int e = start_copy_as(errand::exit_with_33, how, child);
    observe(kind::behaviour, e == kal_err_not_found || e == kal_err_not_supported, "a name at which there is no directory is kal_err_not_found");
}

// A program outside, which a confined one is given the identifier of.
void programs() {
    static constexpr const char* what = "a confined program does not reach a program outside its start";
    const program_dir program;
    kal_process outside{};
    described quietly;
    quietly.flags = quiet;
    if (program.len == 0 || start_copy_as(errand::wait_to_be_terminated, quietly, outside) != kal_ok) {
        unobserved(kind::behaviour, what, "a copy of this program could not be started");
        return;
    }
    kal_program_info info{};
    info.self_size = sizeof info;
    kal_process_info(outside, kal::process::info::id | kal::process::info::started, &info);
    char id[24], started[24];
    const auto decimal = [](kal_u64 v, char* out) {
        char rev[24]; int n = 0;
        do { rev[n++] = static_cast<char>('0' + v % 10); v /= 10; } while (v != 0);
        for (int i = 0; i < n; ++i) out[i] = rev[n - 1 - i];
        out[n] = 0;
    };
    decimal(info.id, id);
    decimal(info.started_ns, started);
    const char* after[2] = { id, started };
    const needed grants(program, program.name);
    described how;
    how.after = after;
    how.after_count = 2;
    how.flags = quiet;
    int status = -1, terminated = -1;
    kal_process child{};
    if (start_copy_as(errand::reach_program, how, child) == kal_ok && await_copy(child, status, terminated))
        observe(kind::behaviour, terminated == 0 && status == 91, "one that is not confined reaches it by its identifier");
    how.work = program.d;
    how.grants = grants.at;
    how.grant_count = grants.all();
    // With grants at their names, or without where the environment shows none (0.27.8).
    how.flags |= kal::process::confine_flag.bits;
    if (kal::process::has(kal::process::grant_names)) how.flags |= kal::process::grant_names_flag.bits;
    const int e = start_copy_as(errand::reach_program, how, child);
    if (e == kal_err_not_supported)
        unobserved(kind::behaviour, what, "the environment confines no program where this one runs");
    else if (e == kal_err_not_found)
        unobserved(kind::behaviour, what, kCannotStart);
    else
        observe(kind::behaviour, e == kal_ok && await_copy(child, status, terminated) && terminated == 0 && status == 90, what);
    kal_process_terminate(outside);
    await_copy(outside, status, terminated);
}

// A directory `a' with `inner' in it. Granted by itself, a program finds `inner' in it. What it finds where another grant is at the name of
// `inner' is that one, or nothing: by the preopen of `a', a program that asks this interface; and by its own path, any.
void parts(bool covers) {
    const char* what = covers ? "what a grant's name covers is not found by a confined program"
                              : "a part that is only read, of a directory that is written, is only read by a confined program";
#if defined(MCPP_FEATURE_LENT)
    unobserved(kind::behaviour, what, "a program whose process is lent takes over no grants (clause 10.2)");
    return;
#endif
    const kal_dir here = kal::fs::working();
    const program_dir program;
    made_dir root, a, b, c, inner;
    kal_dir_rights read_only{};
    read_only.self_size = sizeof read_only;
    read_only.flags = kal::fs::dir_read_only.bits;
    kal_dir first{}, second{}, itself{};
    if (program.len == 0 || kal_fs_dir_attenuate(program.d, &read_only, &itself) != kal_ok || !root.make(here, kRoot) || !a.make(root.d, "a") || !b.make(root.d, "b") || !c.make(root.d, "c") || !inner.make(a.d, "inner")
        || !put_marker(a.d, 'A') || !put_marker(c.d, 'C') || !put_marker(inner.d, 'D') || a.len == 0 || inner.len == 0
        || kal_fs_dir_attenuate(a.d, &read_only, &first) != kal_ok || kal_fs_dir_attenuate(covers ? c.d : inner.d, &read_only, &second) != kal_ok) {
        unobserved(kind::behaviour, what, "the directories could not be made, named and attenuated");
    } else {
        const char* after[1] = { a.name };
        described how;
        how.after = after;
        how.after_count = 1;
        how.flags = quiet | kal::process::confine_flag.bits | (kal::process::has(kal::process::grant_names) ? kal::process::grant_names_flag.bits : 0);
        how.work = program.d;
        kal_process child{};
        int status = -1, terminated = -1;
        const auto looks = [&](bool with) {
            needed grants(program, root.name);
            // Where this program's directory holds the observation's own, it is no other way to write there.
            grants.at[grants.count].dir = itself;
            grants.then({ covers ? first : a.d, a.name, a.len });
            if (with) grants.then({ second, inner.name, inner.len });
            how.grants = grants.at;
            how.grant_count = grants.all();
            status = terminated = -1;
            const int e = start_copy_as(errand::look_beneath, how, child);
            if (e == kal_ok) await_copy(child, status, terminated);
            return e;
        };
        const int alone = looks(false);
        const int found = status;
        if (alone == kal_err_not_supported || alone == kal_err_not_found) unobserved(kind::behaviour, what, kCannotStart);
        else if (const int e = looks(true); e == kal_err_not_supported) unobserved(kind::behaviour, what, "such a start is refused, as one that cannot be held is to be");
        else {
            claim("what it finds without and with the second grant", static_cast<kal_uintptr>(found * 1000 + status));
            observe(kind::behaviour, alone == kal_ok && e == kal_ok && found == (covers ? 101 : 103) && terminated == 0 && status == (covers ? 100 : 101), what);
        }
    }
    const kal_dir less[] = { first, second, itself };
    for (const kal_dir d : less) if (d.h != 0) kal_close(kal_handle{ kal::macros::KAL_KIND_DIR_M, d.h });
    if (inner.d.h != 0) { kal_fs_remove(inner.d, "marker", 6); kal_fs_remove(inner.d, "made", 4); kal::fs::close(inner.d); inner.d = kal_dir{}; }
    remove_all(here, root, a, b, c);
}

void network() {
    static constexpr const char* what = "a program with a network of its own reaches itself by the loopback, and not a listener outside";
    kal_process child{};
    described how;
    how.flags = quiet | kal::process::own_network_flag.bits;
    if (!kal::process::has(kal::process::own_network)) {
        observe(kind::behaviour, start_copy_as(errand::exit_with_33, how, child) == kal_err_not_supported,
                "a network of a program's own where the environment has none is refused, not ignored");
        return;
    }
    how.flags |= kal::process::no_network_flag.bits;
    observe(kind::behaviour, start_copy_as(errand::exit_with_33, how, child) == kal_err_invalid,
            "a network of its own and no network exclude each other");
#ifndef MCPP_FEATURE_CONN
    unobserved(kind::behaviour, what, "the observation needs openkal.conn");
#else
    kal_endpoint loopback{};
    loopback.addr[0] = 127; loopback.addr[3] = 1; loopback.addr_len = 4;
    kal_place at{};
    at.size = sizeof at;
    at.endpoint = &loopback;
    kal_listener l{};
    kal_endpoint bound{};
    const kal_handle listener{ kal::macros::KAL_KIND_LISTENER_M, 0 };
    if (kal_conn_listen(0, &at, &l) != kal_ok
        || kal_conn_endpoint(kal_handle{ listener.kind, l.h }, kal::macros::KAL_CONN_LOCAL_M, &bound) != kal_ok) {
        unobserved(kind::behaviour, what, "a listener at the loopback could not be opened");
        return;
    }
    char port[8];
    int n = 0;
    for (kal_u32 v = 10000; v != 0; v /= 10) port[n++] = static_cast<char>('0' + bound.port / v % 10);
    port[n] = 0;
    const char* after[1] = { port };
    how.after = after;
    how.after_count = 1;
    int status = -1, terminated = -1;
    how.flags = quiet;
    if (start_copy_as(errand::reach_loopback, how, child) == kal_ok && await_copy(child, status, terminated))
        observe(kind::behaviour, terminated == 0 && status == 100 + reached_outside + reached_itself,
                "one that shares the caller's network reaches both");
    how.flags = quiet | kal::process::own_network_flag.bits;
    const int e = start_copy_as(errand::reach_loopback, how, child);
    if (e == kal_err_not_supported)
        unobserved(kind::behaviour, what, "the environment makes no network where this program runs");
    else
        observe(kind::behaviour, e == kal_ok && await_copy(child, status, terminated) && terminated == 0 && status == 100 + reached_itself, what);
    kal_close(kal_handle{ listener.kind, l.h });
#endif
}

void images() {
    kal_process child{};
    described how;
    how.flags = quiet | kal::process::starts_images_flag.bits;
    const int e = start_copy_as(errand::exit_with_33, how, child);
    if (!kal::process::has(kal::process::starts_images)) {
        observe(kind::behaviour, e == kal_err_not_supported,
                "a program that would start images where the environment starts none is refused, not ignored");
        return;
    }
    // What an image does when the environment's own means starts it is the
    // implementation's to examine: this program starts through openkal only.
    int status = -1, terminated = -1;
    observe(kind::behaviour, e == kal_err_not_supported || (e == kal_ok && await_copy(child, status, terminated) && terminated == 0 && status == 33),
            "a program is started able to start images, or refused where no loader runs its caller");
}

}  // namespace
#endif

void run_views() {
    heading("openkal.process: what a program is shown");
#if !defined(MCPP_FEATURE_PROCESS) || !defined(MCPP_FEATURE_ENV) || !defined(MCPP_FEATURE_FS)
    unobserved(kind::behaviour, "a grant is found at its name", "the interfaces the observation needs were not selected");
#else
    if (!kal::process::has(kal::process::grant_names)) {
        const program_dir program;
        const kal_preopen grants[1] = { { program.d, program.name, program.len } };
        described how;
        how.grants = grants;
        how.grant_count = 1;
        how.flags = quiet | kal::process::grant_names_flag.bits;
        kal_process child{};
        observe(kind::behaviour, start_copy_as(errand::exit_with_33, how, child) == kal_err_not_supported,
                "grants at their names where the environment shows none are refused, not ignored");
    } else {
        names(looks::any);
        names(looks::asking);
        if (kal::process::has(kal::process::confine)) names(looks::confined);
        if (kal::process::has(kal::process::grant_root)) names(looks::rooted);
        else another_top_is_refused();
        refused_names();
    }
    if (kal::process::has(kal::process::confine_programs)) { programs(); parts(true); parts(false); }
    network();
    images();
#endif
}

}  // namespace okc::process
