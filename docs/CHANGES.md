# Changes

What each version of the specification added or changed, newest first. A version that breaks
consumers has a migration note in [`migration/`](migration/).

## Version 0.27.13

Which instructions a program may use (entry 91, clause 7.33; a patch, clause 8). An implementation written against 0.27.12
conforms, answering `kal_err_not_supported` and claiming nothing.

- **`kal_task_instructions`** answers the value of an identification register of the architecture, as far as the
  environment lets a program use what it names. An image on AArch64 had no way to learn of any instruction beyond those
  every such processor has.
- **The words are the architecture's**: a register and its fields, so that a new instruction needs no new version here.
- **On x86-64 there is nothing to ask**: the processor answers a program itself.

## Version 0.27.12

A function in another context (entry 90, clause 7.32; a patch, clause 8). An implementation written against 0.27.11
conforms, answering `kal_err_not_supported` and claiming nothing.

- **`kal_task_interrupt`** runs a function in a context that is running, by its identity, on its stack. It is the one way
  to a context that computes: a C library has a handler for the interrupt key run in a loop, and cancels a thread there.
- **A wait is not ended by it.** An operation the context waits in returns what it would have, no earlier; the function
  runs meanwhile or as the wait ends.
- **The function may leave without returning**, and another interruption that comes while it runs interrupts it in turn.
- **An implementation that does not provide the operation yet** exports it with the refusal, as the surface has the name.

## Version 0.27.11

A published part that stays writable (entry 89; a patch, clause 8). An implementation written against 0.27.10 conforms,
claiming nothing.

- **`KAL_EXEC_PROP_STAYS_WRITABLE`** states that publishing does not take the permission to write away. It is said by an
  environment that executes what was made of a region's bytes, as one that translates images does. On a processor the end of
  the writing is a loader's protection of an image, and an implementation there does not say it.
- **What is written then is executed once the old is forgotten**, as the architecture has it for instructions that were
  written. The suite observes that where the position is set, and nothing where it is not.

## Version 0.27.10

A copy of a program and a request to end (entry 88; a patch, clause 8). Nothing is declared.

- **A copy has taken no request to end over.** `kal_process_stop_requested` takes the requests over for the program that
  calls it; a context started in a copy of the space (`kal_space_start`) is another program, which a request ends until it
  asks itself. Its word is zero then, whatever the original was asked.
- **None is lost.** A request that arrives while the copy is made ends it as one that arrives later does.
- **A library that took them over and composes `fork` asks again in the copy.**

## Version 0.27.9

Contexts that wait for one thing, whose programs images are, and where a helper leaves its unit for (entries 86, 87
and 58, clauses 6.6, 7.4, 12.3 and 7.18; a patch, clause 8). Nothing is declared.

- **A bound holds though others wait too.** Of several contexts that wait in one direction of one resource, each
  that has a bound returns by it, whatever the others were given.
- **Who stops waiting takes nothing from who waits on.** What arrives as one of them leaves is had by it or by
  another, once. The suite observes both of a pipe that two contexts read.
- **What a bound is upon.** What another program does; a transfer the environment carries out itself, as of a file
  on a disk, takes as long as it takes.
- **A write whose bound elapsed reports what had been moved**, and `kal_err_again` where nothing had. The suite
  writes more than a pipe holds into one that nobody reads.
- **An image that finds no loader named is one of its environment's own programs.** A loader names itself to every
  image it runs (`kal_env_loader`); an environment that starts images itself has none to name.
- **A helper leaves its unit also where that of the program that goes on is out of its reach**, for a unit of its own
  (`kal_process_job_retire`). The state was `unknown` there for good.

## Version 0.27.8

A boundary where a name means the same to every program (entry 85, clauses 7.27 and 7.28; a patch, clause 8). An
implementation written against 0.27.7 conforms, claiming nothing.

