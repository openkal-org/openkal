// okc.fs --- the section that examines openkal.fs: its operations (fs.cpp), a directory whose
// changes are kept apart (fs_apart.cpp), and what a program put together (fs_whole.cpp).
//
// The interface is one function. A section records observations through
// okc.report and returns; whether it examined anything is decided inside, by
// the same feature that decided whether the interface is provided at all.
export module okc.fs;
import openkal.types;
import openkal.fs;

export namespace okc::fs {
void run();
void run_apart();
void run_whole();
// Everything beneath `name', by the operations any program has (fs_apart.cpp).
bool remove_tree(kal_dir in, const char* name, kal_uintptr len, int depth = 0);
}
