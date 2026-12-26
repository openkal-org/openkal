module okc.fs;

import openkal.macros;
import openkal.types;
import openkal.fs;
import openkal.stream;
import openkal.conn;
import okc.report;
import okc.spec;

// WHAT A PROGRAM PUT TOGETHER WITH A GAP IN IT, DONE IN ONE ACT (0.27.6, clause 11, entry 80): a name that leads
// nowhere (7.16), who may use a file that replaces another (7.14), and which names were changed (7.30). The first
// two are flags of operations every implementation has, and are observed where they are claimed.
namespace okc::fs {
#ifdef MCPP_FEATURE_FS
namespace {

kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }

int open_at(kal_dir d, const char* name, kal::fs::open_flags how, kal_file* f) { return kal::fs::open_file(d, name, length(name), how, f); }

bool put(kal_dir d, const char* name, const char* text) {
    kal_file f{};
    if (open_at(d, name, kal::fs::open::write | kal::fs::open::create | kal::fs::open::truncate, &f) != kal_ok) return false;
    const bool written = kal_stream_write(kal::fs::stream_of(f), text, length(text)) == static_cast<kal_intptr>(length(text));
    kal::fs::close(f);
    return written;
}
bool holds(kal_dir d, const char* name, const char* text) {
    kal_file f{};
    if (open_at(d, name, kal::fs::open::read, &f) != kal_ok) return false;
    char buf[32];
    const kal_intptr n = kal_stream_read(kal::fs::stream_of(f), buf, sizeof buf);
    kal::fs::close(f);
    if (n != static_cast<kal_intptr>(length(text))) return false;
    for (kal_intptr i = 0; i < n; ++i) if (buf[i] != text[i]) return false;
    return true;
}
// What opening answers; what was opened is closed.
int opens(kal_dir d, const char* name, kal::fs::open_flags how) {
    kal_file f{};
    const int e = open_at(d, name, how, &f);
    if (e == kal_ok) kal::fs::close(f);
    return e;
}
int opens_directory(kal_dir d, const char* name) {
    kal_dir f{};
    const int e = kal_fs_open_dir(d, name, length(name), &f);
    if (e == kal_ok) kal::fs::close(f);
    return e;
}
int asks(kal_dir d, const char* name, kal_uintptr flags, kal_node_info& info) {
    info = kal::fs::info_for_caller();
    return kal_fs_info(d, name, length(name), flags, kal::fs::field::all, &info);
}
bool is(kal_dir d, const char* name, int k) {
    kal_node_info info;
    return asks(d, name, kal::macros::KAL_FS_NO_RESOLVE_M, info) == kal_ok && info.kind == k;
}
int link(kal_dir d, const char* name, const char* target, kal_uintptr flags = 0) {
    return kal_fs_link_create(d, name, length(name), target, length(target), flags);
}
int removed(kal_dir d, const char* name) { return kal_fs_remove(d, name, length(name)); }

constexpr const char* kPlace = "okc-conformance-whole.dir";

void leads_nowhere(kal_dir place) {
    kal_dir in{}, d{};
    if (kal_fs_mkdir(place, "in", 2) != kal_ok || kal_fs_mkdir(place, "in/deep", 7) != kal_ok || !put(place, "outside", "secret")
        || !put(place, "in/plain", "one") || !put(place, "in/deep/plain", "two") || kal_fs_open_dir(place, "in", 2, &in) != kal_ok) {
        unobserved(kind::behaviour, "a name that leads nowhere", "the directories could not be made");
        return;
    }
    kal_dir_rights r{};
    r.self_size = sizeof r;
    r.flags = kal::fs::dir_no_resolve.bits;
    const int e = kal_fs_dir_attenuate(in, &r, &d);
    if (e != kal_ok) {
        observe(kind::behaviour, (e == kal_err_invalid || e == kal_err_not_supported) && d.h == 0,
                "a handle whose names lead nowhere is refused where it cannot be kept to (0.27.6)");
        kal::fs::close(in);
        return;
    }
    namespace open = kal::fs::open;
    observe(kind::behaviour, (kal_fs_props(d) & kal::fs::names_not_resolved.bits) != 0 && (kal_fs_props(in) & kal::fs::names_not_resolved.bits) == 0,
            "a handle whose names lead nowhere states it, and the one it is of does not");
    observe(kind::behaviour, holds(d, "plain", "one") && holds(d, "deep/plain", "two") && put(d, "deep/made", "new") && holds(in, "deep/made", "new")
                                 && opens(d, "absent", open::read) == kal_err_not_found,
            "beneath it what is there is opened, made and written as beneath any other");
    if (link(in, "file", "../outside") != kal_ok) {
        unobserved(kind::behaviour, "a link beneath a handle whose names lead nowhere", "the volume makes none");
    } else {
        link(in, "none", "../made-outside");
        link(in, "back", "deep", kal::macros::KAL_FS_LINK_DIRECTORY_M);
        observe(kind::behaviour, holds(in, "file", "secret") && holds(in, "back/plain", "two"), "the handle it is of follows a link");
        observe(kind::behaviour, opens(d, "file", open::read) == kal_err_permission && opens(d, "file", open::write | open::truncate) == kal_err_permission
                                     && holds(place, "outside", "secret"),
                "and it does not, whether for reading or for writing: kal_err_permission");
        observe(kind::behaviour, opens(d, "none", open::write | open::create) == kal_err_permission && is(place, "made-outside", kal_node_absent),
                "nothing is made where a link leads that leads to nothing");
        observe(kind::behaviour, opens_directory(d, "back") == kal_err_permission && opens(d, "back/plain", open::read) == kal_err_permission
                                     && kal_fs_mkdir(d, "back/dir", 8) == kal_err_permission && removed(d, "back/plain") == kal_err_permission
                                     && kal_fs_rename(d, "back/plain", 10, d, "taken", 5) == kal_err_permission && holds(in, "deep/plain", "two"),
                "no part of a name is a link that is followed, for any operation, though it leads within");
        kal_node_info info;
        observe(kind::behaviour, asks(d, "file", 0, info) == kal_err_permission && asks(d, "file", kal::macros::KAL_FS_NO_RESOLVE_M, info) == kal_ok && info.kind == kal_node_link,
                "what a link leads to is not told, and that it is one is");
        char to[32];
        observe(kind::behaviour, kal_fs_link_read(d, "file", 4, to, sizeof to) == 10 && kal_fs_rename(d, "file", 4, d, "other", 5) == kal_ok && removed(d, "other") == kal_ok
                                     && holds(place, "outside", "secret"),
                "the link itself is read, renamed and removed");
        kal_dir deep{};
        const bool opened = kal_fs_open_dir(d, "deep", 4, &deep) == kal_ok;
        link(in, "deep/up", "../plain");
        observe(kind::behaviour, opened && opens(deep, "up", open::read) == kal_err_permission && holds(deep, "plain", "two"), "a directory opened beneath it is as it is");
        if (opened) kal::fs::close(deep);
        const kal_intptr named = kal_fs_resolved_name(d, "back", 4, nullptr, 0);
        observe(kind::behaviour, named == -kal_err_permission || named == -kal_err_not_supported, "nor is the name told that a link leads to");
        if ((kal_fs_props(d) & kal::fs::executable.bits) != 0)
            observe(kind::behaviour, kal_fs_set_executable_at(d, "back/plain", 10, 1) == kal_err_permission && kal_fs_set_executable_at(d, "plain", 5, 1) == kal_ok
                                         && asks(d, "plain", 0, info) == kal_ok && info.executable == 1,
                    "a file is marked there, and none that a link leads to");
    }
#ifdef MCPP_FEATURE_CONN
    // What is neither a file nor a directory, that a program can make through this interface.
    if ((kal_fs_props(in) & kal::fs::local_endpoint.bits) != 0) {
        kal_place at{ sizeof(kal_place), in, "listens", 7, nullptr };
        kal_listener l{};
        if (kal_conn_listen(0, &at, &l) == kal_ok) {
            if (is(in, "listens", kal_node_other))
                observe(kind::behaviour, opens(d, "listens", open::read) == kal_err_permission, "what is no file is not opened, nor waited for");
            kal_conn c{};
            at.dir = d;
            observe(kind::behaviour, kal_conn_open(0, &at, &c) == kal_ok, "whoever listens at a name beneath it is reached");
            if (c.h != 0) kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, c.h });
            if (link(in, "elsewhere", "listens") == kal_ok) {
                at.name = "elsewhere"; at.len = 9;
                c = kal_conn{};
                observe(kind::behaviour, kal_conn_open(0, &at, &c) == kal_err_permission, "and is not through a link");
                if (c.h != 0) kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, c.h });
            }
            kal_close(kal_handle{ kal::macros::KAL_KIND_LISTENER_M, l.h });
        }
    }