- **What holds a program does not depend on names.** Where `KAL_PROCESS_PROP_GRANT_NAMES` is not claimed,
  `KAL_PROCESS_PROP_CONFINE_PROGRAMS` is about a start with `KAL_SPAWN_CONFINE` alone. The claim covers the
  arguments and variables of programs outside, and programs the environment's services would start.
- **What a grant covers is out of reach of a confined program**, by its own path as well, where no directory is shown at
  another name; a start is refused where that, or a grant's rights, cannot be held.
- **A network of a program's own on one loopback.** An implementation may set ports aside for a start and hold its
  programs to them; the claim of clause 7.28 is the same.
- **A directory that is sent to a confined program** is of use to it where `KAL_CONN_PROP_DIRS_CONFINED` is claimed.
- **A network that is cut only of a confined program** is claimed of such a start; one without `KAL_SPAWN_CONFINE` is refused.
- **What a wait upon a word answers is stated** (`kal_task_wait`): `kal_ok` also where the word held another value already, and
  `kal_err_again` only where its timeout elapsed. Every implementation did so; the suite observes it.

## Version 0.27.7

A top of the program's own, without a boundary (entry 84, clause 7.27 rule 5; a patch, clause 8). An
implementation written against 0.27.6 conforms, claiming nothing.

- **What a program finds, and what holds it, are asked for apart.** Without `KAL_SPAWN_CONFINE`, a start with
  `KAL_SPAWN_GRANT_NAMES` takes another directory than the caller's at `/` as its first grant: the program finds
  that system's files and not the caller's, and nothing is claimed to hold it to them. An implementation that
  does so claims `KAL_PROCESS_PROP_GRANT_ROOT`.
- **A second name that the environment lets this program give no file** is refused as `kal_err_permission`, as
  Android refuses an application. The volume claims `KAL_FS_PROP_HARD_LINKS` there as elsewhere.

## Version 0.27.6

What a program had to put together with a gap in it (entry 80; a patch, clause 8). An implementation
written against 0.27.5 conforms, claiming nothing.

- **What was changed.** `kal_fs_apart_begin` and `kal_fs_apart_next` tell which names of a directory whose
  changes are kept apart may be other than the base's (`KAL_FS_PROP_APART_NAMES`, clause 7.30). No change is
  left out, and nobody compares what nobody touched.
- **A name that leads nowhere.** `KAL_DIR_NO_RESOLVE` attenuates a directory handle: beneath it no link is
  followed and nothing but a file or a directory is opened (clause 7.16).
- **Who may use a file that replaces another.** `KAL_RENAME_KEEP_ACCESS` carries it over
  (`KAL_FS_PROP_RENAME_KEEP_ACCESS`, clause 7.14).
- **Whether a node may be written** is set as it is told: `kal_fs_set_writable_at` (`KAL_FS_PROP_WRITABLE`,
  clause 7.11). Who removes what a program left takes back the record of a directory that program closed.
- **A directory's names.** `kal_event_watch` completes when one has changed (`KAL_EVENT_PROP_WATCH`, clause
  7.24).
- **A bound upon connecting.** `kal_timeout_conn_open`.
- **How many directories a start gives.** `kal_process_limits`.
- **A directory's names, committed** (entry 83): `kal_fs_flush_dir`, and `KAL_FS_PROP_DURABLE_NAMES` where they
  outlast the loss of power then (clause 7.30). A rename changes a directory, and a flush of the file said nothing of it.
- **A message to every host of a link** (entry 81): what `KAL_DGRAM_PROP_BROADCAST` means. With it, one to an
  IPv4 broadcast address is sent, and nothing is asked for first.
- **A connector that came and went** (entry 82) is accepted: what it sent is received, and then its end. An accept
  that fails says something about the listener.

## Version 0.27.5

A library in another's process, and the images of one (entries 78 and 79, clauses 10.2 and 12.3; a
patch, clause 8). An implementation written against 0.27.4 conforms, claiming nothing.

