/* openkal.event --- one context waits for many sources. Version 0.27.1 (clause 7.24, clause 11,
 * entry 74).
 *
 * A PROGRAM OFTEN WAITS FOR SEVERAL THINGS AT ONCE: the bytes another program sends, a connection
 * at a listener, the end of a program it started, a word from another of its own threads. Every
 * operation that waits for one of them waits for that one alone, so a context that must answer
 * whichever comes first had a thread per source, which nothing can wake but what it reads. This
 * interface is a queue of operations: the caller submits a read into a buffer it gives, an
 * accept, the wait for a program's end; the queue hands back each as it completes, with the tag
 * the caller gave it.
 *
 * COMPLETION, NOT READINESS. Clause 6.3 records why a notification that a stream may be read was
 * not adopted: where readiness is discovered by polling a set of descriptors, the implementation
 * would keep that set and a context of its own to watch it. A completion asks for neither. Where
 * the environment completes operations itself (an I/O completion port) the queue is that port;
 * where it reports readiness (epoll, kqueue), the operation the caller submitted is performed in
 * the caller's own `kal_event_wait', which is the call the caller would have made once the source
 * was ready --- nothing watches between two waits.
 *
 * WHAT CAN BE SUBMITTED IS A PROPERTY (kal_props(KAL_IFACE_EVENT)). An environment completes
 * operations upon some resources and not others --- one has no overlapped console --- and a
 * resource the implementation does not state is refused at submission with
 * kal_err_not_supported, so a caller that also runs where it is refused reads that source another
 * way (a context of its own) and the rest through the queue.
 *
 * THE BUFFER IS THE IMPLEMENTATION'S UNTIL THE OPERATION COMPLETES. Each submitted operation
 * completes exactly once --- done, failed, or cancelled --- and until then neither its buffer nor
 * its message may be touched or freed: an environment that writes into the buffer after the call
 * returned would write into memory the caller reused. Releasing the handle an operation is upon
 * (kal_close) cancels the operation, as kal_event_cancel does, and its completion is still handed
 * back; the buffer is the caller's again only then. A caller that stops waiting for a source
 * cancels its operation, or releases the source, and takes back the completion.
 */
#ifndef OPENKAL_EVENT_H
#define OPENKAL_EVENT_H
#include "types.h"
#include "stream.h"
#include "conn.h"
#include "fs.h"
#include "process.h"

/* Positions in kal_props(KAL_IFACE_EVENT): the resources an operation may be submitted upon.
 *
 * A pipe is an end kal_process_pipe made. A stream this program received, or was given as a
 * standard stream, is the kind it is (a pipe, a file, a terminal); one the environment cannot
 * complete operations upon as it was opened by another program is kal_err_not_supported at
 * submission, as an unstated resource is. A connection's shape (openkal.conn) is two resources:
 * a message is delivered whole, and an environment may complete one shape and not the other. */
#define KAL_EVENT_PROP_PIPE     ((kal_uintptr)1u << 0)   /* an end of kal_process_pipe */
#define KAL_EVENT_PROP_CONN     ((kal_uintptr)1u << 1)   /* a stream-shaped connection (read, write, recv) and its listener (accept) */
#define KAL_EVENT_PROP_FILE     ((kal_uintptr)1u << 2)   /* a file's stream */
#define KAL_EVENT_PROP_TERMINAL ((kal_uintptr)1u << 3)   /* a standard stream that is a terminal */
#define KAL_EVENT_PROP_EXIT     ((kal_uintptr)1u << 4)   /* the end of a started program */
#define KAL_EVENT_PROP_MESSAGE  ((kal_uintptr)1u << 5)   /* a message-shaped connection (recv) and its listener (accept) */
#define KAL_EVENT_PROP_SEND     ((kal_uintptr)1u << 6)   /* kal_event_send, upon each shape stated above (version 0.27.4) */
#define KAL_EVENT_PROP_WATCH    ((kal_uintptr)1u << 7)   /* kal_event_watch (version 0.27.6) */
#define KAL_EVENT_PROP_WATCH_WRITES ((kal_uintptr)1u << 8) /* and it completes for a file written in place */

/* kal_event_wait without a bound. */
#define KAL_EVENT_FOREVER (~(kal_u64)0)

/* A queue. Released with kal_close (KAL_KIND_EVENT): what has not completed is cancelled and is
 * not handed back, and its buffers are the caller's again when kal_close returns. */
struct kal_event { kal_uintptr h; };

/* One completed operation, as kal_event_wait hands it back. `size' is sizeof (struct
 * kal_completion), set by the caller in each element it offers (clause 5.3).
 *
 *   tag     the caller's, as submitted (a post's, for kal_event_post)
 *   result  read, write: the bytes moved (0 for a read at the stream's end); recv: the bytes
 *           received; send: the bytes sent; accept, exit, post: 0; or the negated error value
 *   word    accept: the connection's word (struct kal_conn, the caller's to release); exit: the
 *           status, as kal_process_wait writes it
 *   count   recv: the handles that arrived (written into the message's room); exit: whether the
 *           program was terminated, as kal_process_wait writes it
 *
 * A cancelled operation completes with -kal_err_closed. */
