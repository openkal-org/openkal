#!/usr/bin/env bash
# Checks IMAGE-SURFACE.txt, the ledger of the names a built image may import
# (SPEC.md clause 12), against the source interface and the releases.
#
#   check-image-surface.sh [<ledger>]
#
# SURFACE.txt states what an implementation exports today and may converge in a
# minor version (clause 8). An image built before that convergence still imports
# the earlier names, and whoever runs it cannot rebuild it. The ledger therefore
# only grows: a line is not removed, and its name, position and first version do
# not change.
#
# The releases are read from the repository's tags, so the checkout needs them
# (`fetch-depth: 0'). Without them this check fails rather than comparing
# nothing with nothing.
#
# The shell gathers the facts, one tagged line each, and awk compares them: the
# shell of one of the systems has no associative arrays.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ledger="${1:-$root/IMAGE-SURFACE.txt}"
surface="$root/SURFACE.txt"
header="$root/include/openkal/version.h"
# The first version whose images a later loader still runs (clause 12).
origin=0.18.0

[ -f "$ledger" ]  || { echo "no ledger at $ledger" >&2; exit 2; }
[ -f "$surface" ] || { echo "no SURFACE.txt at $root" >&2; exit 2; }
[ -f "$header" ]  || { echo "no include/openkal/version.h at $root" >&2; exit 2; }

field() {
    sed -n "s/^#define  *KAL_VERSION_$1  *\([0-9][0-9]*\)u\{0,1\}.*/\1/p" "$header" | head -1
}
tree="$(field MAJOR).$(field MINOR).$(field PATCH)"
[[ "$tree" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "version.h states no version" >&2; exit 2; }

# $1 <= $2, as versions.
at_most() {
    awk -v a="$1" -v b="$2" 'BEGIN { split(a, x, "."); split(b, y, ".")
        for (i = 1; i <= 3; i++) if (x[i] + 0 != y[i] + 0) exit !(x[i] + 0 < y[i] + 0) }'
}

releases() { git -C "$root" tag --sort=version:refname | grep -E '^[0-9]+\.[0-9]+\.[0-9]+$' || true; }

# `<name> <group>' for every name a surface list on standard input states.
names_of() {
    awk -v tag="$1" '/^# openkal\./ { group = $2; next } /^kal_/ { print tag, $1, group }'
}