- **Another's process.** A program of the environment that opens an image for one library in it defines
  `openkal_process_lent`. An implementation that keeps to it claims `KAL_PROCESS_PROP_LENT` and arranges
  nothing for the process: signals and faults stay as the program treats them, a relative name begins in
  the program's working directory, and the named values are those it has when one is asked for. A write to
  a stream nobody reads is an error in both arrangements. A program that is written above the specification
  and is composed with something that defines the name defines `openkal_process_own`, which stands over it.
- **The images of one process.** A process has one loader, which loads what its program opens by the same
  rules and may offer its images what it knows, as names that begin with `oki_`. What an image needs is the
  image of that name the process holds. A name may have versions, and an image that needs one the image
  found lacks is refused before it runs.
- **A lock upon a range.** What one file holds is a set of bytes: a later lock takes the place of the
  earlier where they meet, and a release gives back whatever lies within its range. `KAL_LOCK_ASK` answers
  whether a lock would be granted without taking it, where the volume claims `KAL_FS_PROP_LOCK_ASK` (entry
  10).
- **The ledger** states, beside a replaced name's successor, the version that replaced it.
- **The suite** examines the arrangement with `--features lent`, a run of its own. It examines as well that a
  program bound to its caller's life outlives the context that started it, that a link is not made at a name
  that is one, and that an attenuated handle gives back what it took.

## Version 0.27.4

A run held from outside, and shown what it is given (entry 77, clauses 7.26 to 7.31; a patch, clause
8). Every addition is optional: an implementation written against 0.27.3 conforms, claiming none.

- **A unit.** `KAL_SPAWN_KEEP_UNIT` forms a unit no background service leaves;
  `kal_process_job_members`, `_pause`, `_resume` and `_reference` list it, stop it and refer to it from
  outside; a message carries one (`KAL_CONN_PROP_JOBS`). `kal_process_name` is what a program is called.
- **A request to end.** `KAL_PROCESS_PROP_TERMINATE_ASKS` states that `kal_process_terminate` reaches a
  program that takes requests over as a request, and does not end it (7.31).
- **A start.** `KAL_SPAWN_GRANT_NAMES` shows each grant at its name to a program that opens files by
  itself, and with `KAL_SPAWN_CONFINE` nothing else, nor any program outside
  (`KAL_PROCESS_PROP_CONFINE_PROGRAMS`); `KAL_SPAWN_OWN_NETWORK` gives a loopback and no other network;
  `KAL_SPAWN_STARTS_IMAGES` lets the program start images as programs.
- **A directory.** `kal_fs_dir_apart` reads one directory and keeps what is written in another
  (`KAL_FS_PROP_APART`); `KAL_FS_PROP_DURABLE_FLUSH` states that a flushed file outlasts the loss of
  power.
- **A queue.** `kal_event_send` submits a send (`KAL_EVENT_PROP_SEND`): a peer that does not read keeps
  the operation and not the context that submitted it.
- **An enquiry.** `kal_node_info.changed_ns` (`KAL_INFO_CHANGED`) is when the environment last changed a
  node, which no program sets. The structure grows to sixty-four bytes; its size is the caller's to
  state, as before.
- **An image.** The bytes `OPENKAL` in its identification mark one whose name does not end in `.oke` or
  `.okb` (12.2); a note of type 7 marks a loader's own program (12.4).
- **A clarification.** A directory attenuated and sent to another program arrives with the rights its
  handle had (clause 7.22), or is refused. The text left it open, and implementations sent it whole.
- **A clarification.** A rename the environment could do only by copying, between two volumes, is
  `kal_err_not_supported` and changes nothing, as a second name for a file was already.
- **A clarification.** A rename replaces a file that is open, where the volume claims `KAL_FS_PROP_REMOVE_OPEN`
  (clause 7.14). One implementation refused it.
- **A clarification.** A paused program has not ended, and a wait for it goes on (clause 7.26). One
  implementation answered such a wait with the pause.
