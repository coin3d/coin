#!/bin/sh

set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
classifier="$script_dir/classify-abi-report.sh"
tmpdir=$(mktemp -d)
trap 'rm -rf "$tmpdir"' EXIT HUP INT TERM

run_case()
{
  name=$1
  status=$2
  expected=$3
  report=$4

  printf '%s\n' "$report" > "$tmpdir/$name.report"
  actual=$("$classifier" "$status" "$tmpdir/$name.report")

  if [ "$actual" != "$expected" ]; then
    echo "ABI classifier case '$name' failed" >&2
    echo "expected:" >&2
    printf '%s\n' "$expected" >&2
    echo "actual:" >&2
    printf '%s\n' "$actual" >&2
    exit 1
  fi
}

run_case identical 0 \
  'verdict=compatible
summary=No ABI changes detected.' \
  ''

run_case additions 4 \
  'verdict=additions
summary=Only ABI additions were detected.' \
  'Removed/Changed/Added functions summary: 0 Removed, 0 Changed, 2 Added functions'

run_case new-virtual-type 12 \
  'verdict=additions
summary=Only ABI additions were detected.' \
  'Changed leaf types summary: 0 leaf types changed
Removed/Changed/Added functions summary: 0 Removed, 0 Changed, 5 Added functions'

run_case changed-leaf-type 12 \
  'verdict=incompatible
summary=Incompatible ABI changes detected.' \
  'Changed leaf types summary: 1 leaf type changed
Removed/Changed/Added functions summary: 0 Removed, 1 Changed, 1 Added function'

run_case ambiguous-change 4 \
  'verdict=review
summary=ABI changes require review.' \
  'Changed leaf types summary: 0 leaf types changed
Removed/Changed/Added functions summary: 0 Removed, 1 Changed, 0 Added functions'

run_case removed-symbol 12 \
  'verdict=incompatible
summary=Incompatible ABI changes detected.' \
  'Function symbols changes summary: 1 Removed, 0 Added function symbols not referenced by debug info'

run_case unclassified 4 \
  'verdict=review
summary=ABI changed; manual review required.' \
  'unexpected libabigail output'

run_case tool-error 1 \
  'verdict=error
summary=libabigail reported an error.' \
  ''

echo "ABI classifier tests passed."