# P a group's position (version.h), L a ledger line, S a name of the source
# interface, C a line of code, R a name a release carried, T a release from the
# origin, O a line of the previous release's ledger.
facts() {
    sed -n 's/^#define  *KAL_IFACE_\([A-Z]*\)  *((kal_u64)1u << \([0-9]*\)).*/P \1 \2/p' "$header"
    grep -vE '^[[:space:]]*(#|$)' "$ledger" | sed 's/^/L /'
    names_of S < "$surface"
    grep -hvE '^[[:space:]]*(\*|/\*|//)' "$root"/include/openkal/*.h "$root"/src/*.cppm | sed 's/^/C /'
    local tag previous=''
    for tag in $(releases); do
        if at_most "$tag" "$tree" && git -C "$root" cat-file -e "$tag:IMAGE-SURFACE.txt" 2>/dev/null; then
            previous="$tag"
        fi
        git -C "$root" cat-file -e "$tag:SURFACE.txt" 2>/dev/null || continue
        if at_most "$origin" "$tag"; then echo "T $tag"; fi
        git -C "$root" show "$tag:SURFACE.txt" | names_of "R $tag"
    done
    if [ -n "$previous" ]; then
        git -C "$root" show "$previous:IMAGE-SURFACE.txt" | grep -vE '^[[:space:]]*(#|$)' | sed "s/^/O $previous /"
    fi
}

facts | awk -v origin="$origin" -v tree="$tree" '
    function fail(sentence) { print "  no  " sentence > "/dev/stderr"; status = 1 }
    function number(version,   x) { split(version, x, "."); return x[1] * 1000000 + x[2] * 1000 + x[3] }
    function position_of(group) { return group in position ? position[group] : "?" }

    # The positions: those of version.h, and of the two groups 0.27 merged,
    # which images built before it still carry.
    BEGIN { position["openkal.version"] = "-"; position["openkal.net"] = 11; position["openkal.channel"] = 20 }
    $1 == "P" { position["openkal." tolower($2)] = $3; next }

    $1 == "L" {
        if ((NF != 4 && NF != 6) || $2 !~ /^kal_[a-z0-9_]+$/ || $3 !~ /^([0-9]+|-)$/ || $4 !~ /^[0-9]+\.[0-9]+\.[0-9]+$/ || (NF == 6 && $6 !~ /^[0-9]+\.[0-9]+\.[0-9]+$/)) {
            fail("not a ledger line: " substr($0, 3)); next
        }
        if ($2 in at) { fail($2 " is stated twice"); next }
        at[$2] = $3; since[$2] = $4; successor[$2] = $5; until[$2] = $6; names++
        next
    }

    $1 == "S" { current[$2] = $3; currents++; next }

    # A name is declared where it is called or declared, or named through `::`.
    $1 == "C" {
        rest = substr($0, 3)
        while (match(rest, /kal_[a-z0-9_]+/)) {
            name = substr(rest, RSTART, RLENGTH)
            before = substr(rest, 1, RSTART - 1)
            rest = substr(rest, RSTART + RLENGTH)
            if (before ~ /[A-Za-z0-9_]$/ || rest ~ /^[A-Za-z0-9_]/) continue
            if (before ~ /::$/ || rest ~ /^[ \t]*\(/) declared[name] = 1
        }
        next
    }

    $1 == "T" { bound[$2] = 1; order[$2] = ++releases; release[releases] = $2; next }

    $1 == "R" {
        tag = $2; name = $3
        if (!(name in first_release)) first_release[name] = tag
        if (!(tag in bound)) next
        held[name] = tag
        if (name in reported) next
        if (!(name in at)) { fail(name " was released in " tag " and is not in the ledger"); reported[name] = 1 }
        else if (at[name] != position_of($4)) {
            fail(name " was in " $4 " in " tag ", position " position_of($4) ", and the ledger states " at[name])
            reported[name] = 1
        }
        next
    }

    $1 == "O" {
        previous = $2; name = $3
        if (!(name in at)) fail(name " is a line of " previous " ledger and was removed")
        else if (at[name] != $4 || since[name] != $5)
            fail(name ": " previous " states `" $4 " " $5 "\047, and this ledger `" at[name] " " since[name] "\047")
    }

    END {
        if (!names) { print "the ledger states no name" > "/dev/stderr"; exit 1 }
        if (!currents) { print "SURFACE.txt states no name" > "/dev/stderr"; exit 1 }
        if (!releases) { print "no release tag from " origin " is in this checkout; fetch the tags" > "/dev/stderr"; exit 1 }
        for (name in current) {
            if (!(name in at)) fail(name " is in SURFACE.txt and not in the ledger")
            else if (at[name] != position_of(current[name]))
                fail(name " is in " current[name] ", position " position_of(current[name]) ", and the ledger states " at[name])
        }
        for (name in at) {
            next_name = successor[name]
            if (next_name == "") {
                if (!(name in current)) fail(name " has no successor and is not in SURFACE.txt")
            } else {
                if (name in current) fail(name " has a successor and is still in SURFACE.txt")
                if (!(next_name in at) || successor[next_name] != "")
                    fail(name ": its successor " next_name " is not a current name of the ledger")
                if (name in declared) fail(name " has a successor and is still declared")
                # Replaced by the release after the last that carried it, or by this version.
                after = order[held[name]] + 1
                want = after in release ? release[after] : tree
                if (until[name] != want) fail(name " was replaced in " want ", and the ledger states " until[name])
            }
            # A name no release has carried is of this version.
            want = name in first_release ? first_release[name] : tree
            if (since[name] != want) fail(name " first appears in " want ", and the ledger states " since[name])
            if (!(name in held) && !(name in current))
                fail(name " is in no release from " origin " and not in SURFACE.txt")
        }
        if (!status)
            print "  ok  the ledger holds " names " names; " currents " are the source interface; compared with " \
                  releases " releases" (previous != "" ? " and the ledger of " previous : "")
        exit status
    }'