struct kal_completion {
    kal_uintptr size;
    kal_u64     tag;
    kal_intptr  result;
    kal_uintptr word;
    kal_uintptr count;
};

#ifdef __cplusplus
extern "C" {
#endif

/* A new queue, empty. */
int kal_event_open(struct kal_event* out);

/* Reads at most `len' bytes of `s' into `buf', completing when something was read or the stream
 * ended --- the operation kal_stream_read is.
 *
 *   kal_err_not_supported  the implementation does not state this kind of stream (above)
 *   kal_err_again          a read is already submitted upon this stream */
int kal_event_read(struct kal_event q, struct kal_stream s, void* buf, kal_uintptr len, kal_u64 tag);

/* Writes the `len' bytes of `buf' to `s', completing once, as kal_stream_write answers: with `len'
 * when the whole buffer was written, or with the condition that prevented it (clause 7.4).
 * kal_err_again: a write is already submitted upon it. */
int kal_event_write(struct kal_event q, struct kal_stream s, const void* buf, kal_uintptr len, kal_u64 tag);

/* Receives upon a connection into `m', completing as kal_conn_recv returns: the bytes in the
 * result, the handles that arrived in `count' (each the caller's, clause 7.22). `m' and the room
 * it names stay the implementation's until the completion. kal_err_again: a receive is already
 * submitted upon it. */
int kal_event_recv(struct kal_event q, struct kal_conn c, struct kal_message* m, kal_u64 tag);

/* Sends `m' upon a connection, completing as kal_conn_send returns, the bytes sent in the result:
 * a message is delivered whole, a stream takes what it has room for. A peer that does not read
 * keeps the operation and not the caller, so one context serves many connections though one of
 * them reads nothing (version 0.27.4).
 *
 * `m', its bytes and the handles it names stay the implementation's until the completion, and the
 * handles are the caller's still after it, as kal_conn_send leaves them.
 *
 *   kal_err_not_supported  the implementation does not state KAL_EVENT_PROP_SEND, or this shape
 *   kal_err_again          a send or a write is already submitted upon it
 *
 * A message is never delivered in part. Where one was cancelled after a part of it had left, the
 * connection takes no other: its peer receives what was sent before, and then the end. */
int kal_event_send(struct kal_event q, struct kal_conn c, const struct kal_message* m, kal_u64 tag);

/* Accepts the next connection at `l', completing with it in `word'. kal_err_again: an accept is
 * already submitted upon it. */
int kal_event_accept(struct kal_event q, struct kal_listener l, kal_u64 tag);

/* Waits for the program's end, completing as kal_process_wait returns: the program has been
 * waited for, its status in `word', whether it was terminated in `count'. kal_err_again: its end
 * is already awaited here. */
int kal_event_exit(struct kal_event q, struct kal_process p, kal_u64 tag);

/* Completes once a name in the directory `d' has changed since the submission: one was made or
 * removed, or came to name something else, by whichever program (version 0.27.6). The result is 0
 * and which name it was is not told: the caller looks. Several changes are one completion.
 *
 * SUBMIT, THEN LOOK. What changed before the submission is not told, so a caller submits, looks at
 * the directory, and waits; when it completes it submits again before it looks again. Nothing is
 * missed then, and the implementation remembers nothing between two submissions.
 *
 * Only the names of `d' are watched, not those beneath its directories. Where
 * KAL_EVENT_PROP_WATCH_WRITES is stated it completes as well when a file of `d' was written; one
 * environment tells of a directory's names alone, and there a program that has to see a file written
 * in place asks for the time it was changed. Where `d' itself is removed it completes, and `d' is
 * no longer what anything has the name of.
 *
 *   kal_err_not_supported  not stated, or the volume tells nobody of its changes (one that another
 *                          computer holds may not)
 *   kal_err_again          a watch is already submitted upon this handle
 *   kal_err_no_space       the environment watches no more for this person; the caller looks from
 *                          time to time instead */
int kal_event_watch(struct kal_event q, struct kal_dir d, kal_u64 tag);

/* A completion with this tag and no operation, from any context: what wakes a waiting context
 * from another. */
int kal_event_post(struct kal_event q, kal_u64 tag);

/* The submitted operation with this tag completes with -kal_err_closed, unless it completed first;
 * either way it completes once. kal_err_not_found: no operation with this tag is outstanding. */
int kal_event_cancel(struct kal_event q, kal_u64 tag);

/* Up to `count' completions into `out', waiting at most `timeout_ns' for the first (0: none;
 * KAL_EVENT_FOREVER: no bound). Returns how many were written --- 0 when the bound passed --- or
 * the negated error value. One context waits upon a queue at a time; a second is kal_err_again. */
kal_intptr kal_event_wait(struct kal_event q, struct kal_completion* out, kal_uintptr count, kal_u64 timeout_ns);

#ifdef __cplusplus
}
#endif

#endif /* OPENKAL_EVENT_H */
