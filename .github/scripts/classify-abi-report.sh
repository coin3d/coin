#!/bin/sh

set -eu

if [ "$#" -ne 2 ]; then
  echo "usage: $0 <abidiff-status> <report>" >&2
  exit 2
fi

status=$1
report=$2

emit_result()
{
  echo "verdict=$1"
  echo "summary=$2"
}

if [ "$status" -eq 0 ]; then
  emit_result compatible "No ABI changes detected."
  exit 0
fi

if [ $((status & 1)) -ne 0 ]; then
  emit_result error "libabigail reported an error."
  exit 0
fi

if [ $((status & 2)) -ne 0 ]; then
  emit_result error "abidiff was invoked incorrectly."
  exit 0
fi

# In leaf-report mode, libabigail can set the incompatible bit for a virtual
# function added to a type that is itself new.  Such a report has additions,
# but no changed leaf type or removed/changed interface.  Classify what the
# report exposes instead of accepting or rejecting on the status bit alone.
if grep -Eq \
  '^[[:space:]]*Changed leaf types summary: [1-9][0-9]*|^[[:space:]]*Removed/Changed/Added (functions|variables) summary:.*[[:space:]][1-9][0-9]* (Removed|Changed)([[:space:],]|$)|^[[:space:]]*(Function|Variable) symbols changes summary: [1-9][0-9]* Removed([[:space:],]|$)' \
  "$report"
then
  if [ $((status & 8)) -ne 0 ]; then
    emit_result incompatible "Incompatible ABI changes detected."
  else
    emit_result review "ABI changes require review."
  fi
  exit 0
fi

if grep -Eq \
  '^[[:space:]]*Removed/Changed/Added (functions|variables) summary:.*[[:space:]][1-9][0-9]* Added([[:space:],]|$)|^[[:space:]]*(Function|Variable) symbols changes summary:.*[[:space:]][1-9][0-9]* Added([[:space:],]|$)' \
  "$report"
then
  emit_result additions "Only ABI additions were detected."
  exit 0
fi

if [ $((status & 8)) -ne 0 ]; then
  emit_result incompatible "Incompatible ABI changes detected."
  exit 0
fi

emit_result review "ABI changed; manual review required."