- **A clarification.** The name a listener is at is a node of its directory (clause 7.22), a file or neither a
  file nor a directory, and is not reported as a link.
- **A clarification.** A directory granted where it is found already changes nothing there (clause 7.27): one of
  `/` beside the other grants gives the rest to a program that asks this interface, whose preopens are its grants.
- **The suite** submits to a queue in both directions of a connection at once, and upon a connection whose
  handle has the value of one released a moment before (clause 7.24).

- **In the C++ modules**, `kal::fs::locate`: which of the program's directories holds a path, and where in
  the path what is beneath it begins.

Design: `.agents/docs/2026-12-23-openkal-0.27.4-runs-design.md`.

## Version 0.27.3

Images across versions (entry 76; a patch, clause 8). `IMAGE-SURFACE.txt` is the ledger of the names a
built image may import: every name a release has carried from 0.18.0, with its interface position, the
first version that declared it and, for the forty-three that 0.27 replaced, the successor. It only
grows, which `tools/check-image-surface.sh` checks against the release tags. Clause 12.5 states what
holds across versions: an image a loader runs, later loaders run; an earlier loader refuses it before
executing it and says which version it needs; a replaced name is the loader's to provide, not an
implementation's. An image may state the version it needs in a note of type 6 (clause 12.4). No
declaration changes, so a consumer and an implementation of 0.27.2 are unaffected. Design:
`.agents/docs/2026-12-23-openkal-0.27.3-image-surface-design.md`.

## Version 0.27.2

A started program off the network, and a unit's processor time (entry 75, clause 7.25; a patch,
clause 8). `KAL_SPAWN_NO_NETWORK` holds the started program and every program it starts off the
network --- no IPv4 or IPv6 socket of any kind, the loopback's included --- from its first instruction,
where `KAL_PROCESS_PROP_NO_NETWORK` is claimed; elsewhere the start is `kal_err_not_supported`. A
named connection (clause 7.22), a pipe and a file stay. `kal_job_usage` gains `cpu_ns`, the unit's
processor time, those of its ended programs included, where `KAL_PROCESS_PROP_JOB_CPU` is claimed;
`kal_process_job_limit` takes `KAL_JOB_LIMIT_PROCESSOR`, ending the whole unit past it, held or
supervised as the memory limit is. No function is added. An implementation written against 0.27.1
conforms to 0.27.2, claiming neither property. Design:
`.agents/docs/2026-12-21-openkal-0.27.2-network-processor-design.md`.

## Version 0.27.1

