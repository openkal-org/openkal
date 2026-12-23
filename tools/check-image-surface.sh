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

status=0
fail() { echo "  no  $*" >&2; status=1; }

# $1 <= $2, as versions.
at_most() { [ "$(printf '%s\n%s\n' "$1" "$2" | sort -V | head -1)" = "$1" ]; }

field() {
    sed -n "s/^#define  *KAL_VERSION_$1  *\([0-9][0-9]*\)u\{0,1\}.*/\1/p" "$header" | head -1
}
tree="$(field MAJOR).$(field MINOR).$(field PATCH)"
[[ "$tree" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "version.h states no version" >&2; exit 2; }

# The position of each interface group: version.h's assignments, and the two
# groups that 0.27 merged, whose positions images built before it still carry.
declare -A position=([openkal.version]=- [openkal.net]=11 [openkal.channel]=20)
while read -r name bit; do
    position["openkal.${name,,}"]="$bit"
done < <(sed -n 's/^#define  *KAL_IFACE_\([A-Z]*\)  *((kal_u64)1u << \([0-9]*\)).*/\1 \2/p' "$header")

# `<name> <group>' for every name a surface list on standard input states.
names_of() {
    awk '/^# openkal\./ { group = $2; next } /^kal_/ { print $1, group }'
}

# --- the ledger itself ---
declare -A at since successor
while read -r name pos first next rest; do
    [[ "$name" =~ ^kal_[a-z0-9_]+$ && "$pos" =~ ^([0-9]+|-)$ && "$first" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ && -z "$rest" ]] ||
        { fail "not a ledger line: $name $pos $first $next $rest"; continue; }
    [ -z "${at[$name]:-}" ] || { fail "$name is stated twice"; continue; }
    at[$name]="$pos"
    since[$name]="$first"
    successor[$name]="$next"
done < <(grep -vE '^[[:space:]]*(#|$)' "$ledger")
[ "${#at[@]}" -gt 0 ] || { echo "the ledger states no name" >&2; exit 1; }

# --- the source interface ---
declare -A current
while read -r name group; do
    current[$name]=1
    if [ -z "${at[$name]:-}" ]; then
        fail "$name is in SURFACE.txt and not in the ledger"
    elif [ "${at[$name]}" != "${position[$group]:-?}" ]; then
        fail "$name is in $group, position ${position[$group]:-?}, and the ledger states ${at[$name]}"
    fi
done < <(names_of < "$surface")
[ "${#current[@]}" -gt 0 ] || { echo "SURFACE.txt states no name" >&2; exit 1; }

sources=("$root"/include/openkal/*.h "$root"/src/*.cppm)
declarations="$(grep -hvE '^[[:space:]]*(\*|/\*|//)' "${sources[@]}")"
for name in "${!at[@]}"; do
    next="${successor[$name]}"
    if [ -z "$next" ]; then
        [ -n "${current[$name]:-}" ] || fail "$name has no successor and is not in SURFACE.txt"
        continue
    fi
    [ -z "${current[$name]:-}" ] || fail "$name has a successor and is still in SURFACE.txt"
    [[ -n "${at[$next]:-}" && -z "${successor[$next]}" ]] ||
        fail "$name: its successor $next is not a current name of the ledger"
    if grep -qE "(\\b$name[[:space:]]*\\(|::$name\\b)" <<< "$declarations"; then
        fail "$name has a successor and is still declared"
    fi
done

# --- the releases ---
declare -A first_release held reported
releases=0
while read -r tag; do
    list="$(git -C "$root" show "$tag:SURFACE.txt" 2>/dev/null)" || continue
    bound=0
    if at_most "$origin" "$tag"; then bound=1; releases=$((releases+1)); fi
    while read -r name group; do
        [ -n "${first_release[$name]:-}" ] || first_release[$name]="$tag"
        [ "$bound" -eq 1 ] || continue
        held[$name]="$tag"
        [ -z "${reported[$name]:-}" ] || continue
        if [ -z "${at[$name]:-}" ]; then
            fail "$name was released in $tag and is not in the ledger"
            reported[$name]=1
        elif [ "${at[$name]}" != "${position[$group]:-?}" ]; then
            fail "$name was in $group in $tag, position ${position[$group]:-?}, and the ledger states ${at[$name]}"
            reported[$name]=1
        fi
    done < <(names_of <<< "$list")
done < <(git -C "$root" tag | grep -E '^[0-9]+\.[0-9]+\.[0-9]+$' | sort -V)
[ "$releases" -gt 0 ] || {
    echo "no release tag from $origin is in this checkout; fetch the tags" >&2
    exit 1
}

# A name no release has carried is this version's.
for name in "${!at[@]}"; do
    want="${first_release[$name]:-$tree}"
    [ "${since[$name]}" = "$want" ] ||
        fail "$name first appears in $want, and the ledger states ${since[$name]}"
    [[ -n "${held[$name]:-}" || -n "${current[$name]:-}" ]] ||
        fail "$name is in no release from $origin and not in SURFACE.txt"
done

# --- the previous release's ledger ---
previous=''
while read -r tag; do
    at_most "$tag" "$tree" || continue
    git -C "$root" cat-file -e "$tag:IMAGE-SURFACE.txt" 2>/dev/null && previous="$tag"
done < <(git -C "$root" tag | grep -E '^[0-9]+\.[0-9]+\.[0-9]+$' | sort -V)
if [ -n "$previous" ]; then
    while read -r name pos first _; do
        if [ -z "${at[$name]:-}" ]; then
            fail "$name is a line of $previous's ledger and was removed"
        elif [ "${at[$name]} ${since[$name]}" != "$pos $first" ]; then
            fail "$name: $previous states \`$pos $first', and this ledger \`${at[$name]} ${since[$name]}'"
        fi
    done < <(git -C "$root" show "$previous:IMAGE-SURFACE.txt" | grep -vE '^[[:space:]]*(#|$)')
fi

if [ "$status" -eq 0 ]; then
    echo "  ok  the ledger holds ${#at[@]} names; ${#current[@]} are the source interface;" \
         "compared with $releases releases${previous:+ and the ledger of $previous}"
fi
exit "$status"