#endif
    kal::fs::close(d);
    kal::fs::close(in);
}

// Who may use a file is not told by this interface; whether it may be started is, and goes with it.
void keeps_access(kal_dir place) {
    constexpr kal_uintptr keep = kal::fs::keep_access.bits;
    put(place, "old", "old");
    put(place, "new", "new");
    if ((kal_fs_props(place) & kal::fs::rename_keep_access.bits) == 0) {
        // An implementation of 0.27.5 does not know the flag, and says so.
        const int e = kal_fs_rename_flags(place, "new", 3, place, "old", 3, keep);
        observe(kind::behaviour, (e == kal_err_not_supported || e == kal_err_invalid) && holds(place, "old", "old") && holds(place, "new", "new"),
                "a rename that keeps who may use the file is refused where the volume does not state it, and nothing is renamed (0.27.6)");
        return;
    }
    kal_node_info info;
    const bool marks = (kal_fs_props(place) & kal::fs::executable.bits) != 0;
    if (marks) kal_fs_set_executable_at(place, "old", 3, 1);
    observe(kind::behaviour, kal_fs_rename_flags(place, "new", 3, place, "old", 3, keep) == kal_ok && holds(place, "old", "new") && is(place, "new", kal_node_absent)
                                 && asks(place, "old", 0, info) == kal_ok && (!marks || info.executable == 1),
            "a rename that keeps who may use the file replaces it, and it may be started as the one before (0.27.6)");
    put(place, "new", "newer");
    observe(kind::behaviour, kal_fs_rename_flags(place, "new", 3, place, "free", 4, keep) == kal_ok && holds(place, "free", "newer")
                                 && asks(place, "free", 0, info) == kal_ok && (!marks || info.executable == 0),
            "where nothing has the name the file stays as it is");
    put(place, "new", "newest");
    observe(kind::behaviour, kal_fs_rename_flags(place, "new", 3, place, "free", 4, keep | kal::fs::no_replace.bits) == kal_err_invalid && holds(place, "new", "newest"),
            "with a rename that replaces nothing it is refused");
}

