module okc.fs;

import openkal.macros;
import openkal.types;
import openkal.fs;
import openkal.stream;
import openkal.conn;
import openkal.process;
import openkal.time;
import okc.report;
import okc.spec;
import okc.child;

// A DIRECTORY WHOSE CHANGES ARE KEPT APART (0.27.4, clause 7.30). The operation is a
// patch's (clause 8), so it is observed in the feature `apart'.
namespace okc::fs {
#ifdef MCPP_FEATURE_FS
// Everything beneath `name', by the operations any program has: what the
// implementation arranged in a directory it was given is removed as the rest is.
bool remove_tree(kal_dir in, const char* name, kal_uintptr len, int depth) {
    if (kal_fs_remove(in, name, len) == kal_ok) return true;
    kal_dir d{};
    if (depth > 8 || kal_fs_open_dir(in, name, len, &d) != kal_ok) return false;
    // Collected before they are removed: a listing over which entries vanish may skip one.
    for (int pass = 0; pass < 64; ++pass) {
        kal_uintptr iter = 0;
        bool any = false;
        if (kal_fs_list_begin(d, &iter) != kal_ok) break;
        char names[16][256]; kal_uintptr lens[16]; int n = 0;
        while (iter != 0 && n < 16) {
            int k = 0;
            if (kal_fs_list_next(d, &iter, names[n], sizeof names[n], &lens[n], &k) != kal_ok) break;
            if (lens[n] != 0) ++n;
        }
        for (int i = 0; i < n; ++i) any = remove_tree(d, names[i], lens[i], depth + 1) || any;
        if (!any) break;
        kal::fs::close(d);
        if (kal_fs_open_dir(in, name, len, &d) != kal_ok) return true;
    }
    kal::fs::close(d);
    return kal_fs_remove(in, name, len) == kal_ok;
}
#endif
#if defined(MCPP_FEATURE_FS) && defined(MCPP_FEATURE_APART)
namespace {

kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }

bool put(kal_dir d, const char* name, const char* text) {
    kal_file f{};
    if (kal::fs::open_file(d, name, length(name), kal::fs::open::write | kal::fs::open::create | kal::fs::open::truncate, &f) != kal_ok) return false;
    const bool written = kal_stream_write(kal::fs::stream_of(f), text, length(text)) == static_cast<kal_intptr>(length(text));
    kal::fs::close(f);
    return written;
}
bool holds(kal_dir d, const char* name, const char* text) {
    kal_file f{};
    if (kal::fs::open_file(d, name, length(name), kal::fs::open::read, &f) != kal_ok) return false;
    char buf[32];
    const kal_intptr n = kal_stream_read(kal::fs::stream_of(f), buf, sizeof buf);
    kal::fs::close(f);
    if (n != static_cast<kal_intptr>(length(text))) return false;
    for (kal_intptr i = 0; i < n; ++i) if (buf[i] != text[i]) return false;
    return true;
}
bool absent(kal_dir d, const char* name) {
    kal_node_info info = kal::fs::info_for_caller();
    const int e = kal_fs_info(d, name, length(name), 0, kal::fs::field::kind, &info);
    return e == kal_err_not_found || (e == kal_ok && info.kind == kal_node_absent);
}
// How many entries a listing gives.
int entries(kal_dir d) {
    kal_uintptr iter = 0;
    int n = 0;
    if (kal_fs_list_begin(d, &iter) != kal_ok) return -1;
    while (iter != 0) {
        char name[256]; kal_uintptr len = 0; int k = 0;
        if (kal_fs_list_next(d, &iter, name, sizeof name, &len, &k) != kal_ok) return -1;
        if (len != 0) ++n;
    }
    return n;
}
constexpr const char* kBase = "okc-conformance-base.dir";
constexpr const char* kKept = "okc-conformance-kept.dir";

void apart(kal_dir base, kal_dir kept) {
    kal_dir out{};
    const int e = kal_fs_dir_apart(base, kept, &out);
    observe(kind::behaviour, e == kal_ok && out.h != 0, "a directory is made whose changes are kept apart");
    if (e != kal_ok) return;

    observe(kind::behaviour, holds(out, "a", "one") && holds(out, "d/b", "two") && entries(out) == 2, "it reads as the directory it was made from");
    const bool changed = put(out, "a", "changed") && put(out, "made", "new") && kal_fs_remove(out, "d/b", 3) == kal_ok
                      && put(out, "d/c", "three") && kal_fs_rename(out, "made", 4, out, "moved", 5) == kal_ok;
    observe(kind::behaviour, changed && holds(out, "a", "changed") && holds(out, "moved", "new") && absent(out, "d/b") && absent(out, "made")
                                 && holds(out, "d/c", "three") && entries(out) == 3,
            "what is written, created, renamed and removed through it is seen through it");
    observe(kind::behaviour, holds(base, "a", "one") && holds(base, "d/b", "two") && absent(base, "moved") && absent(base, "d/c") && entries(base) == 2,
            "and the directory it was made from does not change");

    kal_dir second{};
    observe(kind::behaviour, kal_fs_dir_apart(base, kept, &second) == kal_err_again, "another over the same directory of changes, while one is held, is kal_err_again");

    kal_dir beneath{};
    const bool opened = kal_fs_open_dir(out, "d", 1, &beneath) == kal_ok;
    observe(kind::behaviour, opened && put(beneath, "e", "five") && holds(out, "d/e", "five") && absent(base, "d/e"),
            "a directory opened beneath it is of it");
    if (opened) kal::fs::close(beneath);
    {
        const int moved = kal_fs_rename(out, "d", 1, out, "e", 1);
        observe(kind::behaviour, (moved == kal_ok && absent(out, "d") && holds(out, "e/c", "three") && kal_fs_rename(out, "e", 1, out, "d", 1) == kal_ok)
                                     || (moved == kal_err_not_supported && absent(out, "e") && holds(out, "d/c", "three")),
                "a directory of what lies below is renamed, or that is kal_err_not_supported and nothing has changed");
    }

    // A copy whose process is another's takes no grant over (clause 10.2).
#if defined(MCPP_FEATURE_ENV) && defined(MCPP_FEATURE_PROCESS) && !defined(MCPP_FEATURE_LENT)
    if (kal::process::has(kal::process::grant_dir)) {
        const char* after[1] = { "given" };
        const kal_preopen grant[1] = { { out, "/okc-apart", 10 } };
        described how;
        how.after = after;
        how.after_count = 1;
        how.grants = grant;
        how.grant_count = 1;
        kal_process child{};
        int status = -1, terminated = -1;
        observe(kind::behaviour, start_copy_as(errand::write_file, how, child) == kal_ok && await_copy(child, status, terminated) && terminated == 0
                                     && status == 92 && holds(out, "given", "kept") && absent(base, "given"),
                "a program it is granted to writes in it, and its holder sees what was written");
    }
#endif

#ifdef MCPP_FEATURE_CONN
    {
        kal_conn a{}, b{};
        const kal_uintptr shape = kal::macros::KAL_CONN_MESSAGE_M | kal::macros::KAL_CONN_HANDLES_M;
        if (kal_conn_pair(shape, &a, &b) == kal_ok) {
            char byte = 'd';
            kal_handle carried{ kal::macros::KAL_KIND_DIR_M, out.h }, got{};
            kal_message to{ sizeof(kal_message), &byte, 1, &carried, 1 }, from{ sizeof(kal_message), &byte, 1, &got, 1 };
            kal_uintptr sent = 0;
            const bool received = kal_conn_send(a, &to, &sent) == kal_ok && kal_conn_recv(b, &from) == kal_ok && from.count == 1 && got.kind == kal::macros::KAL_KIND_DIR_M;
            kal::fs::close(out);
            out = kal_dir{ received ? got.h : 0 };
            observe(kind::behaviour, received && holds(out, "a", "changed") && put(out, "sent", "six") && absent(base, "sent")
                                         && kal_fs_dir_apart(base, kept, &second) == kal_err_again,
                    "it is carried in a message, and is held by its receiver once its maker released it");
            kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, a.h });
            kal_close(kal_handle{ kal::macros::KAL_KIND_CONN_M, b.h });
        }
    }
