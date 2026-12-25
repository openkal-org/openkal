// okc.process --- the section that examines openkal.process: its operations (process.cpp), what a
// unit's holder does with it (process_unit.cpp), what a started program is shown (process_view.cpp),
// and whose the process is (process_lent.cpp).
//
// The interface is one function. A section records observations through
// okc.report and returns; whether it examined anything is decided inside, by
// the same feature that decided whether the interface is provided at all.
export module okc.process;

export namespace okc::process {
void run();
void run_units();
void run_views();
void run_arrangement();
}
