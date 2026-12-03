#!/usr/bin/env bash
# Validates a commit subject / PR title against the project's Conventional Commits rules.
# Usage: tools/ci/check-commit-subject.sh "feat(usb): add boot keyboard descriptor"
# Used by the commit-msg hook and the PR checks workflow, so the rules live in one place.
set -euo pipefail

subject="${1-}"
types='feat|fix|docs|style|refactor|perf|test|build|ci|chore|revert'
pattern="^(${types})(\\([a-z0-9][a-z0-9-]*\\))?!?: [^ ].*$"
max=72

fail() {
  echo "Invalid commit message / PR title: \"$subject\"" >&2
  echo "  $1" >&2
  echo "  Expected: <type>(<optional scope>)<optional !>: <summary>" >&2
  echo "  Types:    ${types//|/, }" >&2
  echo "  Example:  fix(usb): re-enumerate after reset" >&2
  echo "  See CONTRIBUTING.md" >&2
  exit 1
}

[[ "$subject" =~ $pattern ]] || fail "Does not match the required format."
(( ${#subject} <= max )) || fail "Subject is ${#subject} characters; the limit is ${max}."
[[ "$subject" != *. ]] || fail "Subject must not end with a period."