#ifdef MCPP_FEATURE_WHOLE
// Whether a node may be written is the volume's record, set as it is told (7.11).
void may_be_written(kal_dir place) {
    const auto set = [](kal_dir d, const char* name, int writable) { return kal_fs_set_writable_at(d, name, length(name), writable); };
    kal_node_info info;
    const bool made = put(place, "record", "one") && kal_fs_mkdir(place, "shut", 4) == kal_ok && put(place, "shut/in", "two");
    if (!made) {
        unobserved(kind::behaviour, "whether a node may be written is recorded", "the nodes could not be made");
    } else if ((kal_fs_props(place) & kal::fs::writable.bits) == 0) {
        observe(kind::behaviour, set(place, "record", 0) == kal_err_not_supported && put(place, "record", "two"),
                "recording whether a node may be written is refused where the volume keeps no such record (0.27.6)");
    } else {
        observe(kind::behaviour, set(place, "record", 0) == kal_ok && asks(place, "record", 0, info) == kal_ok && info.writable == 0 && holds(place, "record", "one"),
                "a file is recorded as one that may not be written, and is read as before (0.27.6)");
        observe(kind::behaviour, set(place, "record", 1) == kal_ok && asks(place, "record", 0, info) == kal_ok && info.writable == 1 && put(place, "record", "two")
                                     && holds(place, "record", "two"),
                "the record is taken back by the same operation, and the file is written");
        const int shut = set(place, "shut", 0);
        if (shut == kal_err_not_supported)
            unobserved(kind::behaviour, "a directory is recorded as one that may not be written", "the volume records it of files alone");
        else observe(kind::behaviour, shut == kal_ok && asks(place, "shut", 0, info) == kal_ok && info.writable == 0 && holds(place, "shut/in", "two"),
                     "a directory is recorded as one that may not be written");
        observe(kind::behaviour, set(place, "shut", 1) == kal_ok && asks(place, "shut", 0, info) == kal_ok && info.writable == 1 && put(place, "shut/new", "n")
                                     && removed(place, "shut/new") == kal_ok && removed(place, "shut/in") == kal_ok,
                "once the record is taken back names are made in it and removed");
        observe(kind::behaviour, set(place, "no-such", 1) == kal_err_not_found, "of a name that is not there nothing is recorded");
        kal_dir_rights r{};
        r.self_size = sizeof r;
        r.flags = kal::fs::dir_read_only.bits;
        kal_dir less{};
        if (kal_fs_dir_attenuate(place, &r, &less) == kal_ok) {
            observe(kind::behaviour, set(less, "record", 0) == kal_err_permission && put(place, "record", "three"), "nor through a handle that only reads");
            kal::fs::close(less);
        }
        r.flags = kal::fs::dir_no_resolve.bits;
        less = kal_dir{};
        if (link(place, "to-record", "record") == kal_ok) {
            if (kal_fs_dir_attenuate(place, &r, &less) == kal_ok) {
                observe(kind::behaviour, set(less, "to-record", 0) == kal_err_permission && put(place, "record", "four") && set(less, "shut", 1) == kal_ok,
                        "beneath a handle whose names lead nowhere no link is followed to a node");
                kal::fs::close(less);
            }
            observe(kind::behaviour, set(place, "to-record", 0) == kal_ok && asks(place, "record", 0, info) == kal_ok && info.writable == 0
                                         && set(place, "to-record", 1) == kal_ok,
                    "and beneath any other it is, as opening follows it");
            removed(place, "to-record");
        }
    }
    removed(place, "shut/in");
    removed(place, "shut");
    removed(place, "record");
}
#endif

