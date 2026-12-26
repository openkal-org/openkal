// openkal.event --- one context waits for many sources (version 0.27.1, clause 7.24, clause 11
// entry 74).
//
// A QUEUE OF OPERATIONS, NOT OF READY HANDLES. The caller submits a read into a buffer it gives,
// a write, a receive, a send, an accept, the wait for a program's end or for a directory's names to
// change; each completes once, with the tag
// the caller gave it, and `wait` hands the completions back. Where the environment completes
// operations itself the queue is its port; where it reports readiness the submitted operation is
// performed inside the caller's own `wait` (clause 6.3: nothing watches between two waits).
//
// WHAT CAN BE SUBMITTED IS A PROPERTY. A resource the implementation does not state is refused
// at submission (kal_err_not_supported); a caller reads that source another way. See the header.
module;
#include <openkal/event.h>
#include <openkal/version.h>

export module openkal.event;
export import openkal.types;
export import openkal.stream;
export import openkal.conn;
export import openkal.fs;
export import openkal.process;
import openkal.version;

export using ::kal_event;
export using ::kal_completion;

export using ::kal_event_open;
export using ::kal_event_read;
export using ::kal_event_write;
export using ::kal_event_recv;
export using ::kal_event_send;   // 0.27.4
export using ::kal_event_watch;  // 0.27.6
export using ::kal_event_accept;
export using ::kal_event_exit;
export using ::kal_event_post;
export using ::kal_event_cancel;
export using ::kal_event_wait;

static_assert(sizeof(kal_event) == sizeof(kal_uintptr), "clause 7.2");

export namespace kal::event {

using queue      = kal_event;
using completion = kal_completion;

// Without a bound, for `wait`. A 64-bit word on every target (the macro's module form is a
// machine word).
inline constexpr kal_u64 forever = KAL_EVENT_FOREVER;

struct props_tag;
using props = kal::props<props_tag>;
inline constexpr props pipe    {KAL_EVENT_PROP_PIPE};
inline constexpr props conn    {KAL_EVENT_PROP_CONN};
inline constexpr props file    {KAL_EVENT_PROP_FILE};
inline constexpr props terminal{KAL_EVENT_PROP_TERMINAL};
inline constexpr props exit    {KAL_EVENT_PROP_EXIT};
inline constexpr props message {KAL_EVENT_PROP_MESSAGE};
inline constexpr props send    {KAL_EVENT_PROP_SEND};      // 0.27.4
inline constexpr props watch   {KAL_EVENT_PROP_WATCH};     // 0.27.6
inline constexpr props watch_writes{KAL_EVENT_PROP_WATCH_WRITES};   // 0.27.6

inline props properties() { return props{kal_props(KAL_IFACE_EVENT)}; }
inline bool  has(props p) { return properties().has(p); }

struct open_result { queue q; int e; };

inline open_result open() {
    queue q{};
    const int e = kal_event_open(&q);
    return { q, e };
}

inline void close(queue q) { kal_close(kal_handle{KAL_KIND_EVENT, q.h}); }

// A completion offered to `wait`, its size set (clause 5.3).
inline completion blank() {
    completion c{};
    c.size = sizeof(completion);
    return c;
}

}
