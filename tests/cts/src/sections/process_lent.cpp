module okc.process;

import openkal.version;
import openkal.macros;
import openkal.types;
import openkal.process;
import openkal.stream;
import openkal.fs;
#if defined(MCPP_FEATURE_PROF)
import openkal.prof;
#endif
import okc.report;
import okc.spec;

// A PROCESS OF ITS OWN, AND ANOTHER'S (0.27.5, clause 10.2). Which of the two a
// program is in is stated by its link, so this suite is linked twice: as it always
// was, and with `--features lent' as a program of the environment that uses a
// library written above the interface. What such a program does to its own process
// --- its handlers, its working directory, its variables --- is done by means of
// each system, and is examined by each implementation's own tests.
#if defined(MCPP_FEATURE_LENT)
extern "C" const int openkal_process_lent = 1;
#endif

namespace okc::process {

void run_arrangement() {
#if defined(MCPP_FEATURE_PROCESS)
    const kal_uintptr props = kal_props(kal::macros::KAL_IFACE_PROCESS_M);
    const bool kept = (props & kal::macros::KAL_PROCESS_PROP_LENT_M) != 0;
#if !defined(MCPP_FEATURE_LENT)
    observe(kind::behaviour, !kept, "a program that states nothing has a process of its own (0.27.5)");
#else
    // An implementation of an earlier patch does not know the statement and
    // claims nothing, which conforms; whoever selected the feature asked for it.
    observe(kind::behaviour, kept, "the implementation keeps to the statement that the process is another's (0.27.5)");
    if (!kept) return;

    kal_stream mine{}, theirs{};
    if ((props & kal::macros::KAL_PROCESS_PROP_PIPE_M) != 0 && kal_process_pipe(&mine, &theirs) == kal_ok) {
        kal::process::close_pipe(mine);
        const char byte = 'x';
        kal_intptr r = 0;
        for (int i = 0; i < 3 && r >= 0; ++i) r = kal_stream_write(theirs, &byte, 1);
        observe(kind::behaviour, r < 0, "a write to a stream that nobody reads is an error, and the program goes on");
        kal::process::close_pipe(theirs);
    }
    observe(kind::behaviour, (props & kal::macros::KAL_PROCESS_PROP_STOP_REQUESTED_M) == 0 && kal_process_stop_requested() == nullptr,
            "requests to end are the program's: not claimed, and answered with null");
#if defined(MCPP_FEATURE_PROF)
    observe(kind::behaviour, kal_props(kal::macros::KAL_IFACE_PROF_M) == 0 && kal_prof_sample_begin(100) != kal_ok,
            "a measurement that would take the program's signals is not claimed, and refused");
#endif
#if defined(MCPP_FEATURE_FS)
    kal_dir first{};
    char name[1100];
    kal_uintptr len = 0;
    if (kal_fs_preopen(0, &first, name, sizeof name, &len) == kal_ok) {
        kal_node_info info = kal::fs::info_for_caller();
        observe(kind::behaviour, len > 0 && kal_fs_info(first, ".", 1, 0, kal::fs::field::kind, &info) == kal_ok
                                 && info.kind == kal_node_directory,
                "the first directory granted is there, and has a name");
    }
#endif
#endif
#endif
}

}  // namespace okc::process