`openkal.event`, an optional interface (entry 74, clause 7.24; a patch, clause 8): a queue upon
which a program submits reads, writes, receives, accepts and the wait for a program's end, each
with its tag, and from which one context takes them back as they complete. A completion queue,
not a readiness one (clause 6.3 says why the difference matters). Nine names, `KAL_KIND_EVENT`,
interface position 21, six properties naming the resources that may be submitted (a pipe, a
stream-shaped connection, a message-shaped one, a file, a terminal, a program's end). An
implementation written against 0.27.0 conforms to 0.27.1: it does not provide the interface.
openkal-linux 0.28.1, openkal-macos 0.25.1, openkal-windows 0.24.1 and openkal-freebsd 0.3.1
provide it; 0.27.0 and the implementations' releases of it are not published to the index on their
own, the family being published once, at 0.27.1. A write submitted to a queue completes once, with
the whole buffer or the condition that prevented it, as `kal_stream_write` does (clause 7.4); the
conformance suite writes more than a pipe holds while a read in the same queue takes it apart.

## Version 0.27.0

The surface converges (entry 72): one release (`kal_close`, over `struct kal_handle` and its kind),
one interface-properties enquiry (`kal_props`), one stream view (`kal_stream_of`), one transport
(`openkal.conn`, its shape chosen when opened, replacing `openkal.net` and `openkal.channel`), and a
file with no name (`KAL_OPEN_ANONYMOUS`, clause 7.23). `openkal.datagram` stays its own interface;
`kal_process_channel` is renamed `kal_process_pipe` (and `KAL_PROCESS_PROP_CHANNEL`
`KAL_PROCESS_PROP_PIPE`), because "channel" came to mean a connection's message shape. A stream received on
a connection is `KAL_KIND_STREAM_OWNED`. 43 names are removed and 14 added (175 to 146). See
[`model.md`](model.md), [`migration/0.27.md`](migration/0.27.md) and the design
`.agents/docs/2026-12-13-openkal-0.27-convergence-design.md`.

What a program was built against (entry 73, clause 6.8): `openkal.buildinfo`, generated for each build ---
the specification's version, the implementation's package, the interfaces it states, the target --- as
constants; not an interface and not part of the C ABI. Its `build.mcpp` reads the build through the
engine's interface (`import mcpp;`), so the package states `mcpp = ">=2026.12.13.1"`. openkal-kit is 0.4.0
(`openkal.kit.queue`).

The suite: a copy that would relay a preference (0.26.1) locates itself through `kal_env_image`; where the
environment names no image, the two relayed cases are not observed rather than failed (openkal-svr4, and
openkal-posix where the image is not found). The file with no name is observed in the fs section where no
map is provided.

## Version 0.26.4
A mode position of the stream a program writes, `KAL_TERM_PASS_OUTPUT`: set, what is
written reaches the display as it was written --- a line feed is not made a carriage
return and a line feed (entry 71). A program that relays another terminal, as a
session relays the terminal its command runs on, cannot be written without it: a
program drawing the whole screen moves the cursor down with a lone line feed. A
position is what clause 8 lets a patch add: zero is the weaker claim, so an
implementation of 0.26.3 reads it as clear and conforms unchanged. openkal-linux and
openkal-macos answer it (output processing off); openkal-windows answers it where the
console interprets sequences (`DISABLE_NEWLINE_AUTO_RETURN`).

## Version 0.26.3
Two things a runner, a shell and a supervisor need of a started program and its
unit. `KAL_SPAWN_FOREGROUND` gives the started program's unit the foreground of
its terminal before it runs, and `kal_process_job_foreground` takes it back: a
program run in a unit of its own --- to be ended whole after a deadline --- is no
longer stopped the first time it reads the terminal (clause 7.20, entry 68).
`KAL_SPAWN_NO_TERMINAL` starts a program without a controlling terminal, so a
question it would ask a person fails at once instead of waiting where nobody
answers (clause 7.21, entry 69). Both are optional properties of
`openkal.process` (`KAL_PROCESS_PROP_FOREGROUND`, `KAL_PROCESS_PROP_NO_TERMINAL`);
an implementation that does not claim them refuses the flags and starts nothing, so
this is a patch release (clause 8): an implementation of 0.26.2 conforms unchanged.

A third addition is the optional interface `openkal.channel` and the property
`KAL_PROCESS_PROP_UNIT_HELD` (clause 7.22, entry 70, which settles entry 9). A
channel is a pair of endpoints that carries messages, each of bytes and of the
handles sent with them --- a stream, a directory, a file, another channel ---
received whole or not at all. It reaches a started program where a stream goes
(`kal_channel_stream`), and the started program takes it back (`kal_channel_adopt`);
every further grant is a message on it, so the start does not grow. A program
that started neither reaches the other at a name in a directory both hold
(`kal_channel_listen_at`, `kal_channel_accept`, `kal_channel_connect_at`, the
rendezvous of entry 27 for a channel), so a service is reached by whoever holds
its directory. The property
says whether a unit holds its members, so that whoever runs programs on another's
behalf knows whether a unit's reference can be relied upon. An interface and a
property an implementation may decline are what clause 8 lets a patch add.
The suite observes the operation under its `foreground` feature, named for an
implementation that provides it.
openkal-linux, openkal-macos and openkal-windows claim both; on Windows, whose
console has no foreground, the first holds without an act.

## Version 0.26.2
A program may keep a secret --- a token, a password, a key --- in the store the
environment keeps for its user: `openkal.secret` opens the store, puts, gets and
removes a secret under a name of two parts (a service and an account), and never
waits for a person: a store that is locked, has nowhere yet to keep a secret, or
would ask the user is `kal_err_again`, and one the session does not have is
`kal_err_not_found` (clause 11, entry 67). A secret is the user's, not the
program's: a later build of the program, and an image under a newer loader, read
it. The interface is optional and a patch addition: an implementation of 0.26.1
that does not provide it conforms unchanged, and an image that imports it weakly
runs under a loader without it. openkal-linux (the Secret Service),
openkal-macos (the keychain, through the system's own tool) and openkal-windows
(Credential Manager) provide it; the suite's `secret` feature examines it, and
writes into a store only when `OPENKAL_CONFORMANCE_SECRET=1`.

## Version 0.26.1
A preference about cost that a start does not state is inherited through the
environment the caller gives: a caller that passes its own environment on passes
its preference with it, and one that composes an environment gives the program
that environment with no preference written beside it (clause 7.17, entry 66). Three implementations wrote
their own process's preference into every start and removed a variable of that
name the caller gave; they now leave the environment of such a start as it was
given. No declaration changes. The suite observes a start that composes its
environment.

## Version 0.26
A start is bounded by the environment alone: an implementation keeps no bound of
its own upon the number or size of the arguments and variables it is given, and
the environment's refusal for size is `kal_err_no_space` (clause 7.6, entry 64).
A unit's reference names the start of the system and the process space it was
made in. A reference from an earlier start, and an identifier since given to a
program of another birth, are `empty`; a reference from another space is refused
by `kal_process_job_open` with `kal_err_not_supported`, an answer that does not
change by waiting; and `KAL_PROCESS_PROP_JOB_OBSERVE` is claimed only where a
reference can be made (clause 7.18, entry 65). No declaration changes. Both are
requirements upon every implementation, so the minor version advances (clause
8), and the suite observes each.

## Version 0.25
A file may be given a second name with `kal_fs_hard_link`, answered per volume by
`KAL_FS_PROP_HARD_LINKS` (clause 11 entry 59). The word `kal_process_stop_requested`
returns counts the requests to end that reach the program, so that each one is
observed (entry 60). The conformance suite reports to a test runner by the mtest
protocol, and checks that an implementation's manifest, `kal_interfaces()` and its
exported names state the same interfaces.

0.25.2 changes no clause. The suite reaches every name of the surface without
requiring it, so a link that discards unreached definitions keeps the surface
it compares (entry 63), and reports each interface's measured cost as a `bench`
case beside its `cts` case. The tests of this repository are written with mtest
0.8.5 in its layout (`mtest.toml`): `tests/unit` and `tests/e2e` hold the
version, the headers through the tools, the 32-bit layout and substitution
(`mtest run --set full`), `tests/cts` is the suite, and openkal-kit's tests use
the mtest library; each CI run reports them together.

0.25.3 changes no clause. The suite is an mtest project of its own
(`tests/cts/mtest.toml`): an engine that runs it keeps the run in
`tests/cts/.mtest` and starts its program from there, as under 0.25.1. Under
0.25.2 the engine took the repository's project above it, so the run was kept
in the repository's store, and a program handed to a runner (`node` on the Web)
was named relative to the wrong directory.

## Version 0.24: observable process units
OpenKal 0.24 declares a private process unit before its external members start.
The existing spawn record admits members to it. An opaque observation reference
reports `occupied`, positively established `empty`, or `unknown`; a dead leader
or a missing native name does not establish emptiness. Retirement closes
admission and permits a helper to finish its bookkeeping after the unit's
external members have ended. The caller requirements are stated in
[SPEC clause 7.18](../SPEC.md#718-observable-process-units) and `openkal/process.h`.
