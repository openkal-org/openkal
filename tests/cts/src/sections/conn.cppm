// The section that examines openkal.conn (version 0.27): its stream shapes (conn_stream.cpp) and its
// message shapes (conn_message.cpp).
export module okc.conn;

import openkal.types;
import openkal.fs;

export namespace okc::conn {
void run();
void run_streams();
void run_messages();
}

namespace okc::conn {
// Whether the name a listener is at is reported as a node of its directory, by an enquiry and by a listing.
bool is_a_node(kal_dir in, const char* name, kal_uintptr len);
}