#endif
    const int with = out.h != 0 ? entries(out) : 0;
    if (out.h != 0) kal::fs::close(out);

    kal_dir again{};
    observe(kind::behaviour, kal_fs_dir_apart(base, kept, &again) == kal_ok && holds(again, "a", "changed") && holds(again, "moved", "new")
                                 && absent(again, "d/b") && holds(again, "d/c", "three") && entries(again) == with,
            "made again of the same two directories, once it was released, it is what it was");
    if (again.h != 0) kal::fs::close(again);
}

}  // namespace
#endif

void run_apart() {
#ifdef MCPP_FEATURE_FS
#ifndef MCPP_FEATURE_APART
    unobserved(kind::behaviour, "a directory's changes are kept apart", "the operation of 0.27.4 was not selected (--features apart)");
#else
    const kal_dir here = kal::fs::working();
    remove_tree(here, kBase, length(kBase));
    remove_tree(here, kKept, length(kKept));
    kal_dir base{}, kept{};
    kal_fs_mkdir(here, kBase, length(kBase));
    kal_fs_mkdir(here, kKept, length(kKept));
    if (kal_fs_open_dir(here, kBase, length(kBase), &base) != kal_ok || kal_fs_open_dir(here, kKept, length(kKept), &kept) != kal_ok
        || !put(base, "a", "one") || kal_fs_mkdir(base, "d", 1) != kal_ok || !put(base, "d/b", "two")) {
        unobserved(kind::behaviour, "a directory's changes are kept apart", "the directories could not be made");
    } else if ((kal_fs_props(kept) & kal::fs::apart.bits) == 0) {
        kal_dir out{};
        observe(kind::behaviour, kal_fs_dir_apart(base, kept, &out) == kal_err_not_supported && out.h == 0,
                "changes kept apart where the volume cannot are refused rather than half provided");
    } else {
        apart(base, kept);
        if (performs(kind::cost)) {
            constexpr int rounds = 20;
            const kal_duration t0 = kal_time_monotonic();
            for (int i = 0; i < rounds; ++i) {
                kal_dir out{};
                if (kal_fs_dir_apart(base, kept, &out) != kal_ok) break;
                kal::fs::close(out);
            }
            measure("making and releasing a directory whose changes are kept apart", kal_time_monotonic() - t0, rounds);
        }
    }
    if (base.h != 0) kal::fs::close(base);
    if (kept.h != 0) kal::fs::close(kept);
    const bool gone = remove_tree(here, kBase, length(kBase)) && remove_tree(here, kKept, length(kKept));
    observe(kind::behaviour, gone, "both directories are removed as any other, by the program that made them");
#endif
#endif
}

}  // namespace okc::fs