#if defined(MCPP_FEATURE_WHOLE) && defined(MCPP_FEATURE_APART)
// What is told of the names in one directory, as `<name>=<what>' and a space each; 0 where it is not one of these.
struct told_of {
    int e = kal_ok, names = 0;
    char name[16][32];
    int what[16];
    int of(const char* n) const {
        for (int i = 0; i < names; ++i) {
            kal_uintptr k = 0;
            while (name[i][k] != 0 && name[i][k] == n[k]) ++k;
            if (name[i][k] == 0 && n[k] == 0) return what[i];
        }
        return 0;
    }
};
told_of told(kal_dir kept, const char* at) {
    told_of t;
    kal_uintptr iter = 0;
    t.e = kal_fs_apart_begin(kept, at, length(at), &iter);
    while (t.e == kal_ok && iter != 0 && t.names < 16) {
        kal_uintptr n = 0;
        t.e = kal_fs_apart_next(kept, &iter, t.name[t.names], sizeof t.name[0] - 1, &n, &t.what[t.names]);
        if (t.e == kal_ok && iter != 0 && n < sizeof t.name[0]) t.name[t.names++][n] = 0;
    }
    return t;
}

void changed_names(kal_dir place) {
    kal_dir base{}, kept{}, out{};
    const bool made = kal_fs_mkdir(place, "base", 4) == kal_ok && kal_fs_mkdir(place, "kept", 4) == kal_ok && kal_fs_open_dir(place, "base", 4, &base) == kal_ok
                   && kal_fs_open_dir(place, "kept", 4, &kept) == kal_ok && put(base, "same", "s") && put(base, "gone", "g") && put(base, "over", "o")
                   && kal_fs_mkdir(base, "d", 1) == kal_ok && put(base, "d/same", "s") && put(base, "d/gone", "g") && kal_fs_mkdir(base, "e", 1) == kal_ok && put(base, "e/same", "s")
                   && kal_fs_mkdir(base, "anew", 4) == kal_ok && put(base, "anew/old", "o") && kal_fs_mkdir(base, "now-file", 8) == kal_ok;
    if (!made) {
        unobserved(kind::behaviour, "which names were changed", "the directories could not be made");
    } else if ((kal_fs_props(kept) & kal::fs::apart_names.bits) == 0) {
        kal_uintptr iter = 0;
        observe(kind::behaviour, kal_fs_apart_begin(kept, "", 0, &iter) == kal_err_not_supported, "which names were changed is refused where no account is kept of it (0.27.6)");
    } else if (kal_fs_dir_apart(base, kept, &out) != kal_ok) {
        unobserved(kind::behaviour, "which names were changed", "the directory whose changes are kept apart could not be made");
    } else {
        told_of t = told(kept, "");
        observe(kind::behaviour, t.e == kal_ok && t.names == 0, "nothing is told of a directory in which nothing was changed (0.27.6)");
        const bool did = put(out, "over", "O") && put(out, "made", "m") && removed(out, "gone") == kal_ok && put(out, "d/made", "m") && removed(out, "d/gone") == kal_ok
                      && removed(out, "anew/old") == kal_ok && removed(out, "anew") == kal_ok && kal_fs_mkdir(out, "anew", 4) == kal_ok && kal_fs_mkdir(out, "anew/in", 7) == kal_ok
                      && kal_fs_mkdir(out, "empty", 5) == kal_ok && kal_fs_mkdir(out, "d/empty", 7) == kal_ok && put(out, "anew/in/file", "f") && removed(out, "now-file") == kal_ok && put(out, "now-file", "f");
        t = told(kept, "");
        observe(kind::behaviour, did && t.e == kal_ok && t.of("over") == kal::fs::apart_written && t.of("made") == kal::fs::apart_written && t.of("gone") == kal::fs::apart_removed
                                     && t.of("d") == kal::fs::apart_beneath && t.of("anew") == kal::fs::apart_replaced && t.of("now-file") == kal::fs::apart_written,
                "what was written, made, removed, changed beneath and replaced is told as that, while it is held");
        observe(kind::behaviour, t.of("same") == 0 && t.of("e") == 0 && t.names == 7, "and what nobody touched is not told");
        observe(kind::behaviour, t.of("empty") == kal::fs::apart_replaced && told(kept, "d").of("empty") == kal::fs::apart_replaced && told(kept, "empty").names == 0,
                "a directory that was made is told, and not only what is made in it");
        const told_of d = told(kept, "d"), anew = told(kept, "anew"), in = told(kept, "anew/in"), e = told(kept, "e"), over = told(kept, "over");
        observe(kind::behaviour, d.e == kal_ok && d.names == 3 && d.of("made") == kal::fs::apart_written && d.of("gone") == kal::fs::apart_removed, "a directory beneath is told of when it is asked about");
        observe(kind::behaviour, anew.e == kal_ok && anew.names == 1 && anew.of("in") == kal::fs::apart_replaced && in.e == kal_ok && in.of("file") == kal::fs::apart_written,
                "all of a directory that took the place of another is told, and none of it is the base's");
        observe(kind::behaviour, e.e == kal_err_not_found && over.e == kal_err_not_found, "a directory in which nothing was changed, and what is none, are kal_err_not_found");
        kal::fs::close(out);
        t = told(kept, "");
        observe(kind::behaviour, t.e == kal_ok && t.names == 7, "the same is told once nobody holds it");
    }
    if (base.h != 0) kal::fs::close(base);
    if (kept.h != 0) kal::fs::close(kept);
}
#endif

}  // namespace
#endif

void run_whole() {
#ifdef MCPP_FEATURE_FS
    const kal_dir here = kal::fs::working();
    remove_tree(here, kPlace, length(kPlace));
    kal_dir place{};
    if (kal_fs_mkdir(here, kPlace, length(kPlace)) != kal_ok || kal_fs_open_dir(here, kPlace, length(kPlace), &place) != kal_ok) {
        unobserved(kind::behaviour, "what a program put together, in one act", "the directory could not be made");
        return;
    }
    leads_nowhere(place);
    keeps_access(place);
#ifdef MCPP_FEATURE_WHOLE
    may_be_written(place);
#else
    unobserved(kind::behaviour, "whether a node may be written is recorded", "the operations of 0.27.6 were not selected (--features whole)");
#endif
#if defined(MCPP_FEATURE_WHOLE) && defined(MCPP_FEATURE_APART)
    changed_names(place);
#else
    unobserved(kind::behaviour, "which names were changed", "the operations of 0.27.6 were not selected (--features whole,apart)");
#endif
    kal::fs::close(place);
    observe(kind::behaviour, remove_tree(here, kPlace, length(kPlace)), "all of it is removed by the program that made it");
#endif
}

}  // namespace okc::fs
